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
#include "thread_pool.hpp"
#include "middleware.hpp"
#include "websocket.hpp"
#include "logger.hpp"

namespace httplib23 {

// ============================================================================
// 9. Server Implementation (IOCP / epoll / kqueue)
// ============================================================================

class Server {
public:
    using MiddlewareFunc = std::function<bool(Request&, Response&)>;

private:
    NetworkContext m_net_ctx;
    socket_t m_listen_socket = invalid_socket;
    std::atomic<bool> m_running{false};
    Router m_router;
    std::vector<MiddlewareFunc> m_middlewares;
    std::unique_ptr<ThreadPool> m_pool;
    std::thread m_accept_thread;
    std::thread m_watchdog_thread;
    DocOptions m_doc_options;

    std::mutex m_session_mutex;
    std::unordered_map<socket_t, std::shared_ptr<ConnectionSession>> m_sessions;

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    HANDLE m_iocp{INVALID_HANDLE_VALUE};
    std::vector<std::thread> m_iocp_threads{};
    std::atomic<std::size_t> m_pending_io{0};
    std::atomic<bool> m_iocp_draining{false};
#else
    std::unique_ptr<detail::IOMultiplexer> m_multiplexer;
    std::thread m_poll_thread;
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

    [[nodiscard]] const DocOptions& get_doc_options() const noexcept {
        return m_doc_options;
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

    bool listen(const std::string& host, const uint16_t port) {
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

        m_listen_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
        if (m_listen_socket == invalid_socket) return false;

        BOOL reuse = TRUE;
        setsockopt(m_listen_socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        inet_pton(AF_INET, host.c_str(), &server_addr.sin_addr);

        if (bind(m_listen_socket, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) == socket_error_val) {
            close_socket(m_listen_socket);
            m_listen_socket = invalid_socket;
            return false;
        }

        if (::listen(m_listen_socket, SOMAXCONN) == socket_error_val) {
            close_socket(m_listen_socket);
            m_listen_socket = invalid_socket;
            return false;
        }

        m_running = true;
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        m_iocp_draining.store(false, std::memory_order_release);
        m_pending_io.store(0, std::memory_order_release);
#endif
        m_pool = std::make_unique<ThreadPool>();

        const size_t thread_count = std::max<size_t>(2, std::thread::hardware_concurrency());
        for (size_t i = 0; i < thread_count; ++i) {
            m_iocp_threads.emplace_back([this]() { iocp_worker_loop(); });
        }

        m_accept_thread = std::thread([this]() { accept_loop(); });
        m_watchdog_thread = std::thread([this]() { timeout_watchdog_loop(); });
        return true;
#else
        m_listen_socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (m_listen_socket == invalid_socket) return false;

        int reuse = 1;
        ::setsockopt(m_listen_socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
        set_nonblocking(m_listen_socket);

        sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        inet_pton(AF_INET, host.c_str(), &server_addr.sin_addr);

        if (::bind(m_listen_socket, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) == socket_error_val) {
            close_socket(m_listen_socket);
            m_listen_socket = invalid_socket;
            return false;
        }

        if (::listen(m_listen_socket, SOMAXCONN) == socket_error_val) {
            close_socket(m_listen_socket);
            m_listen_socket = invalid_socket;
            return false;
        }

#if defined(HTTPLIB23_PLATFORM_LINUX)
#if HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
        m_multiplexer = std::make_unique<detail::IoUringMultiplexer>();
#else
        m_multiplexer = std::make_unique<detail::EpollMultiplexer>();
#endif
#elif defined(HTTPLIB23_PLATFORM_MACOS)
        m_multiplexer = std::make_unique<detail::KqueueMultiplexer>();
#endif
        if (!m_multiplexer || !m_multiplexer->add_socket(m_listen_socket)) {
            close_socket(m_listen_socket);
            m_listen_socket = invalid_socket;
            return false;
        }

        m_running = true;
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        m_iocp_draining.store(false, std::memory_order_release);
        m_pending_io.store(0, std::memory_order_release);
#endif
        m_pool = std::make_unique<ThreadPool>();
        m_poll_thread = std::thread([this]() { posix_poll_loop(); });
        m_watchdog_thread = std::thread([this]() { timeout_watchdog_loop(); });
        return true;
#endif
    }

    auto stop() noexcept -> void {
        if (!m_running.exchange(false, std::memory_order_acq_rel)) return;

        if (m_listen_socket != invalid_socket) {
            close_socket(m_listen_socket);
            m_listen_socket = invalid_socket;
        }

        if (m_accept_thread.joinable()) m_accept_thread.join();
        if (m_watchdog_thread.joinable()) m_watchdog_thread.join();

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

        if (m_iocp != INVALID_HANDLE_VALUE) {
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
        }
#else
        if (m_poll_thread.joinable()) m_poll_thread.join();
        m_multiplexer.reset();
#endif

        m_pool.reset();
    }

private:
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    void accept_loop() noexcept {
        while (m_running) {
            sockaddr_in client_addr{};
            int32_t addr_len = sizeof(client_addr);
            const socket_t client_socket = accept(m_listen_socket, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
            if (client_socket == invalid_socket) {
                if (!m_running) break;
                continue;
            }

            int nodelay = 1;
            ::setsockopt(client_socket, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));

            auto session = std::make_shared<ConnectionSession>();
            session->socket = client_socket;
            session->keep_alive = true;
            session->rx_buffer.reserve(4096);

            ZeroMemory(&session->read_io.ov.overlapped, sizeof(OVERLAPPED));
            session->read_io.ov.ctx = &session->read_io;
            session->read_io.op_type = IOOperation::READ;
            session->read_io.socket = client_socket;
            session->read_io.wsa_bufs[0].buf = session->read_io.buffer;
            session->read_io.wsa_bufs[0].len = sizeof(session->read_io.buffer);

            ZeroMemory(&session->write_io.ov.overlapped, sizeof(OVERLAPPED));
            session->write_io.ov.ctx = &session->write_io;
            session->write_io.op_type = IOOperation::WRITE;
            session->write_io.socket = client_socket;

            if (CreateIoCompletionPort(reinterpret_cast<HANDLE>(client_socket), m_iocp, static_cast<ULONG_PTR>(client_socket), 0) == NULL) {
                close_socket(client_socket);
                continue;
            }

            {
                std::lock_guard<std::mutex> lock(m_session_mutex);
                m_sessions[client_socket] = session;
            }

            post_read(session);
        }
    }

    auto post_read(const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!session || session->closed.load(std::memory_order_acquire)) return;

        ZeroMemory(&session->read_io.ov.overlapped, sizeof(OVERLAPPED));
        session->read_io.ov.ctx = &session->read_io;
        session->read_io.op_type = IOOperation::READ;
        session->read_io.socket = session->socket;
        session->read_io.wsa_bufs[0].buf = session->read_io.buffer;
        session->read_io.wsa_bufs[0].len = static_cast<ULONG>(sizeof(session->read_io.buffer));
        session->read_io.owner = session;
        m_pending_io.fetch_add(1, std::memory_order_acq_rel);

        DWORD flags = 0;
        DWORD bytes_recv = 0;
        if (WSARecv(session->socket, &session->read_io.wsa_bufs[0], 1, &bytes_recv, &flags, &session->read_io.ov.overlapped, NULL) == SOCKET_ERROR) {
            if (WSAGetLastError() != ERROR_IO_PENDING) {
                auto release = std::move(session->read_io.owner);
                (void)release;
                m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                remove_session(session->socket);
            }
        }
    }

    auto issue_front_write_locked(const std::shared_ptr<ConnectionSession>& session) noexcept -> bool {
        if (session->closed.load(std::memory_order_acquire) || session->write_queue.empty()) {
            session->write_in_progress = false;
            session->is_writing.store(false, std::memory_order_release);
            return false;
        }

        WriteChunk& front = session->write_queue.front();
        // Cap each WSASend buffer slice to 16 MB to fit ULONG safely.
        // 單次 WSASend 切片上限 16 MB，確保不超過 ULONG 範圍。
        static constexpr std::size_t MAX_WSASEND_SLICE = 16u * 1024u * 1024u;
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
            session->write_queue.pop_front();
            if (session->write_queue.empty()) {
                session->write_in_progress = false;
                session->is_writing.store(false, std::memory_order_release);
                return false;
            }
            return issue_front_write_locked(session);
        }

        ZeroMemory(&session->write_io.ov.overlapped, sizeof(OVERLAPPED));
        session->write_io.ov.ctx = &session->write_io;
        session->write_io.op_type = IOOperation::WRITE;
        session->write_io.socket = session->socket;
        session->write_io.owner = session;
        m_pending_io.fetch_add(1, std::memory_order_acq_rel);

        DWORD bytes_sent = 0;
        if (WSASend(session->socket, session->write_io.wsa_bufs, buf_count, &bytes_sent, 0, &session->write_io.ov.overlapped, NULL) == SOCKET_ERROR) {
            if (WSAGetLastError() != ERROR_IO_PENDING) {
                auto release = std::move(session->write_io.owner);
                (void)release;
                m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                session->write_queue.clear();
                session->write_in_progress = false;
                session->is_writing.store(false, std::memory_order_release);
                return false;
            }
        }
        return true;
    }

    auto enqueue_write(const std::shared_ptr<ConnectionSession>& session, WriteChunk chunk) noexcept -> void {
        if (!session || session->closed.load(std::memory_order_acquire)) return;

        bool failed = false;
        {
            std::lock_guard<std::mutex> lock(session->write_mutex);
            if (session->closed.load(std::memory_order_acquire)) return;
            session->write_queue.push_back(std::move(chunk));
            if (!session->write_in_progress) {
                session->write_in_progress = true;
                session->is_writing.store(true, std::memory_order_release);
                if (!issue_front_write_locked(session)) {
                    failed = true;
                }
            }
        }

        if (failed) {
            remove_session(session->socket);
        }
    }
#else
    void posix_poll_loop() noexcept {
        while (m_running) {
            m_multiplexer->poll_events(50, [this](socket_t fd, bool is_read, bool /*is_write*/) {
                if (!m_running) return;

                if (fd == m_listen_socket) {
                    if (is_read) {
                        while (true) {
                            sockaddr_in client_addr{};
                            socklen_t addr_len = sizeof(client_addr);
                            const socket_t client_sock = ::accept(m_listen_socket, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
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

                            auto session = std::make_shared<ConnectionSession>();
                            session->socket = client_sock;
                            session->keep_alive = true;
                            session->rx_buffer.reserve(4096);
                            {
                                std::lock_guard<std::mutex> lock(m_session_mutex);
                                m_sessions[client_sock] = session;
                            }

                            m_multiplexer->add_socket(client_sock);
                        }
                    }
                } else {
                    if (is_read) {
                        std::shared_ptr<ConnectionSession> session;
                        {
                            std::lock_guard<std::mutex> lock(m_session_mutex);
                            const auto it = m_sessions.find(fd);
                            if (it != m_sessions.end()) {
                                session = it->second;
                            }
                        }

                        if (!session) return;

                        session->touch();
                        char buf[8192];
                        bool client_closed = false;

                        while (true) {
                            const ssize_t bytes_read = ::recv(fd, buf, sizeof(buf), 0);
                            if (bytes_read > 0) {
                                session->rx_buffer.append(buf, bytes_read);
                            } else if (bytes_read == 0) {
                                client_closed = true;
                                break;
                            } else {
                                const int err = get_last_socket_error();
                                if (err == EAGAIN || err == EWOULDBLOCK) {
                                    break;
                                } else {
                                    client_closed = true;
                                    break;
                                }
                            }
                        }

                        if (client_closed) {
                            remove_session(fd);
                            return;
                        }

                        bool should_disconnect = false;
                        while (true) {
                            const std::string_view rx_sv(session->rx_buffer);
                            
                            if (!session->header_parsed) {
                                const size_t header_end = rx_sv.find("\r\n\r\n");
                                if (header_end != std::string_view::npos) {
                                    session->header_length = header_end + 4;
                                    session->header_parsed = true;
                                    const std::string_view header_sv = rx_sv.substr(0, header_end);
                                    session->content_length = parse_content_length(header_sv);
                                    session->keep_alive = parse_keep_alive(header_sv);

                                    if (session->content_length > MAX_BODY_SIZE || session->header_length > MAX_HEADER_SIZE) {
                                        send_error_response(session, 413, "Payload Too Large", true);
                                        should_disconnect = true;
                                        break;
                                    }
                                } else {
                                    if (session->rx_buffer.size() > MAX_HEADER_SIZE) {
                                        send_error_response(session, 413, "Header Size Exceeds Limit", true);
                                        should_disconnect = true;
                                    }
                                    break;
                                }
                            }

                            if (session->header_parsed) {
                                const size_t total_expected = session->header_length + session->content_length;
                                if (session->rx_buffer.size() >= total_expected) {
                                    std::string full_request = session->rx_buffer.substr(0, total_expected);
                                    session->rx_buffer.erase(0, total_expected);
                                    const bool keep = session->keep_alive;
                                    session->header_parsed = false;
                                    session->content_length = 0;
                                    session->header_length = 0;

                                    handle_http_request(session, full_request, keep);
                                    if (!keep) {
                                        should_disconnect = true;
                                        break;
                                    }
                                } else {
                                    break;
                                }
                            }
                        }

                        if (should_disconnect) {
                            remove_session(fd);
                        }
                    }
                }
            });
        }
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
        std::shared_ptr<ConnectionSession> session;
        {
            std::lock_guard<std::mutex> lock(m_session_mutex);
            const auto it = m_sessions.find(sock);
            if (it == m_sessions.end()) return;
            session = std::move(it->second);
            m_sessions.erase(it);
        }

        if (!session) return;
        if (session->closed.exchange(true, std::memory_order_acq_rel)) return;

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        ::CancelIoEx(reinterpret_cast<HANDLE>(sock), NULL);
        close_socket(sock);
        {
            std::lock_guard<std::mutex> wlock(session->write_mutex);
            session->write_queue.clear();
            session->write_in_progress = false;
            session->is_writing.store(false, std::memory_order_release);
        }
#else
        if (m_multiplexer) {
            m_multiplexer->remove_socket(sock);
        }
        close_socket(sock);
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

            // Reclaim ownership ref via standard-layout OverlappedHeader (UBSan-clean, zero CONTAINING_RECORD UB).
            // 透過標準佈局 OverlappedHeader 立即收回擁有權參考（UBSan 零違規）。
            IoContext* io_data = reinterpret_cast<OverlappedHeader*>(overlapped)->ctx;
            std::shared_ptr<ConnectionSession> session = std::move(io_data->owner);
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);

            if (!session) continue;
            const socket_t client_socket = io_data->socket;

            if (!result || bytes_transferred == 0 || session->closed.load(std::memory_order_acquire)) {
                if (io_data->op_type == IOOperation::WRITE) {
                    std::lock_guard<std::mutex> wlock(session->write_mutex);
                    session->write_queue.clear();
                    session->write_in_progress = false;
                    session->is_writing.store(false, std::memory_order_release);
                }
                remove_session(client_socket);
                continue;
            }

            if (io_data->op_type == IOOperation::READ) {
                session->touch();
                session->rx_buffer.append(io_data->buffer, bytes_transferred);

                bool should_disconnect = false;
                while (true) {
                    const string_view rx_sv(session->rx_buffer);

                    if (!session->header_parsed) {
                        const size_t header_end = rx_sv.find("\r\n\r\n");
                        if (header_end != string_view::npos) {
                            session->header_length = header_end + 4;
                            session->header_parsed = true;
                            const string_view header_sv = rx_sv.substr(0, header_end);
                            session->content_length = parse_content_length(header_sv);
                            session->keep_alive = parse_keep_alive(header_sv);

                            if (session->content_length > MAX_BODY_SIZE || session->header_length > MAX_HEADER_SIZE) {
                                send_error_response(session, 413, "Payload Too Large", true);
                                should_disconnect = true;
                                break;
                            }
                        } else {
                            if (session->rx_buffer.size() > MAX_HEADER_SIZE) {
                                send_error_response(session, 413, "Header Size Exceeds Limit", true);
                                should_disconnect = true;
                            }
                            break;
                        }
                    }

                    if (session->header_parsed) {
                        const size_t total_expected = session->header_length + session->content_length;
                        if (session->rx_buffer.size() >= total_expected) {
                            std::string full_request = session->rx_buffer.substr(0, total_expected);
                            session->rx_buffer.erase(0, total_expected);
                            const bool keep = session->keep_alive;
                            session->header_parsed = false;
                            session->content_length = 0;
                            session->header_length = 0;

                            handle_http_request(session, full_request, keep);
                            if (!keep) {
                                should_disconnect = true;
                                break;
                            }
                        } else {
                            break;
                        }
                    }
                }

                // Do NOT force-close here when close_after is queued; write completion will close after sending.
                // 若回應已排入 close_after，不在此強制關閉；待寫入完成後再關閉連線。
                if (!should_disconnect) {
                    post_read(session);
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
                        std::size_t remaining = static_cast<std::size_t>(bytes_transferred);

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

                        if (!front.is_complete()) {
                            // Partial write: immediately continue sending remaining bytes.
                            // 部分寫入：立即接續傳送剩餘位元組。
                            if (!issue_front_write_locked(session)) {
                                write_error = true;
                            }
                        } else {
                            const bool close_after = front.close_after;
                            session->write_queue.pop_front();
                            if (close_after) {
                                session->write_queue.clear();
                                session->write_in_progress = false;
                                session->is_writing.store(false, std::memory_order_release);
                                need_close = true;
                            } else if (!session->write_queue.empty()) {
                                if (!issue_front_write_locked(session)) {
                                    write_error = true;
                                }
                            } else {
                                session->write_in_progress = false;
                                session->is_writing.store(false, std::memory_order_release);
                            }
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

    HTTPLIB23_NODISCARD static size_t parse_content_length(const string_view header_sv) noexcept {
        size_t pos = 0;
        while (pos < header_sv.size()) {
            size_t line_end = header_sv.find("\r\n", pos);
            if (line_end == string_view::npos) line_end = header_sv.size();
            const string_view line = header_sv.substr(pos, line_end - pos);
            const size_t colon = line.find(':');
            if (colon != string_view::npos) {
                const string_view key = detail::trim(line.substr(0, colon));
                if (CaseInsensitiveCompare{}(key, "Content-Length")) {
                    const string_view val = detail::trim(line.substr(colon + 1));
                    size_t len = 0;
                    const auto res = compat::from_chars(val.data(), val.data() + val.size(), len);
                    if (res.ec == std::errc{}) return len;
                }
            }
            pos = line_end + 2;
        }
        return 0;
    }

    HTTPLIB23_NODISCARD static bool parse_keep_alive(const string_view header_sv) noexcept {
        size_t pos = 0;
        while (pos < header_sv.size()) {
            size_t line_end = header_sv.find("\r\n", pos);
            if (line_end == string_view::npos) line_end = header_sv.size();
            const string_view line = header_sv.substr(pos, line_end - pos);
            const size_t colon = line.find(':');
            if (colon != string_view::npos) {
                const string_view key = detail::trim(line.substr(0, colon));
                if (CaseInsensitiveCompare{}(key, "Connection")) {
                    const string_view val = detail::trim(line.substr(colon + 1));
                    if (CaseInsensitiveCompare{}(val, "close")) {
                        return false;
                    }
                    if (CaseInsensitiveCompare{}(val, "keep-alive")) {
                        return true;
                    }
                }
            }
            pos = line_end + 2;
        }
        return true;
    }

    auto send_error_response(const std::shared_ptr<ConnectionSession>& session, const int32_t status_code, const string_view msg, const bool close_after = false) noexcept -> void {
        if (!session) return;
        Response res;
        res.status = status_code;
        res.set_content(msg, "text/plain");
        send_response_scatter(session, res, !close_after);
    }

    auto send_response_scatter(const std::shared_ptr<ConnectionSession>& session, Response& res, const bool keep_alive_override = true) noexcept -> void {
        if (!session) return;
        res.keep_alive = keep_alive_override;
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        WriteChunk chunk;
        chunk.header = res.serialize_headers();
        chunk.body = std::move(res.body);
        chunk.close_after = !keep_alive_override;
        enqueue_write(session, std::move(chunk));
#else
        std::string header_buf = res.serialize_headers();
        struct iovec iov[2];
        iov[0].iov_base = const_cast<char*>(header_buf.data());
        iov[0].iov_len = header_buf.size();
        iov[1].iov_base = const_cast<char*>(res.body.data());
        iov[1].iov_len = res.body.size();

        const ssize_t bytes_written = ::writev(session->socket, iov, 2);
        (void)bytes_written;
        if (!keep_alive_override) {
            ::shutdown(session->socket, SHUT_WR);
            remove_session(session->socket);
        }
#endif
    }

    auto handle_http_request(const std::shared_ptr<ConnectionSession>& session, const std::string& request_str, const bool keep_alive_req) noexcept -> void {
        if (!session) return;
        Request req;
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
            HandlerFunc handler;
            std::unordered_map<std::string, std::string> path_params;
            if (m_router.match(req.method, req.path, handler, path_params)) {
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

        send_response_scatter(session, res, keep_alive_req);
    }
};

} // namespace httplib23
