// filepath: src/detail/server.hpp
/**
 * @file server.hpp
 * @brief Cross-platform asynchronous HTTP Server (Windows IOCP / Linux epoll & io_uring / macOS kqueue).
 *        跨平台非同步 HTTP 伺服器（Windows IOCP / Linux epoll & io_uring / macOS kqueue）。
 */
#pragma once

#include "session.hpp"
#include "router.hpp"
#include "multiplexer.hpp"
#include "io_uring_proactor.hpp"
#include "thread_pool.hpp"
#include "middleware.hpp"
#include "compression.hpp"
#include "websocket.hpp"
#include "tls.hpp"
#include "logger.hpp"

namespace httplib23 {

// ============================================================================
// 9. Server Implementation (IOCP / epoll / kqueue)
// ============================================================================

class Server {
public:
    using MiddlewareFunc = std::function<bool(Request&, Response&)>;
    using ResponseMiddlewareFunc = std::function<void(const Request&, Response&)>;

private:
    NetworkContext m_net_ctx;
    std::atomic<socket_t> m_listen_socket{invalid_socket};
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_accepting{false};
    std::atomic<std::size_t> m_active_connections{0};
    std::atomic<std::size_t> m_in_flight_requests{0};
    std::size_t m_reactor_threads{0};
    ServerLimits m_limits{};
    Router m_router;
    std::vector<MiddlewareFunc> m_middlewares;
    std::vector<ResponseMiddlewareFunc> m_after_middlewares{};
    std::unordered_map<std::string, SseHandler> m_sse_handlers{};
    std::unordered_map<std::string, WebSocketCallbacks> m_ws_handlers{};
    TlsServerOptions m_tls_options{};
#if defined(HTTPLIB23_ENABLE_TLS)
    std::unique_ptr<detail::TlsServerContext> m_tls_ctx{};
#endif
    std::unique_ptr<ThreadPool> m_pool;
    std::thread m_accept_thread;
    std::thread m_watchdog_thread;
    DocOptions m_doc_options;

    std::mutex m_session_mutex;
    std::unordered_map<socket_t, std::shared_ptr<ConnectionSession>> m_sessions;
    std::shared_ptr<SessionPool> m_session_pool{std::make_shared<SessionPool>()};

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    static constexpr std::size_t ACCEPT_POOL_SIZE = 32;
    HANDLE m_iocp{INVALID_HANDLE_VALUE};
    std::vector<std::thread> m_iocp_threads{};
    std::atomic<std::size_t> m_pending_io{0};
    std::atomic<bool> m_iocp_draining{false};
    int m_listen_family{AF_INET};
    LPFN_ACCEPTEX m_fn_accept_ex{nullptr};
    LPFN_GETACCEPTEXSOCKADDRS m_fn_get_accept_ex_sockaddrs{nullptr};
    LPFN_TRANSMITFILE m_fn_transmit_file{nullptr};
    std::vector<std::unique_ptr<AcceptContext>> m_accept_pool{};
#else
    /// <summary>
    /// Shared-nothing per-core POSIX reactor owning its multiplexer, sessions, and cross-thread queues.
    /// 無共享每核心 POSIX Reactor，獨佔管理自身之多路復用器、連線表與跨執行緒派發佇列。
    /// </summary>
    struct PosixReactor {
        struct PendingAccept {
            socket_t sock{invalid_socket};
            std::string remote_ip{};
        };
        struct CrossWrite {
            std::weak_ptr<ConnectionSession> session{};
            WriteChunk chunk{};
        };

        std::size_t id{0};
        socket_t listen_fd{invalid_socket};
        bool listen_registered{false};
        std::unique_ptr<detail::IOMultiplexer> multiplexer{};
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
        std::unique_ptr<detail::IoUringProactor> uring{};
        std::unordered_map<std::uint32_t, std::shared_ptr<ConnectionSession>> uring_conns{};
        std::uint32_t next_conn_id{1u};
#endif
        std::unordered_map<socket_t, std::shared_ptr<ConnectionSession>> sessions{};
        std::mutex inbox_mutex{};
        std::vector<PendingAccept> pending_accepts{};
        std::mutex cross_write_mutex{};
        std::vector<CrossWrite> cross_writes{};
        std::atomic<std::size_t> pending_writes{0};
        std::atomic<std::size_t> pending_cross_writes{0};
        std::int64_t last_watchdog_ms{0};
        std::thread thread{};

        auto wake() noexcept -> void {
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            if (uring && uring->is_valid()) {
                uring->wake();
                return;
            }
#endif
            if (multiplexer) {
                multiplexer->wake();
            }
        }
    };

    std::vector<std::unique_ptr<PosixReactor>> m_reactors{};
    std::atomic<std::size_t> m_rr_next{0};
    bool m_using_reuseport{false};

    static auto current_posix_reactor() noexcept -> PosixReactor*& {
        thread_local PosixReactor* ptr{nullptr};
        return ptr;
    }
#endif

public:
    Server() = default;

    ~Server() {
        stop();
    }

    Server& set_doc_options(DocOptions options) noexcept {
        m_doc_options = std::move(options);
        return *this;
    }

    Server& enable_docs(const bool enable = true) noexcept {
        m_doc_options.enabled = enable;
        return *this;
    }

    Server& enable_swagger(const bool enable = true) noexcept {
        m_doc_options.enable_swagger = enable;
        return *this;
    }

    Server& enable_scalar(const bool enable = true) noexcept {
        m_doc_options.enable_scalar = enable;
        return *this;
    }

    COMPAT_NODISCARD auto get_doc_options() const noexcept -> const DocOptions& {
        return m_doc_options;
    }

    auto set_limits(const ServerLimits& limits) noexcept -> Server& {
        m_limits = limits;
        return *this;
    }

    auto set_max_connections(const std::size_t max_conns) noexcept -> Server& {
        m_limits.max_connections = max_conns;
        return *this;
    }

    COMPAT_NODISCARD auto get_limits() const noexcept -> const ServerLimits& {
        return m_limits;
    }

    /// <summary>
    /// Sets the number of per-core POSIX reactor threads (0 = auto-detect hardware concurrency).
    /// 設定 POSIX 每核心 Reactor 執行緒數量（0 代表自動偵測硬體核心數）。
    /// </summary>
    auto set_reactor_threads(const std::size_t count) noexcept -> Server& {
        m_reactor_threads = count;
        return *this;
    }

    COMPAT_NODISCARD auto get_reactor_threads() const noexcept -> std::size_t {
        return m_reactor_threads;
    }

    /// <summary>
    /// Configures server-side TLS options (requires -DHTTPLIB23_ENABLE_TLS=1).
    /// 設定伺服器端 TLS 選項（需編譯旗標 -DHTTPLIB23_ENABLE_TLS=1）。
    /// </summary>
    auto set_tls_options(TlsServerOptions opts) noexcept -> Server& {
        m_tls_options = std::move(opts);
        return *this;
    }

    /// <summary>
    /// Convenience method enabling TLS with provided options and starting the listener.
    /// 便捷啟動函式：套用 TLS 設定並啟動監聽。
    /// </summary>
    auto listen_tls(const std::string& host, const std::uint16_t port, TlsServerOptions opts) -> bool {
        opts.enabled = true;
        set_tls_options(std::move(opts));
        return listen(host, port);
    }

    FluentRoute Get(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::GET, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Post(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::POST, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Put(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::PUT, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Delete(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::DELETE, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Patch(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::PATCH, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Options(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::OPTIONS, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Head(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::HEAD, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    void Use(MiddlewareFunc mw) {
        if (!mw) {
            throw std::invalid_argument("Middleware cannot be empty");
        }
        m_middlewares.push_back(std::move(mw));
    }

    /// <summary>
    /// Registers a post-handler response middleware executed before HTTP response serialization.
    /// 註冊回應後置中介層，於路由處理完成後、回應序列化送出前執行（不影響 SSE / WebSocket）。
    /// </summary>
    auto UseAfter(ResponseMiddlewareFunc mw) -> Server& {
        if (!mw) {
            throw std::invalid_argument("Response middleware cannot be empty");
        }
        m_after_middlewares.push_back(std::move(mw));
        return *this;
    }

    /// <summary>
    /// Enables automatic gzip/zstd response compression middleware.
    /// 啟用自動 gzip/zstd 回應壓縮中介層。
    /// </summary>
    auto enable_compression(CompressionOptions opts = CompressionOptions{}) -> Server& {
        return UseAfter(make_compression_middleware(std::move(opts)));
    }

    /// <summary>
    /// Registers a Server-Sent Events (SSE) streaming endpoint executed on the worker ThreadPool.
    /// 註冊伺服器推送事件（SSE）串流端點，於背景 ThreadPool 執行以避免阻塞 IOCP 執行緒。
    /// </summary>
    auto Sse(std::string path, SseHandler handler) -> Server& {
        if (!handler) {
            throw std::invalid_argument("SSE handler cannot be empty");
        }
        m_sse_handlers[path] = std::move(handler);
        m_router.add_route(Method::GET, std::move(path), "Server-Sent Events Stream");
        return *this;
    }

    /// <summary>
    /// Registers an RFC 6455 WebSocket endpoint handling Upgrade handshake and framed messaging.
    /// 註冊 RFC 6455 WebSocket 端點，自動處理交握升級與訊框訊息派發。
    /// </summary>
    auto Ws(std::string path, WebSocketCallbacks callbacks) -> Server& {
        m_ws_handlers[path] = std::move(callbacks);
        m_router.add_route(Method::GET, std::move(path), "WebSocket Endpoint");
        return *this;
    }

    bool listen(const std::string& host, const uint16_t port) {
        if (m_tls_options.enabled) {
#if defined(HTTPLIB23_ENABLE_TLS)
            m_tls_ctx = std::make_unique<detail::TlsServerContext>();
            if (!m_tls_ctx->init(m_tls_options)) {
                m_tls_ctx.reset();
                return false;
            }
#else
            return false;
#endif
        } else {
#if defined(HTTPLIB23_ENABLE_TLS)
            m_tls_ctx.reset();
#endif
        }

        if (m_doc_options.enabled) {
            if (!m_doc_options.openapi_path.empty()) {
                const std::string title = m_doc_options.title;
                const std::string version = m_doc_options.version;
                m_router.add_route(Method::GET, m_doc_options.openapi_path, "Get OpenAPI 3.0 JSON Specification").handler = [this, title, version](const Request&, Response& res) {
                    res.set_json(OpenApiGenerator::generate_spec(m_router.get_routes(), title, version));
                };
            }

            if (m_doc_options.enable_swagger && !m_doc_options.swagger_path.empty() && !m_doc_options.openapi_path.empty()) {
                const std::string openapi_url = m_doc_options.openapi_path;
                const std::string title = m_doc_options.title + " - Swagger UI";
                m_router.add_route(Method::GET, m_doc_options.swagger_path, "Interactive Swagger API Documentation").handler = [openapi_url, title](const Request&, Response& res) {
                    res.set_content(SwaggerDocGenerator::generate_html(openapi_url, title), "text/html; charset=utf-8");
                };
            }

            if (m_doc_options.enable_scalar && !m_doc_options.scalar_path.empty() && !m_doc_options.openapi_path.empty()) {
                const std::string openapi_url = m_doc_options.openapi_path;
                const std::string title = m_doc_options.title + " - Scalar UI";
                m_router.add_route(Method::GET, m_doc_options.scalar_path, "Interactive Scalar API Documentation").handler = [openapi_url, title](const Request&, Response& res) {
                    res.set_content(ScalarDocGenerator::generate_html(openapi_url, title), "text/html; charset=utf-8");
                };
            }
        }

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        m_iocp = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
        if (m_iocp == NULL) return false;

        // Resolve bind address supporting IPv4, IPv6, Dual-Stack ("::" with IPV6_V6ONLY=0), and hostnames.
        // 解析監聽位址，支援 IPv4、IPv6、雙棧（"::" 搭配 IPV6_V6ONLY=0）與主機名稱。
        sockaddr_storage bind_addr{};
        int bind_addr_len = 0;
        int bind_family = AF_INET;
        std::string clean_host = host;
        if (clean_host.size() >= 2 && clean_host.front() == '[' && clean_host.back() == ']') {
            clean_host = clean_host.substr(1, clean_host.size() - 2);
        }

        sockaddr_in addr4{};
        sockaddr_in6 addr6{};
        if (::inet_pton(AF_INET, clean_host.c_str(), &addr4.sin_addr) == 1) {
            addr4.sin_family = AF_INET;
            addr4.sin_port = htons(port);
            std::memcpy(&bind_addr, &addr4, sizeof(addr4));
            bind_addr_len = static_cast<int>(sizeof(addr4));
            bind_family = AF_INET;
        } else if (::inet_pton(AF_INET6, clean_host.c_str(), &addr6.sin6_addr) == 1) {
            addr6.sin6_family = AF_INET6;
            addr6.sin6_port = htons(port);
            std::memcpy(&bind_addr, &addr6, sizeof(addr6));
            bind_addr_len = static_cast<int>(sizeof(addr6));
            bind_family = AF_INET6;
        } else {
            addrinfo hints{}, *res = nullptr;
            hints.ai_family = AF_UNSPEC;
            hints.ai_socktype = SOCK_STREAM;
            hints.ai_protocol = IPPROTO_TCP;
            hints.ai_flags = AI_PASSIVE;
            const std::string port_str = std::to_string(port);
            if (::getaddrinfo(clean_host.empty() ? nullptr : clean_host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
                CloseHandle(m_iocp);
                m_iocp = INVALID_HANDLE_VALUE;
                return false;
            }
            std::memcpy(&bind_addr, res->ai_addr, res->ai_addrlen);
            bind_addr_len = static_cast<int>(res->ai_addrlen);
            bind_family = res->ai_family;
            ::freeaddrinfo(res);
        }

        const socket_t listen_fd = WSASocketW(bind_family, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
        if (listen_fd == invalid_socket) {
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }
        m_listen_socket.store(listen_fd, std::memory_order_release);

        BOOL reuse = TRUE;
        setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
        if (bind_family == AF_INET6 && clean_host == "::") {
            DWORD v6only = 0;
            ::setsockopt(listen_fd, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&v6only), sizeof(v6only));
        }

        if (bind(listen_fd, reinterpret_cast<sockaddr*>(&bind_addr), bind_addr_len) == socket_error_val) {
            close_socket(listen_fd);
            m_listen_socket.store(invalid_socket, std::memory_order_release);
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }

        if (::listen(listen_fd, SOMAXCONN) == socket_error_val) {
            close_socket(listen_fd);
            m_listen_socket.store(invalid_socket, std::memory_order_release);
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }

        m_running = true;
        m_accepting.store(true, std::memory_order_release);
        m_iocp_draining.store(false, std::memory_order_release);
        m_pending_io.store(0, std::memory_order_release);
        m_listen_family = bind_family;
        m_pool = std::make_unique<ThreadPool>();

        if (!load_accept_extensions()) {
            m_running = false;
            close_socket(listen_fd);
            m_listen_socket.store(invalid_socket, std::memory_order_release);
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }
        if (CreateIoCompletionPort(reinterpret_cast<HANDLE>(listen_fd), m_iocp, static_cast<ULONG_PTR>(listen_fd), 0) == NULL) {
            m_running = false;
            close_socket(listen_fd);
            m_listen_socket.store(invalid_socket, std::memory_order_release);
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }

        const size_t thread_count = std::max<size_t>(2, std::thread::hardware_concurrency());
        for (size_t i = 0; i < thread_count; ++i) {
            m_iocp_threads.emplace_back([this]() { iocp_worker_loop(); });
        }

        // Pre-post AcceptEx pool to eliminate dedicated blocking accept thread.
        // 預先投遞 AcceptEx 連線池以消除阻塞式 accept 執行緒。
        m_accept_pool.clear();
        m_accept_pool.reserve(ACCEPT_POOL_SIZE);
        for (std::size_t i = 0; i < ACCEPT_POOL_SIZE; ++i) {
            auto ctx = std::make_unique<AcceptContext>();
            post_accept(ctx.get());
            m_accept_pool.push_back(std::move(ctx));
        }

        m_watchdog_thread = std::thread([this]() { timeout_watchdog_loop(); });
        return true;
#else
        // Resolve bind address supporting IPv4, IPv6, Dual-Stack ("::" with IPV6_V6ONLY=0), and hostnames.
        // 解析監聽位址，支援 IPv4、IPv6、雙棧（"::" 搭配 IPV6_V6ONLY=0）與主機名稱。
        sockaddr_storage bind_addr{};
        socklen_t bind_addr_len = 0;
        int bind_family = AF_INET;
        std::string clean_host = host;
        if (clean_host.size() >= 2 && clean_host.front() == '[' && clean_host.back() == ']') {
            clean_host = clean_host.substr(1, clean_host.size() - 2);
        }

        sockaddr_in addr4{};
        sockaddr_in6 addr6{};
        if (::inet_pton(AF_INET, clean_host.c_str(), &addr4.sin_addr) == 1) {
            addr4.sin_family = AF_INET;
            addr4.sin_port = htons(port);
            std::memcpy(&bind_addr, &addr4, sizeof(addr4));
            bind_addr_len = static_cast<socklen_t>(sizeof(addr4));
            bind_family = AF_INET;
        } else if (::inet_pton(AF_INET6, clean_host.c_str(), &addr6.sin6_addr) == 1) {
            addr6.sin6_family = AF_INET6;
            addr6.sin6_port = htons(port);
            std::memcpy(&bind_addr, &addr6, sizeof(addr6));
            bind_addr_len = static_cast<socklen_t>(sizeof(addr6));
            bind_family = AF_INET6;
        } else {
            addrinfo hints{}, *res = nullptr;
            hints.ai_family = AF_UNSPEC;
            hints.ai_socktype = SOCK_STREAM;
            hints.ai_protocol = IPPROTO_TCP;
            hints.ai_flags = AI_PASSIVE;
            const std::string port_str = std::to_string(port);
            if (::getaddrinfo(clean_host.empty() ? nullptr : clean_host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
                return false;
            }
            std::memcpy(&bind_addr, res->ai_addr, res->ai_addrlen);
            bind_addr_len = static_cast<socklen_t>(res->ai_addrlen);
            bind_family = res->ai_family;
            ::freeaddrinfo(res);
        }

        const std::size_t num_reactors = (m_reactor_threads == 0)
            ? std::max<std::size_t>(1, std::min<std::size_t>(64, static_cast<std::size_t>(std::thread::hardware_concurrency())))
            : m_reactor_threads;

        m_reactors.clear();
        m_reactors.reserve(num_reactors);
        m_using_reuseport = false;
        m_rr_next.store(0, std::memory_order_relaxed);

        // Try shared-nothing SO_REUSEPORT (one listen socket per reactor) when port > 0.
        // 當 port > 0 且支援 SO_REUSEPORT 時，嘗試為每個 Reactor 各自綁定獨立監聽 Socket。
        std::vector<socket_t> listen_fds;
#if defined(SO_REUSEPORT)
        if (port > 0 && num_reactors > 1) {
            bool all_ok = true;
            listen_fds.reserve(num_reactors);
            for (std::size_t i = 0; i < num_reactors; ++i) {
                const socket_t fd = create_posix_listen_socket(bind_addr, bind_addr_len, bind_family, clean_host, true);
                if (fd == invalid_socket) {
                    all_ok = false;
                    break;
                }
                listen_fds.push_back(fd);
            }
            if (all_ok) {
                m_using_reuseport = true;
            } else {
                for (const socket_t fd : listen_fds) {
                    close_socket(fd);
                }
                listen_fds.clear();
            }
        }
#endif

        if (listen_fds.empty()) {
            const socket_t single_fd = create_posix_listen_socket(bind_addr, bind_addr_len, bind_family, clean_host, false);
            if (single_fd == invalid_socket) {
                return false;
            }
            listen_fds.push_back(single_fd);
        }

        for (std::size_t i = 0; i < num_reactors; ++i) {
            auto r = std::make_unique<PosixReactor>();
            r->id = i;
            bool using_uring_proactor = false;
#if defined(HTTPLIB23_PLATFORM_LINUX)
#if HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            r->uring = std::make_unique<detail::IoUringProactor>();
            if (r->uring && r->uring->is_valid()) {
                using_uring_proactor = true;
            } else {
                r->uring.reset();
                r->multiplexer = std::make_unique<detail::EpollMultiplexer>();
            }
#else
            r->multiplexer = std::make_unique<detail::EpollMultiplexer>();
#endif
#elif defined(HTTPLIB23_PLATFORM_MACOS)
            r->multiplexer = std::make_unique<detail::KqueueMultiplexer>();
#endif
            if (!using_uring_proactor && !r->multiplexer) {
                for (const socket_t fd : listen_fds) close_socket(fd);
                for (auto& existing : m_reactors) {
                    if (existing->listen_fd != invalid_socket) close_socket(existing->listen_fd);
                }
                m_reactors.clear();
                return false;
            }
            if (i < listen_fds.size()) {
                r->listen_fd = listen_fds[i];
                if (!using_uring_proactor && !r->multiplexer->add_socket(r->listen_fd)) {
                    for (std::size_t j = i; j < listen_fds.size(); ++j) close_socket(listen_fds[j]);
                    for (auto& existing : m_reactors) {
                        if (existing->listen_fd != invalid_socket) close_socket(existing->listen_fd);
                    }
                    m_reactors.clear();
                    return false;
                }
                r->listen_registered = true;
            }
            m_reactors.push_back(std::move(r));
        }

        m_listen_socket.store(m_reactors[0]->listen_fd, std::memory_order_release);
        m_running.store(true, std::memory_order_release);
        m_accepting.store(true, std::memory_order_release);
        m_pool = std::make_unique<ThreadPool>();

        for (std::size_t i = 0; i < m_reactors.size(); ++i) {
            PosixReactor* r_ptr = m_reactors[i].get();
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            if (r_ptr->uring && r_ptr->uring->is_valid()) {
                r_ptr->thread = std::thread([this, r_ptr]() { posix_uring_reactor_loop(*r_ptr); });
                continue;
            }
#endif
            r_ptr->thread = std::thread([this, r_ptr]() { posix_reactor_loop(*r_ptr); });
        }
        return true;
#endif
    }

    /// <summary>
    /// Gracefully stops accepting new connections, waits up to drain_timeout for in-flight
    /// requests to complete, then closes remaining sockets and joins worker threads.
    /// 優雅停止：先停止接受新連線並於 drain_timeout 內等待進行中請求完成，再關閉連線與執行緒。
    /// </summary>
    auto stop(const std::chrono::milliseconds drain_timeout = std::chrono::milliseconds(5000)) noexcept -> void {
        if (!m_running.load(std::memory_order_acquire)) return;

        // Phase 1: stop accepting new connections while workers finish in-flight requests.
        // 階段 1：停止接受新連線，讓工作執行緒繼續完成進行中的請求與回應。
        m_accepting.store(false, std::memory_order_release);
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        const socket_t listen_fd = m_listen_socket.exchange(invalid_socket, std::memory_order_acq_rel);
        if (listen_fd != invalid_socket) {
            close_socket(listen_fd);
        }
#else
        for (auto& r : m_reactors) {
            if (r) {
                r->wake();
            }
        }
#endif

        if (drain_timeout.count() > 0) {
            const auto drain_deadline = std::chrono::steady_clock::now() + drain_timeout;
            while (m_in_flight_requests.load(std::memory_order_acquire) > 0 &&
                   std::chrono::steady_clock::now() < drain_deadline) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            // Also give queued responses a brief moment to flush to the kernel socket buffer.
            const auto flush_wait = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
            while (std::chrono::steady_clock::now() < flush_wait) {
                bool any_writing = false;
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
                {
                    std::lock_guard<std::mutex> lock(m_session_mutex);
                    for (const auto& kv : m_sessions) {
                        if (kv.second && kv.second->is_writing.load(std::memory_order_acquire)) {
                            any_writing = true;
                            break;
                        }
                    }
                }
#else
                for (const auto& r : m_reactors) {
                    if (r && (r->pending_writes.load(std::memory_order_acquire) > 0 ||
                              r->pending_cross_writes.load(std::memory_order_acquire) > 0)) {
                        any_writing = true;
                        break;
                    }
                }
#endif
                if (!any_writing) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        // Phase 2: stop server loop, cancel remaining sessions, and join threads.
        // 階段 2：停止伺服器主迴圈、取消剩餘連線並回收所有執行緒。
        if (!m_running.exchange(false, std::memory_order_acq_rel)) return;

        if (m_accept_thread.joinable()) m_accept_thread.join();
        if (m_watchdog_thread.joinable()) m_watchdog_thread.join();

#if !defined(HTTPLIB23_PLATFORM_WINDOWS)
        for (auto& r : m_reactors) {
            if (r) {
                r->wake();
            }
        }
        // Stop worker pool after signaling stop so no SSE handler queues onto dead reactors.
        for (auto& r : m_reactors) {
            if (r && r->thread.joinable()) {
                r->thread.join();
            }
        }
        m_pool.reset();
        for (auto& r : m_reactors) {
            if (!r) continue;
            std::vector<socket_t> socks;
            socks.reserve(r->sessions.size());
            for (const auto& kv : r->sessions) {
                socks.push_back(kv.first);
            }
            for (const socket_t sock : socks) {
                remove_session_on_reactor(*r, sock);
            }
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            r->uring_conns.clear();
            r->uring.reset();
#endif
            {
                std::lock_guard<std::mutex> lock(r->inbox_mutex);
                for (const auto& pa : r->pending_accepts) {
                    close_socket(pa.sock);
                }
                r->pending_accepts.clear();
            }
            {
                std::lock_guard<std::mutex> lock(r->cross_write_mutex);
                for (auto& cw : r->cross_writes) {
                    cw.chunk.close_file_handle();
                }
                r->cross_writes.clear();
                r->pending_cross_writes.store(0, std::memory_order_relaxed);
            }
            if (r->listen_fd != invalid_socket) {
                close_socket(r->listen_fd);
                r->listen_fd = invalid_socket;
            }
            r->multiplexer.reset();
        }
        m_listen_socket.store(invalid_socket, std::memory_order_release);
        m_reactors.clear();
        m_active_connections.store(0, std::memory_order_release);
#if defined(HTTPLIB23_ENABLE_TLS)
        m_tls_ctx.reset();
#endif
        return;
#endif

        // Cancel & close all active client sessions before waking IOCP workers.
        // 在喚醒結束 IOCP 工作執行緒之前，先取消並關閉所有活躍連線。
        std::vector<socket_t> active_sockets;
        {
            std::lock_guard<std::mutex> lock(m_session_mutex);
            active_sockets.reserve(m_sessions.size());
            for (const auto& pair : m_sessions) {
                active_sockets.push_back(pair.first);
            }
        }
        for (const socket_t sock : active_sockets) {
            remove_session(sock);
        }

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        // Wait briefly for cancelled overlapped completions to release session refs.
        // 短暫等待已取消的 Overlapped 完成通知，確保 Session 參考計數完全釋放。
        const auto wait_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (m_pending_io.load(std::memory_order_acquire) > 0 &&
               std::chrono::steady_clock::now() < wait_deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        m_iocp_draining.store(true, std::memory_order_release);
        if (m_iocp != INVALID_HANDLE_VALUE) {
            for (std::size_t i = 0; i < m_iocp_threads.size(); ++i) {
                PostQueuedCompletionStatus(m_iocp, 0, 0, NULL);
            }
        }
        for (auto& th : m_iocp_threads) {
            if (th.joinable()) th.join();
        }
        m_iocp_threads.clear();

        // Free AcceptEx contexts only after all IOCP workers have exited.
        // 待所有 IOCP 工作執行緒結束後才釋放 AcceptEx 上下文。
        for (auto& ctx : m_accept_pool) {
            if (ctx && ctx->accept_socket != invalid_socket) {
                close_socket(ctx->accept_socket);
                ctx->accept_socket = invalid_socket;
            }
        }
        m_accept_pool.clear();

        if (m_iocp != INVALID_HANDLE_VALUE) {
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
        }
        m_pool.reset();
#if defined(HTTPLIB23_ENABLE_TLS)
        m_tls_ctx.reset();
#endif
#endif
    }

private:
    static auto format_sockaddr_ip(const sockaddr* addr) -> std::string {
        if (!addr) return "";
        char ip_buf[INET6_ADDRSTRLEN]{};
        if (addr->sa_family == AF_INET) {
            const auto* s4 = reinterpret_cast<const sockaddr_in*>(addr);
            if (::inet_ntop(AF_INET, &s4->sin_addr, ip_buf, sizeof(ip_buf))) {
                return std::string(ip_buf);
            }
        } else if (addr->sa_family == AF_INET6) {
            const auto* s6 = reinterpret_cast<const sockaddr_in6*>(addr);
            if (::inet_ntop(AF_INET6, &s6->sin6_addr, ip_buf, sizeof(ip_buf))) {
                return std::string(ip_buf);
            }
        }
        return "";
    }

#if !defined(HTTPLIB23_PLATFORM_WINDOWS)
    static auto create_posix_listen_socket(
        const sockaddr_storage& bind_addr,
        const socklen_t bind_addr_len,
        const int bind_family,
        const std::string& clean_host,
        const bool enable_reuseport
    ) noexcept -> socket_t {
        const socket_t fd = ::socket(bind_family, SOCK_STREAM, IPPROTO_TCP);
        if (fd == invalid_socket) return invalid_socket;

        int reuse = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#if defined(SO_REUSEPORT)
        if (enable_reuseport) {
            int reuseport = 1;
            if (::setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&reuseport), sizeof(reuseport)) != 0) {
                close_socket(fd);
                return invalid_socket;
            }
        }
#else
        (void)enable_reuseport;
#endif
        if (bind_family == AF_INET6 && clean_host == "::") {
            int v6only = 0;
            ::setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&v6only), sizeof(v6only));
        }
        set_nonblocking(fd);

        if (::bind(fd, reinterpret_cast<const sockaddr*>(&bind_addr), bind_addr_len) == socket_error_val) {
            close_socket(fd);
            return invalid_socket;
        }

        if (::listen(fd, SOMAXCONN) == socket_error_val) {
            close_socket(fd);
            return invalid_socket;
        }
        return fd;
    }

    static auto set_session_writing(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session, const bool writing) noexcept -> void {
        const bool prev = session->is_writing.exchange(writing, std::memory_order_acq_rel);
        if (!prev && writing) {
            reactor.pending_writes.fetch_add(1, std::memory_order_acq_rel);
        } else if (prev && !writing) {
            reactor.pending_writes.fetch_sub(1, std::memory_order_acq_rel);
        }
    }

    static auto clear_posix_write_queue(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        for (auto& ch : session->write_queue) {
            ch.close_file_handle();
        }
        session->write_queue.clear();
        session->write_in_progress = false;
        set_session_writing(reactor, session, false);
    }

    static auto advance_posix_chunk(WriteChunk& front, std::size_t remaining) noexcept -> void {
        if (front.header_offset < front.header.size()) {
            const std::size_t h_rem = front.header.size() - front.header_offset;
            const std::size_t consumed = (remaining < h_rem) ? remaining : h_rem;
            front.header_offset += consumed;
            remaining -= consumed;
        }
        if (remaining > 0 && front.body_offset < front.body.size()) {
            const std::size_t b_rem = front.body.size() - front.body_offset;
            const std::size_t consumed = (remaining < b_rem) ? remaining : b_rem;
            front.body_offset += consumed;
        }
    }

    static auto write_503_nonblocking(const socket_t client_sock) noexcept -> void {
        static constexpr char RESP_503[] =
            "HTTP/1.1 503 Service Unavailable\r\n"
            "Content-Type: text/plain\r\n"
            "Content-Length: 19\r\n"
            "Connection: close\r\n\r\n"
            "Service Unavailable";
#if defined(HTTPLIB23_PLATFORM_LINUX)
        const ssize_t rc = ::send(client_sock, RESP_503, sizeof(RESP_503) - 1, MSG_NOSIGNAL);
#else
        const ssize_t rc = ::send(client_sock, RESP_503, sizeof(RESP_503) - 1, 0);
#endif
        (void)rc;
        ::shutdown(client_sock, SHUT_WR);
        close_socket(client_sock);
    }

    static auto set_posix_write_interest(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session, const bool enable) noexcept -> void {
        if (!session || !reactor.multiplexer || session->closed.load(std::memory_order_acquire)) return;
        if (session->write_interest != enable) {
            session->write_interest = enable;
            (void)reactor.multiplexer->set_write_interest(session->socket, enable);
        }
    }

    auto remove_session_on_reactor(PosixReactor& reactor, const socket_t sock) noexcept -> void {
        const auto it = reactor.sessions.find(sock);
        if (it == reactor.sessions.end()) return;
        std::shared_ptr<ConnectionSession> session = std::move(it->second);
        reactor.sessions.erase(it);
        if (m_active_connections.load(std::memory_order_acquire) > 0) {
            m_active_connections.fetch_sub(1, std::memory_order_acq_rel);
        }
        if (!session) return;
        std::lock_guard<std::mutex> wlock(session->write_mutex);
        if (session->closed.exchange(true, std::memory_order_acq_rel)) return;
        clear_posix_write_queue(reactor, session);
        if (reactor.multiplexer) {
            reactor.multiplexer->remove_socket(sock);
        }
        close_socket(sock);
    }

    /// <summary>
    /// Drives the POSIX per-session async write queue using non-blocking writev() and zero-copy sendfile().
    /// 使用非阻塞 writev() 與零拷貝 sendfile() 推進 POSIX 每連線非同步寫入佇列。
    /// </summary>
    auto drive_posix_writes(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!session || session->closed.load(std::memory_order_acquire)) return;

        bool need_close = false;
        bool write_error = false;
        {
            std::lock_guard<std::mutex> lock(session->write_mutex);
            if (session->closed.load(std::memory_order_acquire)) return;

            while (!session->write_queue.empty()) {
                WriteChunk& front = session->write_queue.front();

                if (front.is_file) {
                    while (front.header_offset < front.header.size()) {
                        const char* ptr = front.header.data() + front.header_offset;
                        const std::size_t rem = front.header.size() - front.header_offset;
#if defined(HTTPLIB23_PLATFORM_LINUX)
                        const ssize_t n = ::send(session->socket, ptr, rem, MSG_NOSIGNAL);
#else
                        const ssize_t n = ::send(session->socket, ptr, rem, 0);
#endif
                        if (n > 0) {
                            front.header_offset += static_cast<std::size_t>(n);
                            session->touch();
                        } else if (n < 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                session->write_in_progress = true;
                                set_session_writing(reactor, session, true);
                                set_posix_write_interest(reactor, session, true);
                                return;
                            }
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        } else {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
                    }
                    if (write_error) break;

                    if (front.file_fd < 0) {
                        front.file_fd = ::open(front.file_path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                        if (front.file_fd < 0) {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
                    }

                    bool would_block = false;
                    while (front.file_remaining > 0) {
                        static constexpr std::uint64_t MAX_SENDFILE_SLICE = 16ULL * 1024ULL * 1024ULL;
                        const std::uint64_t slice = (front.file_remaining > MAX_SENDFILE_SLICE) ? MAX_SENDFILE_SLICE : front.file_remaining;
#if defined(HTTPLIB23_PLATFORM_LINUX)
                        off_t off = static_cast<off_t>(front.file_offset);
                        const ssize_t sent = ::sendfile(session->socket, front.file_fd, &off, static_cast<std::size_t>(slice));
                        if (sent > 0) {
                            front.file_offset += static_cast<std::uint64_t>(sent);
                            front.file_remaining -= static_cast<std::uint64_t>(sent);
                            session->touch();
                        } else if (sent < 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                would_block = true;
                                break;
                            }
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        } else {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
#elif defined(HTTPLIB23_PLATFORM_MACOS)
                        off_t len = static_cast<off_t>(slice);
                        const int rc = ::sendfile(front.file_fd, session->socket, static_cast<off_t>(front.file_offset), &len, nullptr, 0);
                        if (len > 0) {
                            front.file_offset += static_cast<std::uint64_t>(len);
                            front.file_remaining -= static_cast<std::uint64_t>(len);
                            session->touch();
                        }
                        if (rc != 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                would_block = true;
                                break;
                            }
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        } else if (len == 0) {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
#else
                        clear_posix_write_queue(reactor, session);
                        write_error = true;
                        break;
#endif
                    }
                    if (write_error) break;
                    if (would_block) {
                        session->write_in_progress = true;
                        set_session_writing(reactor, session, true);
                        set_posix_write_interest(reactor, session, true);
                        return;
                    }
                } else {
                    struct iovec iov[2]{};
                    int iov_cnt = 0;
                    if (front.header_offset < front.header.size()) {
                        iov[iov_cnt].iov_base = const_cast<char*>(front.header.data() + front.header_offset);
                        iov[iov_cnt].iov_len = front.header.size() - front.header_offset;
                        ++iov_cnt;
                    }
                    if (front.body_offset < front.body.size()) {
                        iov[iov_cnt].iov_base = const_cast<char*>(front.body.data() + front.body_offset);
                        iov[iov_cnt].iov_len = front.body.size() - front.body_offset;
                        ++iov_cnt;
                    }
                    if (iov_cnt > 0) {
                        const ssize_t n = ::writev(session->socket, iov, iov_cnt);
                        if (n > 0) {
                            advance_posix_chunk(front, static_cast<std::size_t>(n));
                            session->touch();
                            if (!front.is_complete()) {
                                continue;
                            }
                        } else if (n < 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                session->write_in_progress = true;
                                set_session_writing(reactor, session, true);
                                set_posix_write_interest(reactor, session, true);
                                return;
                            }
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        } else {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
                    }
                }

                if (front.is_complete()) {
                    front.close_file_handle();
                    const bool close_after = front.close_after;
                    session->write_queue.pop_front();
                    if (close_after) {
                        clear_posix_write_queue(reactor, session);
                        set_posix_write_interest(reactor, session, false);
                        need_close = true;
                        break;
                    }
                }
            }

            if (!need_close && !write_error) {
                session->write_in_progress = false;
                set_session_writing(reactor, session, false);
                set_posix_write_interest(reactor, session, false);
            }
        }

        if (need_close) {
            ::shutdown(session->socket, SHUT_WR);
            remove_session_on_reactor(reactor, session->socket);
        } else if (write_error) {
            remove_session_on_reactor(reactor, session->socket);
        }
    }

    auto enqueue_write_posix(const std::shared_ptr<ConnectionSession>& session, WriteChunk chunk) noexcept -> bool {
        if (!session || session->closed.load(std::memory_order_acquire)) return false;
        const std::size_t target_id = session->reactor_id;
        if (target_id >= m_reactors.size() || !m_reactors[target_id]) return false;

        PosixReactor& reactor = *m_reactors[target_id];
        if (current_posix_reactor() == &reactor) {
            {
                std::lock_guard<std::mutex> lock(session->write_mutex);
                if (session->closed.load(std::memory_order_acquire)) return false;
                session->write_queue.push_back(std::move(chunk));
                session->write_in_progress = true;
                set_session_writing(reactor, session, true);
            }
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            if (reactor.uring && reactor.uring->is_valid()) {
                drive_uring_writes(reactor, session);
                return true;
            }
#endif
            drive_posix_writes(reactor, session);
            return true;
        }

        if (!m_running.load(std::memory_order_acquire)) return false;
        {
            std::lock_guard<std::mutex> lock(reactor.cross_write_mutex);
            typename PosixReactor::CrossWrite cw{};
            cw.session = session;
            cw.chunk = std::move(chunk);
            reactor.cross_writes.push_back(std::move(cw));
            reactor.pending_cross_writes.fetch_add(1, std::memory_order_acq_rel);
        }
        reactor.wake();
        return true;
    }

    auto register_client_on_reactor(PosixReactor& reactor, const socket_t client_sock, std::string remote_ip) noexcept -> void {
        if (m_limits.max_connections > 0 &&
            m_active_connections.load(std::memory_order_acquire) >= m_limits.max_connections) {
            write_503_nonblocking(client_sock);
            return;
        }

        auto session = m_session_pool->acquire(client_sock);
        session->reactor_id = reactor.id;
        session->remote_ip = std::move(remote_ip);
#if defined(HTTPLIB23_ENABLE_TLS)
        if (m_tls_ctx) {
            session->tls = m_tls_ctx->create_session();
            if (!session->tls) {
                close_socket(client_sock);
                return;
            }
        }
#endif
        reactor.sessions[client_sock] = session;
        m_active_connections.fetch_add(1, std::memory_order_acq_rel);

#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
        if (reactor.uring && reactor.uring->is_valid()) {
            const std::uint32_t cid = reactor.next_conn_id++;
            if (reactor.next_conn_id == 0u) reactor.next_conn_id = 1u;
            session->uring_conn_id = cid;
            reactor.uring_conns[cid] = session;
            submit_uring_recv(reactor, session);
            return;
        }
#endif

        if (!reactor.multiplexer->add_socket(client_sock)) {
            remove_session_on_reactor(reactor, client_sock);
        }
    }

#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
    auto maybe_reap_uring_conn(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!session) return;
        if (session->closed.load(std::memory_order_acquire) &&
            !session->uring_recv_in_flight &&
            !session->uring_send_in_flight &&
            !session->uring_poll_sendfile) {
            clear_posix_write_queue(reactor, session);
            reactor.uring_conns.erase(session->uring_conn_id);
        }
    }

    auto close_uring_session(PosixReactor& reactor, const socket_t sock) noexcept -> void {
        const auto it = reactor.sessions.find(sock);
        if (it == reactor.sessions.end()) return;
        std::shared_ptr<ConnectionSession> session = std::move(it->second);
        reactor.sessions.erase(it);
        if (m_active_connections.load(std::memory_order_acquire) > 0) {
            m_active_connections.fetch_sub(1, std::memory_order_acq_rel);
        }
        if (!session) return;
        if (session->closed.exchange(true, std::memory_order_acq_rel)) return;
        set_session_writing(reactor, session, false);
        close_socket(sock);
        if (!session->uring_send_in_flight && !session->uring_poll_sendfile) {
            std::lock_guard<std::mutex> wlock(session->write_mutex);
            clear_posix_write_queue(reactor, session);
        }
        maybe_reap_uring_conn(reactor, session);
    }

    auto submit_uring_recv(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!reactor.uring || !session || session->uring_recv_in_flight ||
            session->closed.load(std::memory_order_acquire) || session->closing_after_write) {
            return;
        }
        bool ok = false;
        if (reactor.uring->buf_mode() != detail::IoUringProactor::BufMode::None) {
            ok = reactor.uring->submit_recv_pbuf(session->socket, session->uring_conn_id);
        } else {
            if (session->uring_fallback_rx.size() < detail::IoUringProactor::PBUF_SIZE) {
                session->uring_fallback_rx.resize(detail::IoUringProactor::PBUF_SIZE);
            }
            ok = reactor.uring->submit_recv_buf(
                session->socket, session->uring_conn_id,
                &session->uring_fallback_rx[0], session->uring_fallback_rx.size()
            );
        }
        if (ok) {
            session->uring_recv_in_flight = true;
        }
    }

    /// <summary>
    /// Drives async write queue using io_uring IORING_OP_SEND/WRITEV and non-blocking sendfile().
    /// 使用 io_uring IORING_OP_SEND/WRITEV 與非阻塞 sendfile() 推進非同步寫入佇列。
    /// </summary>
    auto drive_uring_writes(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!reactor.uring || !session || session->closed.load(std::memory_order_acquire) ||
            session->uring_send_in_flight || session->uring_poll_sendfile) {
            return;
        }

        bool need_close = false;
        bool write_error = false;
        {
            std::lock_guard<std::mutex> lock(session->write_mutex);
            if (session->closed.load(std::memory_order_acquire)) return;

            while (!session->write_queue.empty()) {
                WriteChunk& front = session->write_queue.front();

                if (front.is_file) {
                    if (front.header_offset < front.header.size()) {
                        const char* ptr = front.header.data() + front.header_offset;
                        const std::size_t rem = front.header.size() - front.header_offset;
                        if (reactor.uring->submit_send(session->socket, session->uring_conn_id, ptr, rem)) {
                            session->uring_send_in_flight = true;
                            session->write_in_progress = true;
                            set_session_writing(reactor, session, true);
                            return;
                        }
                        write_error = true;
                        break;
                    }

                    if (front.file_fd < 0) {
                        front.file_fd = ::open(front.file_path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                        if (front.file_fd < 0) {
                            write_error = true;
                            break;
                        }
                    }

                    bool would_block = false;
                    while (front.file_remaining > 0) {
                        static constexpr std::uint64_t MAX_SENDFILE_SLICE = 16ULL * 1024ULL * 1024ULL;
                        const std::uint64_t slice = (front.file_remaining > MAX_SENDFILE_SLICE) ? MAX_SENDFILE_SLICE : front.file_remaining;
                        off_t off = static_cast<off_t>(front.file_offset);
                        const ssize_t sent = ::sendfile(session->socket, front.file_fd, &off, static_cast<std::size_t>(slice));
                        if (sent > 0) {
                            front.file_offset += static_cast<std::uint64_t>(sent);
                            front.file_remaining -= static_cast<std::uint64_t>(sent);
                            session->touch();
                        } else if (sent < 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                would_block = true;
                                break;
                            }
                            write_error = true;
                            break;
                        } else {
                            write_error = true;
                            break;
                        }
                    }
                    if (write_error) break;
                    if (would_block) {
                        if (reactor.uring->submit_poll_sendfile(session->socket, session->uring_conn_id)) {
                            session->uring_poll_sendfile = true;
                            session->write_in_progress = true;
                            set_session_writing(reactor, session, true);
                            return;
                        }
                        write_error = true;
                        break;
                    }
                } else {
                    std::uint32_t iov_cnt = 0u;
                    if (front.header_offset < front.header.size()) {
                        session->uring_iov[iov_cnt].iov_base = const_cast<char*>(front.header.data() + front.header_offset);
                        session->uring_iov[iov_cnt].iov_len = front.header.size() - front.header_offset;
                        ++iov_cnt;
                    }
                    if (front.body_offset < front.body.size()) {
                        session->uring_iov[iov_cnt].iov_base = const_cast<char*>(front.body.data() + front.body_offset);
                        session->uring_iov[iov_cnt].iov_len = front.body.size() - front.body_offset;
                        ++iov_cnt;
                    }
                    if (iov_cnt == 1u) {
                        if (reactor.uring->submit_send(
                                session->socket, session->uring_conn_id,
                                static_cast<const char*>(session->uring_iov[0].iov_base),
                                session->uring_iov[0].iov_len)) {
                            session->uring_send_in_flight = true;
                            session->write_in_progress = true;
                            set_session_writing(reactor, session, true);
                            return;
                        }
                        write_error = true;
                        break;
                    } else if (iov_cnt == 2u) {
                        if (reactor.uring->submit_writev(session->socket, session->uring_conn_id, session->uring_iov, 2u)) {
                            session->uring_send_in_flight = true;
                            session->write_in_progress = true;
                            set_session_writing(reactor, session, true);
                            return;
                        }
                        write_error = true;
                        break;
                    }
                }

                if (front.is_complete()) {
                    front.close_file_handle();
                    const bool close_after = front.close_after;
                    session->write_queue.pop_front();
                    if (close_after) {
                        clear_posix_write_queue(reactor, session);
                        need_close = true;
                        break;
                    }
                }
            }

            if (!need_close && !write_error) {
                session->write_in_progress = false;
                set_session_writing(reactor, session, false);
            }
        }

        if (need_close) {
            ::shutdown(session->socket, SHUT_WR);
            close_uring_session(reactor, session->socket);
        } else if (write_error) {
            close_uring_session(reactor, session->socket);
        }
    }
#endif
#endif

    auto send_wire_bytes(const std::shared_ptr<ConnectionSession>& session, std::string bytes, const bool close_after = false) noexcept -> bool {
        if (!session || session->closed.load(std::memory_order_acquire)) return false;
        session->touch();
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        WriteChunk chunk;
        chunk.header = std::move(bytes);
        chunk.close_after = close_after;
        enqueue_write(session, std::move(chunk));
        return true;
#else
        WriteChunk chunk;
        chunk.header = std::move(bytes);
        chunk.close_after = close_after;
        return enqueue_write_posix(session, std::move(chunk));
#endif
    }

    auto send_raw_bytes(const std::shared_ptr<ConnectionSession>& session, std::string bytes, const bool close_after = false) noexcept -> bool {
        if (!session || session->closed.load(std::memory_order_acquire)) return false;
#if defined(HTTPLIB23_ENABLE_TLS)
        if (session->tls) {
            std::string encrypted;
            if (!bytes.empty()) {
                if (!session->tls->encrypt(bytes.data(), bytes.size(), encrypted)) {
                    return false;
                }
            }
            return send_wire_bytes(session, std::move(encrypted), close_after);
        }
#endif
        return send_wire_bytes(session, std::move(bytes), close_after);
    }

    auto process_socket_bytes(const std::shared_ptr<ConnectionSession>& session, const char* data, const std::size_t len) noexcept -> bool {
#if defined(HTTPLIB23_ENABLE_TLS)
        if (session->tls) {
            std::string to_wire;
            std::string plaintext;
            const bool tls_ok = session->tls->process_incoming(data, len, to_wire, plaintext);
            if (!to_wire.empty()) {
                (void)send_wire_bytes(session, std::move(to_wire), false);
            }
            if (!tls_ok) {
                return false;
            }
            if (!plaintext.empty()) {
                return process_read_bytes(session, plaintext.data(), plaintext.size());
            }
            return true;
        }
#endif
        return process_read_bytes(session, data, len);
    }

    auto process_ws_bytes(const std::shared_ptr<ConnectionSession>& session, const char* data, const std::size_t len) noexcept -> bool {
        session->touch();
        session->ws_decoder.append(string_view(data, len));

        while (!session->closed.load(std::memory_order_acquire)) {
            WsFrame frame{};
            const auto res = session->ws_decoder.next_frame(frame, m_limits.max_body_size);
            if (res == WsFrameDecoder::Result::NeedMore) {
                return true;
            }
            if (res == WsFrameDecoder::Result::PayloadTooLarge) {
                if (session->ws_session) {
                    if (session->ws_callbacks.on_error) {
                        session->ws_callbacks.on_error(*session->ws_session, "WebSocket payload too large");
                    }
                    session->ws_session->close(1009u, "Message too big");
                }
                return false;
            }
            if (res == WsFrameDecoder::Result::ProtocolError) {
                if (session->ws_session) {
                    if (session->ws_callbacks.on_error) {
                        session->ws_callbacks.on_error(*session->ws_session, "WebSocket protocol error");
                    }
                    session->ws_session->close(1002u, "Protocol error");
                }
                return false;
            }

            if (!session->ws_session) return false;
            if (frame.opcode == WsOpcode::Text || frame.opcode == WsOpcode::Binary) {
                if (session->ws_callbacks.on_message) {
                    try {
                        session->ws_callbacks.on_message(
                            *session->ws_session,
                            string_view(frame.payload),
                            frame.opcode == WsOpcode::Binary
                        );
                    } catch (const std::exception& ex) {
                        if (session->ws_callbacks.on_error) {
                            session->ws_callbacks.on_error(*session->ws_session, ex.what());
                        }
                    } catch (...) {
                    }
                }
            } else if (frame.opcode == WsOpcode::Ping) {
                session->ws_session->send_pong(string_view(frame.payload));
            } else if (frame.opcode == WsOpcode::Close) {
                std::uint16_t code = 1000u;
                string_view reason;
                if (frame.payload.size() >= 2u) {
                    code = static_cast<std::uint16_t>(
                        (static_cast<std::uint16_t>(static_cast<std::uint8_t>(frame.payload[0])) << 8u) |
                        static_cast<std::uint16_t>(static_cast<std::uint8_t>(frame.payload[1]))
                    );
                    if (frame.payload.size() > 2u) {
                        reason = string_view(frame.payload).substr(2u);
                    }
                }
                if (session->ws_callbacks.on_close) {
                    session->ws_callbacks.on_close(*session->ws_session, code, reason);
                }
                session->ws_session->close(code, reason);
                return false;
            }
        }
        return false;
    }

    // Iterative read processor returning true if the session should keep reading.
    // 迭代式讀取處理器；若連線應繼續讀取則回傳 true。
    auto process_read_bytes(const std::shared_ptr<ConnectionSession>& session, const char* data, const std::size_t len) noexcept -> bool {
        if (session->is_websocket) {
            return process_ws_bytes(session, data, len);
        }
        session->touch();
        session->rx_buffer.append(data, len);

        bool should_disconnect = false;
        while (true) {
            const string_view rx_sv(session->rx_buffer);

            if (!session->header_parsed) {
                const std::size_t header_end = rx_sv.find("\r\n\r\n");
                if (header_end != string_view::npos) {
                    session->header_length = header_end + 4;
                    if (session->header_length > m_limits.max_header_size) {
                        send_error_response(session, 413, "Header Size Exceeds Limit", true);
                        should_disconnect = true;
                        break;
                    }
                    const string_view header_sv = rx_sv.substr(0, header_end);
                    const auto inspect = detail::inspect_request_headers(header_sv, m_limits);
                    if (inspect.error_status != 0) {
                        send_error_response(session, inspect.error_status, inspect.error_message, true);
                        should_disconnect = true;
                        break;
                    }
                    session->header_parsed = true;
                    session->content_length = inspect.content_length;
                    session->is_chunked = inspect.is_chunked;
                    session->chunked_decoder.reset();
                    session->keep_alive = inspect.keep_alive;

                    if (inspect.expect_continue) {
                        send_raw_bytes(session, "HTTP/1.1 100 Continue\r\n\r\n", false);
                    }
                } else {
                    if (session->rx_buffer.size() > m_limits.max_header_size) {
                        send_error_response(session, 413, "Header Size Exceeds Limit", true);
                        should_disconnect = true;
                    }
                    break;
                }
            }

            if (session->header_parsed) {
                if (session->is_chunked) {
                    if (session->rx_buffer.size() < session->header_length) break;
                    const string_view chunk_input = string_view(session->rx_buffer).substr(session->header_length);
                    std::size_t consumed = 0;
                    const auto dec_res = session->chunked_decoder.feed(chunk_input, m_limits.max_body_size, consumed);
                    if (dec_res == detail::ChunkedDecoder::Result::Error) {
                        send_error_response(session, 400, "Malformed Chunked Body", true);
                        should_disconnect = true;
                        break;
                    }
                    if (dec_res == detail::ChunkedDecoder::Result::PayloadTooLarge) {
                        send_error_response(session, 413, "Payload Too Large", true);
                        should_disconnect = true;
                        break;
                    }
                    if (dec_res == detail::ChunkedDecoder::Result::NeedMore) {
                        session->rx_buffer.erase(session->header_length, consumed);
                        break;
                    }
                    // Chunked body finished! Assemble header + decoded body.
                    std::string full_request = session->rx_buffer.substr(0, session->header_length);
                    full_request.append(session->chunked_decoder.decoded_body());
                    session->rx_buffer.erase(0, session->header_length + consumed);
                    if (session->rx_buffer.empty() && session->rx_buffer.capacity() > m_limits.rx_buffer_shrink_threshold) {
                        std::string fresh;
                        fresh.reserve(4096);
                        session->rx_buffer.swap(fresh);
                    }
                    const bool keep = session->keep_alive;
                    session->header_parsed = false;
                    session->content_length = 0;
                    session->header_length = 0;
                    session->is_chunked = false;
                    session->chunked_decoder.reset();

                    handle_http_request(session, full_request, keep);
                    if (session->is_websocket) {
                        if (!session->rx_buffer.empty()) {
                            std::string leftover = std::move(session->rx_buffer);
                            session->rx_buffer.clear();
                            return process_ws_bytes(session, leftover.data(), leftover.size());
                        }
                        return true;
                    }
                    if (!keep) {
                        should_disconnect = true;
                        break;
                    }
                    continue;
                }

                const std::size_t total_expected = session->header_length + session->content_length;
                if (session->rx_buffer.size() >= total_expected) {
                    std::string full_request = session->rx_buffer.substr(0, total_expected);
                    session->rx_buffer.erase(0, total_expected);
                    // High-watermark shrink to avoid pinning huge memory after a single large request.
                    // 高水位緩衝區縮容，避免單次大請求導致連線永久佔用大量記憶體。
                    if (session->rx_buffer.empty() && session->rx_buffer.capacity() > m_limits.rx_buffer_shrink_threshold) {
                        std::string fresh;
                        fresh.reserve(4096);
                        session->rx_buffer.swap(fresh);
                    }
                    const bool keep = session->keep_alive;
                    session->header_parsed = false;
                    session->content_length = 0;
                    session->header_length = 0;

                    handle_http_request(session, full_request, keep);
                    if (session->is_websocket) {
                        if (!session->rx_buffer.empty()) {
                            std::string leftover = std::move(session->rx_buffer);
                            session->rx_buffer.clear();
                            return process_ws_bytes(session, leftover.data(), leftover.size());
                        }
                        return true;
                    }
                    if (!keep) {
                        should_disconnect = true;
                        break;
                    }
                } else {
                    break;
                }
            }
        }
        return !should_disconnect;
    }

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    auto load_accept_extensions() noexcept -> bool {
        const socket_t listen_fd = m_listen_socket.load(std::memory_order_acquire);
        if (listen_fd == invalid_socket) return false;
        GUID accept_ex_guid = WSAID_ACCEPTEX;
        DWORD bytes = 0;
        if (::WSAIoctl(listen_fd, SIO_GET_EXTENSION_FUNCTION_POINTER,
                       &accept_ex_guid, sizeof(accept_ex_guid),
                       &m_fn_accept_ex, sizeof(m_fn_accept_ex),
                       &bytes, NULL, NULL) == SOCKET_ERROR || !m_fn_accept_ex) {
            return false;
        }
        GUID addrs_guid = WSAID_GETACCEPTEXSOCKADDRS;
        if (::WSAIoctl(listen_fd, SIO_GET_EXTENSION_FUNCTION_POINTER,
                       &addrs_guid, sizeof(addrs_guid),
                       &m_fn_get_accept_ex_sockaddrs, sizeof(m_fn_get_accept_ex_sockaddrs),
                       &bytes, NULL, NULL) == SOCKET_ERROR || !m_fn_get_accept_ex_sockaddrs) {
            return false;
        }
        GUID tf_guid = WSAID_TRANSMITFILE;
        ::WSAIoctl(listen_fd, SIO_GET_EXTENSION_FUNCTION_POINTER,
                   &tf_guid, sizeof(tf_guid),
                   &m_fn_transmit_file, sizeof(m_fn_transmit_file),
                   &bytes, NULL, NULL);
        return true;
    }

    static auto clear_write_queue_locked(const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        for (auto& ch : session->write_queue) {
            ch.close_file_handle();
        }
        session->write_queue.clear();
        session->write_in_progress = false;
        session->is_writing.store(false, std::memory_order_release);
    }

    auto post_accept(AcceptContext* ctx) noexcept -> void {
        const socket_t listen_fd = m_listen_socket.load(std::memory_order_acquire);
        if (!ctx || !m_accepting.load(std::memory_order_acquire) || listen_fd == invalid_socket) return;

        const socket_t accept_sock = ::WSASocketW(m_listen_family, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
        if (accept_sock == invalid_socket) return;

        ZeroMemory(&ctx->ov.overlapped, sizeof(OVERLAPPED));
        ctx->ov.op_type = IOOperation::ACCEPT;
        ctx->ov.ctx = ctx;
        ctx->accept_socket = accept_sock;
        m_pending_io.fetch_add(1, std::memory_order_acq_rel);

        DWORD bytes_received = 0;
        const DWORD addr_len = static_cast<DWORD>(AcceptContext::ADDR_SLOT_SIZE);
        const BOOL ok = m_fn_accept_ex(
            listen_fd,
            accept_sock,
            ctx->addr_buf,
            0,
            addr_len,
            addr_len,
            &bytes_received,
            &ctx->ov.overlapped
        );

        if (!ok && ::WSAGetLastError() != ERROR_IO_PENDING) {
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
            close_socket(accept_sock);
            ctx->accept_socket = invalid_socket;
        }
    }

    auto handle_accept_completion(AcceptContext* ctx, const BOOL result) noexcept -> void {
        const socket_t client_socket = ctx->accept_socket;
        ctx->accept_socket = invalid_socket;

        std::string remote_ip;
        if (result && m_running.load(std::memory_order_acquire) && client_socket != invalid_socket) {
            sockaddr* local_addr = nullptr;
            sockaddr* remote_addr = nullptr;
            int local_len = 0;
            int remote_len = 0;
            const DWORD slot = static_cast<DWORD>(AcceptContext::ADDR_SLOT_SIZE);
            m_fn_get_accept_ex_sockaddrs(ctx->addr_buf, 0, slot, slot, &local_addr, &local_len, &remote_addr, &remote_len);
            remote_ip = format_sockaddr_ip(remote_addr);
        }

        // Re-post AcceptEx immediately to keep the accept pipeline full.
        // 立即重新投遞 AcceptEx 以維持高併發連線接收管線飽滿。
        if (m_accepting.load(std::memory_order_acquire)) {
            post_accept(ctx);
        }

        const socket_t listen_fd = m_listen_socket.load(std::memory_order_acquire);
        if (!result || !m_accepting.load(std::memory_order_acquire) || client_socket == invalid_socket || listen_fd == invalid_socket) {
            if (client_socket != invalid_socket) {
                close_socket(client_socket);
            }
            return;
        }

        // Update accepted socket context before any send/shutdown (required for AcceptEx sockets).
        // 在任何 send/shutdown 之前先呼叫 SO_UPDATE_ACCEPT_CONTEXT（AcceptEx 必須）。
        ::setsockopt(client_socket, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT,
                     reinterpret_cast<const char*>(&listen_fd), sizeof(listen_fd));

        // Connection limit backpressure: reject excess connections immediately with 503.
        // 連線上限背壓防護：超出 max_connections 時立即回傳 503 並關閉連線。
        if (m_limits.max_connections > 0 &&
            m_active_connections.load(std::memory_order_acquire) >= m_limits.max_connections) {
            static constexpr char RESP_503[] =
                "HTTP/1.1 503 Service Unavailable\r\n"
                "Content-Type: text/plain\r\n"
                "Content-Length: 19\r\n"
                "Connection: close\r\n\r\n"
                "Service Unavailable";
            ::send(client_socket, RESP_503, static_cast<int>(sizeof(RESP_503) - 1), 0);
            ::shutdown(client_socket, SD_SEND);
            close_socket(client_socket);
            return;
        }

        int nodelay = 1;
        ::setsockopt(client_socket, IPPROTO_TCP, TCP_NODELAY,
                     reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));

        if (CreateIoCompletionPort(reinterpret_cast<HANDLE>(client_socket), m_iocp,
                                   static_cast<ULONG_PTR>(client_socket), 0) == NULL) {
            close_socket(client_socket);
            return;
        }

        auto session = m_session_pool->acquire(client_socket);
        session->remote_ip = std::move(remote_ip);
#if defined(HTTPLIB23_ENABLE_TLS)
        if (m_tls_ctx) {
            session->tls = m_tls_ctx->create_session();
            if (!session->tls) {
                close_socket(client_socket);
                return;
            }
        }
#endif

        // Skip IOCP queue wake-up when WSARecv/WSASend completes synchronously.
        // 當 WSARecv/WSASend 同步完成時略過 IOCP 佇列喚醒以降低執行緒切換成本。
        if (::SetFileCompletionNotificationModes(
                reinterpret_cast<HANDLE>(client_socket),
                FILE_SKIP_COMPLETION_PORT_ON_SUCCESS | FILE_SKIP_SET_EVENT_ON_HANDLE) != 0) {
            session->skip_iocp_on_success = true;
        }

        session->read_io.ov.op_type = IOOperation::READ;
        session->read_io.ov.ctx = &session->read_io;
        session->read_io.op_type = IOOperation::READ;
        session->read_io.socket = client_socket;
        session->read_io.wsa_bufs[0].buf = session->read_io.buffer;
        session->read_io.wsa_bufs[0].len = static_cast<ULONG>(sizeof(session->read_io.buffer));

        session->write_io.ov.op_type = IOOperation::WRITE;
        session->write_io.ov.ctx = &session->write_io;
        session->write_io.op_type = IOOperation::WRITE;
        session->write_io.socket = client_socket;

        {
            std::lock_guard<std::mutex> lock(m_session_mutex);
            m_sessions[client_socket] = session;
            m_active_connections.fetch_add(1, std::memory_order_acq_rel);
        }

        post_read_loop(session);
    }

    // Iterative WSARecv loop handling FILE_SKIP_COMPLETION_PORT_ON_SUCCESS without recursion.
    // 迭代式 WSARecv 迴圈，無遞迴處理 FILE_SKIP_COMPLETION_PORT_ON_SUCCESS 同步完成。
    auto post_read_loop(const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        while (session && !session->closed.load(std::memory_order_acquire)) {
            ZeroMemory(&session->read_io.ov.overlapped, sizeof(OVERLAPPED));
            session->read_io.ov.op_type = IOOperation::READ;
            session->read_io.ov.ctx = &session->read_io;
            session->read_io.op_type = IOOperation::READ;
            session->read_io.socket = session->socket;
            session->read_io.wsa_bufs[0].buf = session->read_io.buffer;
            session->read_io.wsa_bufs[0].len = static_cast<ULONG>(sizeof(session->read_io.buffer));
            session->read_io.owner = session;
            m_pending_io.fetch_add(1, std::memory_order_acq_rel);

            DWORD flags = 0;
            DWORD bytes_recv = 0;
            const int rc = WSARecv(session->socket, &session->read_io.wsa_bufs[0], 1, &bytes_recv, &flags, &session->read_io.ov.overlapped, NULL);
            if (rc == SOCKET_ERROR) {
                if (WSAGetLastError() == ERROR_IO_PENDING) {
                    return; // IOCP will deliver completion.
                }
                auto release = std::move(session->read_io.owner);
                (void)release;
                m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                remove_session(session->socket);
                return;
            }

            if (!session->skip_iocp_on_success) {
                return; // IOCP will still deliver completion packet.
            }

            // Completed synchronously and skipped IOCP queue.
            auto release = std::move(session->read_io.owner);
            (void)release;
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
            if (bytes_recv == 0 || session->closed.load(std::memory_order_acquire)) {
                remove_session(session->socket);
                return;
            }
            if (!process_socket_bytes(session, session->read_io.buffer, static_cast<std::size_t>(bytes_recv))) {
                return;
            }
        }
    }

    static auto advance_write_chunk(WriteChunk& front, std::size_t remaining) noexcept -> void {
        if (front.header_offset < front.header.size()) {
            const std::size_t h_rem = front.header.size() - front.header_offset;
            const std::size_t consumed = (remaining < h_rem) ? remaining : h_rem;
            front.header_offset += consumed;
            remaining -= consumed;
        }
        if (remaining > 0 && front.body_offset < front.body.size()) {
            const std::size_t b_rem = front.body.size() - front.body_offset;
            const std::size_t consumed = (remaining < b_rem) ? remaining : b_rem;
            front.body_offset += consumed;
        }
    }

    // Iterative WSASend driver returning (need_close, write_error).
    // 迭代式 WSASend 驅動器，回傳 (need_close, write_error)。
    auto issue_write_loop_locked(const std::shared_ptr<ConnectionSession>& session, bool& out_need_close, bool& out_write_error) noexcept -> void {
        out_need_close = false;
        out_write_error = false;
        static constexpr std::size_t MAX_WSASEND_SLICE = 16u * 1024u * 1024u;

        while (true) {
            if (session->closed.load(std::memory_order_acquire) || session->write_queue.empty()) {
                session->write_in_progress = false;
                session->is_writing.store(false, std::memory_order_release);
                return;
            }

            WriteChunk& front = session->write_queue.front();

            // Zero-copy Windows TransmitFile path for static file & Range responses.
            // 靜態檔案與 Range 回應使用 Windows TransmitFile 零拷貝傳輸路徑。
            if (front.is_file && m_fn_transmit_file) {
                if (front.file_handle == INVALID_HANDLE_VALUE) {
                    front.file_handle = ::CreateFileA(
                        front.file_path.c_str(),
                        GENERIC_READ,
                        FILE_SHARE_READ,
                        NULL,
                        OPEN_EXISTING,
                        FILE_FLAG_OVERLAPPED | FILE_FLAG_SEQUENTIAL_SCAN,
                        NULL
                    );
                    if (front.file_handle == INVALID_HANDLE_VALUE) {
                        clear_write_queue_locked(session);
                        out_write_error = true;
                        return;
                    }
                }

                static constexpr std::uint64_t MAX_TF_SLICE = 16ULL * 1024ULL * 1024ULL;
                const std::uint64_t slice = (front.file_remaining > MAX_TF_SLICE) ? MAX_TF_SLICE : front.file_remaining;
                const bool send_hdr = (front.header_offset < front.header.size());

                TRANSMIT_FILE_BUFFERS* tf_buf_ptr = nullptr;
                if (send_hdr) {
                    front.tf_buffers.Head = const_cast<char*>(front.header.data() + front.header_offset);
                    front.tf_buffers.HeadLength = static_cast<DWORD>(front.header.size() - front.header_offset);
                    front.tf_buffers.Tail = nullptr;
                    front.tf_buffers.TailLength = 0;
                    tf_buf_ptr = &front.tf_buffers;
                }

                ZeroMemory(&session->write_io.ov.overlapped, sizeof(OVERLAPPED));
                session->write_io.ov.op_type = IOOperation::WRITE;
                session->write_io.ov.ctx = &session->write_io;
                session->write_io.op_type = IOOperation::WRITE;
                session->write_io.socket = session->socket;
                session->write_io.owner = session;
                session->write_io.ov.overlapped.Offset = static_cast<DWORD>(front.file_offset & 0xFFFFFFFFULL);
                session->write_io.ov.overlapped.OffsetHigh = static_cast<DWORD>((front.file_offset >> 32) & 0xFFFFFFFFULL);
                front.tf_in_flight = true;
                m_pending_io.fetch_add(1, std::memory_order_acq_rel);

                const BOOL tf_ok = m_fn_transmit_file(
                    session->socket,
                    front.file_handle,
                    static_cast<DWORD>(slice),
                    0,
                    &session->write_io.ov.overlapped,
                    tf_buf_ptr,
                    0
                );
                if (!tf_ok) {
                    if (WSAGetLastError() == ERROR_IO_PENDING) {
                        return;
                    }
                    auto release = std::move(session->write_io.owner);
                    (void)release;
                    m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                    clear_write_queue_locked(session);
                    out_write_error = true;
                    return;
                }
                if (!session->skip_iocp_on_success) {
                    return;
                }
                auto release = std::move(session->write_io.owner);
                (void)release;
                m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                front.tf_in_flight = false;
                if (send_hdr) front.header_offset = front.header.size();
                front.file_offset += slice;
                front.file_remaining -= slice;
                if (front.is_complete()) {
                    front.close_file_handle();
                    const bool close_after = front.close_after;
                    session->write_queue.pop_front();
                    if (close_after) {
                        clear_write_queue_locked(session);
                        out_need_close = true;
                        return;
                    }
                }
                continue;
            }

            DWORD buf_count = 0;

            if (front.header_offset < front.header.size()) {
                const std::size_t rem = front.header.size() - front.header_offset;
                const std::size_t len = (rem > MAX_WSASEND_SLICE) ? MAX_WSASEND_SLICE : rem;
                session->write_io.wsa_bufs[buf_count].buf = const_cast<char*>(front.header.data() + front.header_offset);
                session->write_io.wsa_bufs[buf_count].len = static_cast<ULONG>(len);
                ++buf_count;
            }

            if (front.body_offset < front.body.size() && buf_count < 2) {
                const std::size_t rem = front.body.size() - front.body_offset;
                const std::size_t len = (rem > MAX_WSASEND_SLICE) ? MAX_WSASEND_SLICE : rem;
                session->write_io.wsa_bufs[buf_count].buf = const_cast<char*>(front.body.data() + front.body_offset);
                session->write_io.wsa_bufs[buf_count].len = static_cast<ULONG>(len);
                ++buf_count;
            }

            if (buf_count == 0) {
                const bool close_after = front.close_after;
                session->write_queue.pop_front();
                if (close_after) {
                    session->write_queue.clear();
                    session->write_in_progress = false;
                    session->is_writing.store(false, std::memory_order_release);
                    out_need_close = true;
                    return;
                }
                continue;
            }

            ZeroMemory(&session->write_io.ov.overlapped, sizeof(OVERLAPPED));
            session->write_io.ov.op_type = IOOperation::WRITE;
            session->write_io.ov.ctx = &session->write_io;
            session->write_io.op_type = IOOperation::WRITE;
            session->write_io.socket = session->socket;
            session->write_io.owner = session;
            m_pending_io.fetch_add(1, std::memory_order_acq_rel);

            DWORD bytes_sent = 0;
            const int rc = WSASend(session->socket, session->write_io.wsa_bufs, buf_count, &bytes_sent, 0, &session->write_io.ov.overlapped, NULL);
            if (rc == SOCKET_ERROR) {
                if (WSAGetLastError() == ERROR_IO_PENDING) {
                    return;
                }
                auto release = std::move(session->write_io.owner);
                (void)release;
                m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                session->write_queue.clear();
                session->write_in_progress = false;
                session->is_writing.store(false, std::memory_order_release);
                out_write_error = true;
                return;
            }

            if (!session->skip_iocp_on_success) {
                return;
            }

            // Completed synchronously and skipped IOCP queue.
            auto release = std::move(session->write_io.owner);
            (void)release;
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
            if (bytes_sent == 0) {
                session->write_queue.clear();
                session->write_in_progress = false;
                session->is_writing.store(false, std::memory_order_release);
                out_write_error = true;
                return;
            }

            advance_write_chunk(front, static_cast<std::size_t>(bytes_sent));
            if (front.is_complete()) {
                const bool close_after = front.close_after;
                session->write_queue.pop_front();
                if (close_after) {
                    session->write_queue.clear();
                    session->write_in_progress = false;
                    session->is_writing.store(false, std::memory_order_release);
                    out_need_close = true;
                    return;
                }
            }
        }
    }

    auto enqueue_write(const std::shared_ptr<ConnectionSession>& session, WriteChunk chunk) noexcept -> void {
        if (!session || session->closed.load(std::memory_order_acquire)) return;

        bool need_close = false;
        bool write_error = false;
        {
            std::lock_guard<std::mutex> lock(session->write_mutex);
            if (session->closed.load(std::memory_order_acquire)) return;
            session->write_queue.push_back(std::move(chunk));
            if (!session->write_in_progress) {
                session->write_in_progress = true;
                session->is_writing.store(true, std::memory_order_release);
                issue_write_loop_locked(session, need_close, write_error);
            }
        }

        if (need_close) {
            ::shutdown(session->socket, SD_SEND);
            remove_session(session->socket);
        } else if (write_error) {
            remove_session(session->socket);
        }
    }
#else
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
    /// <summary>
    /// True Linux io_uring Proactor loop: multishot accept, provided buffer ring recv,
    /// async send/writev, sendfile polling, and IORING_ENTER_GETEVENTS kernel wait.
    /// 原生 Linux io_uring Proactor 事件迴圈：支援 multishot accept、Provided Buffer Ring 接收、
    /// 非同步 send/writev、sendfile 續傳與 IORING_ENTER_GETEVENTS 核心阻塞等待。
    /// </summary>
    auto posix_uring_reactor_loop(PosixReactor& reactor) noexcept -> void {
        using Proactor = detail::IoUringProactor;
        using Tag = Proactor::OpTag;

        current_posix_reactor() = &reactor;
        reactor.last_watchdog_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count();

        if (reactor.listen_fd != invalid_socket) {
            (void)reactor.uring->submit_accept(reactor.listen_fd);
        }

        std::vector<Proactor::Completion> cqes;
        cqes.reserve(128);

        while (m_running.load(std::memory_order_acquire)) {
            if (!m_accepting.load(std::memory_order_acquire) && reactor.listen_registered) {
                reactor.uring->cancel_by_user_data(Proactor::pack_user_data(Tag::Accept, 0u));
                reactor.listen_registered = false;
            }

            // Drain accepted sockets dispatched from reactor 0 (round-robin fallback).
            std::vector<typename PosixReactor::PendingAccept> new_accepts;
            {
                std::lock_guard<std::mutex> lock(reactor.inbox_mutex);
                if (!reactor.pending_accepts.empty()) {
                    new_accepts.swap(reactor.pending_accepts);
                }
            }
            for (auto& pa : new_accepts) {
                register_client_on_reactor(reactor, pa.sock, std::move(pa.remote_ip));
            }

            // Drain cross-thread writes (e.g. SSE events from worker ThreadPool).
            std::vector<typename PosixReactor::CrossWrite> xwrites;
            {
                std::lock_guard<std::mutex> lock(reactor.cross_write_mutex);
                if (!reactor.cross_writes.empty()) {
                    xwrites.swap(reactor.cross_writes);
                }
            }
            for (auto& cw : xwrites) {
                reactor.pending_cross_writes.fetch_sub(1, std::memory_order_acq_rel);
                if (auto s = cw.session.lock()) {
                    if (!s->closed.load(std::memory_order_acquire)) {
                        {
                            std::lock_guard<std::mutex> lock(s->write_mutex);
                            if (!s->closed.load(std::memory_order_acquire)) {
                                s->write_queue.push_back(std::move(cw.chunk));
                                s->write_in_progress = true;
                                set_session_writing(reactor, s, true);
                            }
                        }
                        drive_uring_writes(reactor, s);
                    }
                }
            }

            // Per-reactor idle connection watchdog.
            const std::int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count();
            if (now_ms - reactor.last_watchdog_ms >= 2000) {
                reactor.last_watchdog_ms = now_ms;
                const std::int64_t timeout_ms = std::chrono::duration_cast<std::chrono::milliseconds>(CONNECTION_TIMEOUT).count();
                std::vector<socket_t> timed_out;
                for (const auto& pair : reactor.sessions) {
                    if (now_ms - pair.second->get_last_active_ms() > timeout_ms) {
                        timed_out.push_back(pair.first);
                    }
                }
                for (const socket_t sock : timed_out) {
                    close_uring_session(reactor, sock);
                }
            }

            (void)reactor.uring->arm_wake();
            if (reactor.listen_registered && m_accepting.load(std::memory_order_acquire)) {
                (void)reactor.uring->submit_accept(reactor.listen_fd);
            }

            reactor.uring->submit_and_wait(50, cqes);

            for (const auto& cqe : cqes) {
                if (cqe.tag == Tag::Wake) {
                    reactor.uring->mark_wake_disarmed();
                    (void)reactor.uring->arm_wake();
                } else if (cqe.tag == Tag::Timeout) {
                    reactor.uring->mark_timeout_disarmed();
                } else if (cqe.tag == Tag::ProvideBufs) {
                    if (cqe.res < 0) {
                        reactor.uring->disable_provided_buffers();
                    }
                } else if (cqe.tag == Tag::Accept) {
                    const bool has_more = (cqe.flags & IORING_CQE_F_MORE) != 0u;
                    if (!has_more) {
                        reactor.uring->mark_accept_disarmed();
                    }
                    if (cqe.res == -EINVAL) {
                        // Older kernel does not support IORING_ACCEPT_MULTISHOT: fallback to single-shot accept.
                        // 舊核心不支援 multishot accept：自動回退為單次 accept。
                        reactor.uring->disable_multishot_accept();
                    } else if (cqe.res >= 0) {
                        const socket_t client_sock = static_cast<socket_t>(cqe.res);
                        if (!m_accepting.load(std::memory_order_acquire) || !m_running.load(std::memory_order_acquire)) {
                            close_socket(client_sock);
                        } else {
                            set_nonblocking(client_sock);
                            int nodelay = 1;
                            ::setsockopt(client_sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
                            sockaddr_storage peer{};
                            socklen_t peer_len = static_cast<socklen_t>(sizeof(peer));
                            std::string remote_ip;
                            if (::getpeername(client_sock, reinterpret_cast<sockaddr*>(&peer), &peer_len) == 0) {
                                remote_ip = format_sockaddr_ip(reinterpret_cast<const sockaddr*>(&peer));
                            }

                            if (m_using_reuseport || m_reactors.size() <= 1) {
                                register_client_on_reactor(reactor, client_sock, std::move(remote_ip));
                            } else {
                                const std::size_t idx = m_rr_next.fetch_add(1, std::memory_order_relaxed) % m_reactors.size();
                                if (idx == reactor.id) {
                                    register_client_on_reactor(reactor, client_sock, std::move(remote_ip));
                                } else {
                                    PosixReactor& target = *m_reactors[idx];
                                    {
                                        std::lock_guard<std::mutex> lock(target.inbox_mutex);
                                        typename PosixReactor::PendingAccept pa{};
                                        pa.sock = client_sock;
                                        pa.remote_ip = std::move(remote_ip);
                                        target.pending_accepts.push_back(std::move(pa));
                                    }
                                    target.wake();
                                }
                            }
                        }
                    }
                    if (!has_more && reactor.listen_registered && m_accepting.load(std::memory_order_acquire)) {
                        (void)reactor.uring->submit_accept(reactor.listen_fd);
                    }
                } else if (cqe.tag == Tag::Recv) {
                    const auto it = reactor.uring_conns.find(cqe.conn_id);
                    if (it == reactor.uring_conns.end()) {
                        if ((cqe.flags & IORING_CQE_F_BUFFER) != 0u) {
                            reactor.uring->recycle_buffer(static_cast<std::uint16_t>(cqe.flags >> IORING_CQE_BUFFER_SHIFT));
                        }
                        continue;
                    }
                    std::shared_ptr<ConnectionSession> session = it->second;
                    session->uring_recv_in_flight = false;

                    const bool has_pbuf = (cqe.flags & IORING_CQE_F_BUFFER) != 0u;
                    const std::uint16_t bid = has_pbuf
                        ? static_cast<std::uint16_t>(cqe.flags >> IORING_CQE_BUFFER_SHIFT)
                        : 0u;

                    if (session->closed.load(std::memory_order_acquire)) {
                        if (has_pbuf) reactor.uring->recycle_buffer(bid);
                        maybe_reap_uring_conn(reactor, session);
                        continue;
                    }

                    if (cqe.res > 0) {
                        const char* data = has_pbuf
                            ? reactor.uring->buffer_ptr(bid)
                            : session->uring_fallback_rx.data();
                        const bool keep_reading = (data != nullptr) &&
                            process_socket_bytes(session, data, static_cast<std::size_t>(cqe.res));
                        if (has_pbuf) reactor.uring->recycle_buffer(bid);

                        if (session->closed.load(std::memory_order_acquire)) {
                            maybe_reap_uring_conn(reactor, session);
                        } else if (keep_reading && !session->closing_after_write) {
                            submit_uring_recv(reactor, session);
                        } else if (session->is_writing.load(std::memory_order_acquire)) {
                            session->closing_after_write = true;
                        } else {
                            close_uring_session(reactor, session->socket);
                        }
                    } else if (cqe.res == -ENOBUFS && cqe.aux == 1u) {
                        if (session->uring_fallback_rx.size() < Proactor::PBUF_SIZE) {
                            session->uring_fallback_rx.resize(Proactor::PBUF_SIZE);
                        }
                        if (reactor.uring->submit_recv_buf(
                                session->socket, session->uring_conn_id,
                                &session->uring_fallback_rx[0], session->uring_fallback_rx.size())) {
                            session->uring_recv_in_flight = true;
                        } else {
                            close_uring_session(reactor, session->socket);
                        }
                    } else if (cqe.res == -EINTR || cqe.res == -EAGAIN) {
                        if (has_pbuf) reactor.uring->recycle_buffer(bid);
                        if (!session->closing_after_write) {
                            submit_uring_recv(reactor, session);
                        }
                    } else {
                        if (has_pbuf) reactor.uring->recycle_buffer(bid);
                        if (!session->is_writing.load(std::memory_order_acquire)) {
                            close_uring_session(reactor, session->socket);
                        } else {
                            maybe_reap_uring_conn(reactor, session);
                        }
                    }
                } else if (cqe.tag == Tag::Send) {
                    const auto it = reactor.uring_conns.find(cqe.conn_id);
                    if (it == reactor.uring_conns.end()) continue;
                    std::shared_ptr<ConnectionSession> session = it->second;
                    session->uring_send_in_flight = false;

                    if (session->closed.load(std::memory_order_acquire)) {
                        maybe_reap_uring_conn(reactor, session);
                        continue;
                    }

                    bool need_close = false;
                    bool write_error = false;
                    {
                        std::lock_guard<std::mutex> lock(session->write_mutex);
                        if (cqe.res > 0 && !session->write_queue.empty()) {
                            WriteChunk& front = session->write_queue.front();
                            advance_posix_chunk(front, static_cast<std::size_t>(cqe.res));
                            session->touch();
                            if (front.is_complete()) {
                                front.close_file_handle();
                                const bool close_after = front.close_after;
                                session->write_queue.pop_front();
                                if (close_after) {
                                    clear_posix_write_queue(reactor, session);
                                    need_close = true;
                                }
                            }
                        } else if (cqe.res == -EINTR || cqe.res == -EAGAIN) {
                            // Will re-submit immediately below.
                        } else {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                        }
                    }

                    if (need_close) {
                        ::shutdown(session->socket, SHUT_WR);
                        close_uring_session(reactor, session->socket);
                    } else if (write_error) {
                        close_uring_session(reactor, session->socket);
                    } else {
                        drive_uring_writes(reactor, session);
                    }
                } else if (cqe.tag == Tag::PollSendfile) {
                    const auto it = reactor.uring_conns.find(cqe.conn_id);
                    if (it == reactor.uring_conns.end()) continue;
                    std::shared_ptr<ConnectionSession> session = it->second;
                    session->uring_poll_sendfile = false;
                    if (session->closed.load(std::memory_order_acquire)) {
                        maybe_reap_uring_conn(reactor, session);
                    } else if (cqe.res >= 0) {
                        drive_uring_writes(reactor, session);
                    } else {
                        close_uring_session(reactor, session->socket);
                    }
                }
            }
        }

        current_posix_reactor() = nullptr;
    }
#endif

    auto posix_reactor_loop(PosixReactor& reactor) noexcept -> void {
        current_posix_reactor() = &reactor;
        reactor.last_watchdog_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count();

        while (m_running.load(std::memory_order_acquire)) {
            // Stop accepting immediately when graceful shutdown begins.
            if (!m_accepting.load(std::memory_order_acquire) && reactor.listen_registered) {
                reactor.multiplexer->remove_socket(reactor.listen_fd);
                reactor.listen_registered = false;
            }

            // Drain accepted sockets dispatched from reactor 0 (round-robin fallback).
            std::vector<typename PosixReactor::PendingAccept> new_accepts;
            {
                std::lock_guard<std::mutex> lock(reactor.inbox_mutex);
                if (!reactor.pending_accepts.empty()) {
                    new_accepts.swap(reactor.pending_accepts);
                }
            }
            for (auto& pa : new_accepts) {
                register_client_on_reactor(reactor, pa.sock, std::move(pa.remote_ip));
            }

            // Drain cross-thread writes (e.g. SSE events from worker ThreadPool).
            std::vector<typename PosixReactor::CrossWrite> xwrites;
            {
                std::lock_guard<std::mutex> lock(reactor.cross_write_mutex);
                if (!reactor.cross_writes.empty()) {
                    xwrites.swap(reactor.cross_writes);
                }
            }
            for (auto& cw : xwrites) {
                reactor.pending_cross_writes.fetch_sub(1, std::memory_order_acq_rel);
                if (auto s = cw.session.lock()) {
                    if (!s->closed.load(std::memory_order_acquire)) {
                        {
                            std::lock_guard<std::mutex> lock(s->write_mutex);
                            if (!s->closed.load(std::memory_order_acquire)) {
                                s->write_queue.push_back(std::move(cw.chunk));
                                s->write_in_progress = true;
                                set_session_writing(reactor, s, true);
                            }
                        }
                        drive_posix_writes(reactor, s);
                    }
                }
            }

            // Per-reactor idle connection watchdog (lock-free, no global watchdog thread).
            const std::int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count();
            if (now_ms - reactor.last_watchdog_ms >= 2000) {
                reactor.last_watchdog_ms = now_ms;
                const std::int64_t timeout_ms = std::chrono::duration_cast<std::chrono::milliseconds>(CONNECTION_TIMEOUT).count();
                std::vector<socket_t> timed_out;
                for (const auto& pair : reactor.sessions) {
                    if (now_ms - pair.second->get_last_active_ms() > timeout_ms) {
                        timed_out.push_back(pair.first);
                    }
                }
                for (const socket_t sock : timed_out) {
                    remove_session_on_reactor(reactor, sock);
                }
            }

            reactor.multiplexer->poll_events(50, [this, &reactor](socket_t fd, bool is_read, bool is_write, bool is_error) {
                if (!m_running.load(std::memory_order_acquire)) return;

                if (reactor.listen_fd != invalid_socket && fd == reactor.listen_fd) {
                    if (is_read) {
                        while (m_accepting.load(std::memory_order_acquire)) {
                            sockaddr_storage client_addr{};
                            socklen_t addr_len = sizeof(client_addr);
                            const socket_t client_sock = ::accept(reactor.listen_fd, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
                            if (client_sock == invalid_socket) {
                                break;
                            }

                            set_nonblocking(client_sock);
                            int nodelay = 1;
                            ::setsockopt(client_sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
#if defined(HTTPLIB23_PLATFORM_MACOS)
                            int opt = 1;
                            ::setsockopt(client_sock, SOL_SOCKET, SO_NOSIGPIPE, &opt, sizeof(opt));
#endif
                            std::string remote_ip = format_sockaddr_ip(reinterpret_cast<const sockaddr*>(&client_addr));

                            if (m_using_reuseport || m_reactors.size() <= 1) {
                                register_client_on_reactor(reactor, client_sock, std::move(remote_ip));
                            } else {
                                const std::size_t idx = m_rr_next.fetch_add(1, std::memory_order_relaxed) % m_reactors.size();
                                if (idx == reactor.id) {
                                    register_client_on_reactor(reactor, client_sock, std::move(remote_ip));
                                } else {
                                    PosixReactor& target = *m_reactors[idx];
                                    {
                                        std::lock_guard<std::mutex> lock(target.inbox_mutex);
                                        typename PosixReactor::PendingAccept pa{};
                                        pa.sock = client_sock;
                                        pa.remote_ip = std::move(remote_ip);
                                        target.pending_accepts.push_back(std::move(pa));
                                    }
                                    target.multiplexer->wake();
                                }
                            }
                        }
                    }
                    return;
                }

                const auto it = reactor.sessions.find(fd);
                if (it == reactor.sessions.end()) return;
                std::shared_ptr<ConnectionSession> session = it->second;
                if (!session) return;

                if (is_write) {
                    drive_posix_writes(reactor, session);
                    if (session->closed.load(std::memory_order_acquire)) {
                        return;
                    }
                }

                if (is_read && !session->closing_after_write) {
                    char buf[8192];
                    bool peer_closed = false;

                    while (true) {
                        const ssize_t bytes_read = ::recv(fd, buf, sizeof(buf), 0);
                        if (bytes_read > 0) {
                            if (!process_socket_bytes(session, buf, static_cast<std::size_t>(bytes_read))) {
                                if (session->is_writing.load(std::memory_order_acquire)) {
                                    session->closing_after_write = true;
                                } else {
                                    peer_closed = true;
                                }
                                break;
                            }
                        } else if (bytes_read == 0) {
                            peer_closed = true;
                            break;
                        } else {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                break;
                            }
                            peer_closed = true;
                            break;
                        }
                    }

                    if (peer_closed) {
                        remove_session_on_reactor(reactor, fd);
                        return;
                    }
                }

                if (is_error && !session->closed.load(std::memory_order_acquire)) {
                    if (!session->is_writing.load(std::memory_order_acquire)) {
                        remove_session_on_reactor(reactor, fd);
                    }
                }
            });
        }

        current_posix_reactor() = nullptr;
    }
#endif

    void timeout_watchdog_loop() noexcept {
        while (m_running) {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            if (!m_running) break;

            const int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count();
            const int64_t timeout_ms = std::chrono::duration_cast<std::chrono::milliseconds>(CONNECTION_TIMEOUT).count();

            std::vector<socket_t> timed_out_sockets;
            {
                std::lock_guard<std::mutex> lock(m_session_mutex);
                for (const auto& pair : m_sessions) {
                    if (now_ms - pair.second->get_last_active_ms() > timeout_ms) {
                        timed_out_sockets.push_back(pair.first);
                    }
                }
            }

            for (const socket_t sock : timed_out_sockets) {
                remove_session(sock);
            }
        }
    }

    auto remove_session(const socket_t sock) noexcept -> void {
#if !defined(HTTPLIB23_PLATFORM_WINDOWS)
        PosixReactor* cur = current_posix_reactor();
        if (cur != nullptr) {
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            if (cur->uring && cur->uring->is_valid()) {
                close_uring_session(*cur, sock);
                return;
            }
#endif
            remove_session_on_reactor(*cur, sock);
        }
        return;
#else
        std::shared_ptr<ConnectionSession> session;
        {
            std::lock_guard<std::mutex> lock(m_session_mutex);
            const auto it = m_sessions.find(sock);
            if (it == m_sessions.end()) return;
            session = std::move(it->second);
            m_sessions.erase(it);
            if (m_active_connections.load(std::memory_order_acquire) > 0) {
                m_active_connections.fetch_sub(1, std::memory_order_acq_rel);
            }
        }

        if (!session) return;

        if (session->closed.exchange(true, std::memory_order_acq_rel)) return;
        ::CancelIoEx(reinterpret_cast<HANDLE>(sock), NULL);
        close_socket(sock);
        {
            std::lock_guard<std::mutex> wlock(session->write_mutex);
            clear_write_queue_locked(session);
        }
#endif
    }

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    auto iocp_worker_loop() noexcept -> void {
        DWORD bytes_transferred = 0;
        ULONG_PTR completion_key = 0;
        LPOVERLAPPED overlapped = NULL;

        while (true) {
            const BOOL result = GetQueuedCompletionStatus(
                m_iocp,
                &bytes_transferred,
                &completion_key,
                &overlapped,
                INFINITE
            );

            if (overlapped == NULL) {
                if (m_iocp_draining.load(std::memory_order_acquire) || !m_running.load(std::memory_order_acquire)) {
                    break;
                }
                continue;
            }

            OverlappedHeader* hdr = reinterpret_cast<OverlappedHeader*>(overlapped);
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);

            if (hdr->op_type == IOOperation::ACCEPT) {
                handle_accept_completion(static_cast<AcceptContext*>(hdr->ctx), result);
                continue;
            }

            // Reclaim ownership ref via standard-layout OverlappedHeader (UBSan-clean).
            // 透過標準佈局 OverlappedHeader 立即收回擁有權參考（UBSan 零違規）。
            IoContext* io_data = static_cast<IoContext*>(hdr->ctx);
            std::shared_ptr<ConnectionSession> session = std::move(io_data->owner);

            if (!session) continue;
            const socket_t client_socket = io_data->socket;

            if (!result || bytes_transferred == 0 || session->closed.load(std::memory_order_acquire)) {
                if (io_data->op_type == IOOperation::WRITE) {
                    std::lock_guard<std::mutex> wlock(session->write_mutex);
                    clear_write_queue_locked(session);
                }
                remove_session(client_socket);
                continue;
            }

            if (io_data->op_type == IOOperation::READ) {
                if (process_socket_bytes(session, io_data->buffer, static_cast<std::size_t>(bytes_transferred))) {
                    post_read_loop(session);
                }
            } else if (io_data->op_type == IOOperation::WRITE) {
                bool need_close = false;
                bool write_error = false;
                {
                    std::lock_guard<std::mutex> wlock(session->write_mutex);
                    if (session->write_queue.empty()) {
                        session->write_in_progress = false;
                        session->is_writing.store(false, std::memory_order_release);
                    } else {
                        WriteChunk& front = session->write_queue.front();
                        if (front.tf_in_flight) {
                            front.tf_in_flight = false;
                            std::size_t rem = static_cast<std::size_t>(bytes_transferred);
                            if (front.header_offset < front.header.size()) {
                                const std::size_t h_rem = front.header.size() - front.header_offset;
                                const std::size_t used = (rem < h_rem) ? rem : h_rem;
                                front.header_offset += used;
                                rem -= used;
                            }
                            if (rem > 0 && front.file_remaining > 0) {
                                const std::uint64_t f_used = (static_cast<std::uint64_t>(rem) < front.file_remaining)
                                    ? static_cast<std::uint64_t>(rem)
                                    : front.file_remaining;
                                front.file_offset += f_used;
                                front.file_remaining -= f_used;
                            }
                        } else {
                            advance_write_chunk(front, static_cast<std::size_t>(bytes_transferred));
                        }
                        if (front.is_complete()) {
                            front.close_file_handle();
                            const bool close_after = front.close_after;
                            session->write_queue.pop_front();
                            if (close_after) {
                                clear_write_queue_locked(session);
                                need_close = true;
                            } else if (!session->write_queue.empty()) {
                                issue_write_loop_locked(session, need_close, write_error);
                            } else {
                                session->write_in_progress = false;
                                session->is_writing.store(false, std::memory_order_release);
                            }
                        } else {
                            issue_write_loop_locked(session, need_close, write_error);
                        }
                    }
                }

                if (need_close) {
                    ::shutdown(client_socket, SD_SEND);
                    remove_session(client_socket);
                } else if (write_error) {
                    remove_session(client_socket);
                }
            }
        }
    }
#endif

    auto send_error_response(const std::shared_ptr<ConnectionSession>& session, const int32_t status_code, const string_view msg, const bool close_after = false) noexcept -> void {
        if (!session) return;
        Response res;
        res.status = status_code;
        res.set_content(msg, "text/plain");
        send_response_scatter(session, res, !close_after);
    }

    auto send_response_scatter(const std::shared_ptr<ConnectionSession>& session, Response& res, const bool keep_alive_override = true, const bool suppress_body = false) noexcept -> void {
        if (!session) return;
        res.keep_alive = keep_alive_override;
#if defined(HTTPLIB23_ENABLE_TLS)
        if (session->tls) {
            const std::string hdr = res.serialize_headers();
            std::string encrypted;
            if (!session->tls->encrypt(hdr.data(), hdr.size(), encrypted)) {
                remove_session(session->socket);
                return;
            }
            if (!suppress_body) {
                if (res.file.active) {
                    std::ifstream ifs(res.file.path, std::ios::binary);
                    if (ifs) {
                        ifs.seekg(static_cast<std::streamoff>(res.file.offset));
                        std::uint64_t rem = res.file.length;
                        char fbuf[16384]{};
                        while (rem > 0u) {
                            const std::size_t want = static_cast<std::size_t>((rem > sizeof(fbuf)) ? sizeof(fbuf) : rem);
                            ifs.read(fbuf, static_cast<std::streamsize>(want));
                            const std::streamsize got = ifs.gcount();
                            if (got <= 0) break;
                            if (!session->tls->encrypt(fbuf, static_cast<std::size_t>(got), encrypted)) {
                                remove_session(session->socket);
                                return;
                            }
                            rem -= static_cast<std::uint64_t>(got);
                        }
                    }
                } else if (!res.body.empty()) {
                    if (!session->tls->encrypt(res.body.data(), res.body.size(), encrypted)) {
                        remove_session(session->socket);
                        return;
                    }
                }
            }
            (void)send_wire_bytes(session, std::move(encrypted), !keep_alive_override);
            return;
        }
#endif
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        WriteChunk chunk;
        chunk.header = res.serialize_headers();
        chunk.close_after = !keep_alive_override;
        if (!suppress_body) {
            if (res.file.active) {
                chunk.is_file = true;
                chunk.file_path = std::move(res.file.path);
                chunk.file_offset = res.file.offset;
                chunk.file_remaining = res.file.length;
            } else {
                chunk.body = std::move(res.body);
            }
        }
        enqueue_write(session, std::move(chunk));
#else
        WriteChunk chunk;
        chunk.header = res.serialize_headers();
        chunk.close_after = !keep_alive_override;
        if (!suppress_body) {
            if (res.file.active) {
                chunk.is_file = true;
                chunk.file_path = std::move(res.file.path);
                chunk.file_offset = res.file.offset;
                chunk.file_remaining = res.file.length;
            } else {
                chunk.body = std::move(res.body);
            }
        }
        (void)enqueue_write_posix(session, std::move(chunk));
#endif
    }

    auto handle_http_request(const std::shared_ptr<ConnectionSession>& session, const std::string& request_str, const bool keep_alive_req) noexcept -> void {
        if (!session) return;
        struct InFlightGuard {
            std::atomic<std::size_t>& counter;
            explicit InFlightGuard(std::atomic<std::size_t>& c) noexcept : counter(c) {
                counter.fetch_add(1, std::memory_order_acq_rel);
            }
            ~InFlightGuard() noexcept {
                counter.fetch_sub(1, std::memory_order_acq_rel);
            }
        } guard(m_in_flight_requests);

        Request req;
        req.remote_ip = session->remote_ip;
        Response res;

        const string_view req_sv(request_str);
        const size_t req_line_end = req_sv.find("\r\n");
        if (req_line_end != string_view::npos) {
            const string_view req_line = req_sv.substr(0, req_line_end);
            const size_t sp1 = req_line.find(' ');
            if (sp1 != string_view::npos) {
                const size_t sp2 = req_line.find(' ', sp1 + 1);
                if (sp2 != string_view::npos) {
                    const string_view method_str = req_line.substr(0, sp1);
                    const string_view target = req_line.substr(sp1 + 1, sp2 - sp1 - 1);
                    
                    req.method = string_to_method(method_str);
                    req.raw_target = std::string(target);

                    const size_t query_pos = target.find('?');
                    if (query_pos != string_view::npos) {
                        req.path = std::string(target.substr(0, query_pos));
                        req.query_params = detail::parse_query_string(target.substr(query_pos + 1));
                    } else {
                        req.path = std::string(target);
                    }
                }
            }
        }

        size_t header_pos = req_line_end + 2;
        const size_t header_end_all = req_sv.find("\r\n\r\n");
        while (header_pos < header_end_all && header_pos != string_view::npos) {
            size_t line_end = req_sv.find("\r\n", header_pos);
            if (line_end == string_view::npos || line_end > header_end_all) line_end = header_end_all;
            const string_view header_line = req_sv.substr(header_pos, line_end - header_pos);
            const size_t colon = header_line.find(':');
            if (colon != string_view::npos) {
                std::string key(detail::trim(header_line.substr(0, colon)));
                std::string val(detail::trim(header_line.substr(colon + 1)));
                req.headers[std::move(key)] = std::move(val);
            }
            header_pos = line_end + 2;
        }

        if (header_end_all != string_view::npos && header_end_all + 4 <= req_sv.size()) {
            req.body = std::string(req_sv.substr(header_end_all + 4));
        }

        bool proceed = true;
        for (const auto& mw : m_middlewares) {
            if (!mw(req, res)) {
                proceed = false;
                break;
            }
        }

        if (proceed) {
            // Check SSE streaming endpoint.
            // 檢查是否為 SSE 串流端點。
            if (req.method == Method::GET) {
                const auto sse_it = m_sse_handlers.find(req.path);
                if (sse_it != m_sse_handlers.end() && m_pool) {
                    Response sse_hdr;
                    sse_hdr.status = 200;
                    sse_hdr.set_chunked(true);
                    sse_hdr.set_header("Content-Type", "text/event-stream; charset=utf-8");
                    sse_hdr.set_header("Cache-Control", "no-cache");
                    sse_hdr.set_header("X-Accel-Buffering", "no");
                    send_raw_bytes(session, sse_hdr.serialize_headers(), false);

                    SseHandler fn = sse_it->second;
                    std::weak_ptr<ConnectionSession> weak_sess(session);
                    const socket_t sock_id = session->socket;
                    const bool queued = m_pool->enqueue([this, weak_sess, sock_id, req, fn]() {
                        SseWriter writer(
                            [this, weak_sess](std::string frame) -> bool {
                                auto s = weak_sess.lock();
                                if (!s) return false;
                                return send_raw_bytes(s, std::move(frame), false);
                            },
                            [weak_sess]() -> bool {
                                auto s = weak_sess.lock();
                                return s && !s->closed.load(std::memory_order_acquire);
                            },
                            [this, sock_id]() {
                                (void)sock_id;
                            }
                        );
                        try {
                            fn(req, writer);
                        } catch (...) {
                        }
                        writer.close();
                    });
                    if (!queued) {
                        send_error_response(session, 503, "Service Unavailable", true);
                    }
                    return;
                }

                // Check RFC 6455 WebSocket upgrade endpoint.
                // 檢查是否為 RFC 6455 WebSocket 升級端點。
                const auto ws_it = m_ws_handlers.find(req.path);
                if (ws_it != m_ws_handlers.end()) {
                    const auto upgrade_opt = req.get_header_view("Upgrade");
                    const auto key_opt = req.get_header_view("Sec-WebSocket-Key");
                    if (!upgrade_opt.has_value() || !CaseInsensitiveCompare{}(*upgrade_opt, "websocket") || !key_opt.has_value()) {
                        send_error_response(session, 400, "Invalid WebSocket Upgrade Request", true);
                        return;
                    }

                    const std::string accept_val = detail::compute_websocket_accept(*key_opt);
                    std::string upgrade_resp =
                        "HTTP/1.1 101 Switching Protocols\r\n"
                        "Upgrade: websocket\r\n"
                        "Connection: Upgrade\r\n"
                        "Sec-WebSocket-Accept: " + accept_val + "\r\n\r\n";

                    session->is_websocket = true;
                    session->ws_decoder.reset();
                    session->ws_callbacks = ws_it->second;
                    std::weak_ptr<ConnectionSession> weak_sess(session);
                    const socket_t sock_id = session->socket;
                    session->ws_session = std::make_shared<WebSocketSession>(
                        [this, weak_sess](std::string frame) -> bool {
                            auto s = weak_sess.lock();
                            if (!s) return false;
                            return send_raw_bytes(s, std::move(frame), false);
                        },
                        [weak_sess]() -> bool {
                            auto s = weak_sess.lock();
                            return s && !s->closed.load(std::memory_order_acquire);
                        },
                        [this, weak_sess, sock_id]() {
                            if (auto s = weak_sess.lock()) {
                                send_raw_bytes(s, "", true);
                            } else {
                                remove_session(sock_id);
                            }
                        },
                        session->remote_ip
                    );

                    send_raw_bytes(session, std::move(upgrade_resp), false);
                    if (session->ws_callbacks.on_open) {
                        session->ws_callbacks.on_open(*session->ws_session);
                    }
                    return;
                }
            }

            HandlerFunc handler;
            std::unordered_map<std::string, std::string> path_params;
            // Allow HEAD requests to transparently reuse GET handlers (body suppressed on wire).
            // 允許 HEAD 請求自動共用 GET 路由處理器（並於傳輸層自動略過 Body）。
            if (m_router.match(req.method, req.path, handler, path_params, /*allow_get_fallback=*/true)) {
                req.path_params = std::move(path_params);
                try {
                    handler(req, res);
                } catch (const std::exception& ex) {
                    res.status = 500;
                    res.set_content("500 Internal Server Error: " + std::string(ex.what()), "text/plain; charset=utf-8");
                } catch (...) {
                    res.status = 500;
                    res.set_content("500 Internal Server Error: Unknown Exception", "text/plain; charset=utf-8");
                }
            } else {
                res.status = 404;
                res.set_content("404 Not Found", "text/plain");
            }
        }

        for (const auto& mw : m_after_middlewares) {
            try {
                mw(req, res);
            } catch (...) {
            }
        }

        send_response_scatter(session, res, keep_alive_req, /*suppress_body=*/(req.method == Method::HEAD));
    }
};

} // namespace httplib23
