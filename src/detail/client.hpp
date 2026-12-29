// filepath: src/detail/client.hpp
/**
 * @file client.hpp
 * @brief High-resilience HTTP/1.1 Client featuring Keep-Alive connection pooling,
 *        configurable timeouts, IPv6/Dual-Stack resolution, chunked decoding,
 *        and smart idempotent exponential backoff retries.
 *        高韌性 HTTP/1.1 客戶端，支援 Keep-Alive 連線池、可配置逾時、IPv6 雙棧解析、
 *        Chunked 解碼與智慧冪等指數退避重試。
 */
#pragma once

#include "http_message.hpp"
#include "utils.hpp"
#include "tls.hpp"

namespace httplib23 {

// ============================================================================
// 10. HTTP Client Engine (Keep-Alive Pool, Timeouts, IPv6, Chunked Decode)
// ============================================================================

/// <summary>
/// Configurable timeout, pooling, and retry options for httplib23::Client.
/// httplib23::Client 之可配置逾時、連線池與重試策略參數。
/// </summary>
struct ClientOptions {
    std::chrono::milliseconds connect_timeout{5000};
    std::chrono::milliseconds read_timeout{5000};
    std::chrono::milliseconds write_timeout{5000};
    bool keep_alive{true};
    std::int32_t max_retries{3};
    bool retry_non_idempotent{false};
    std::size_t max_idle_connections{16};
    std::chrono::seconds idle_timeout{30};
};

class Client {
private:
    struct PooledSocket {
        socket_t sock{invalid_socket};
        std::chrono::steady_clock::time_point last_used{};
#if defined(HTTPLIB23_ENABLE_TLS)
        std::shared_ptr<detail::TlsClientSession> tls{};
#endif
    };

    std::string m_host{};
    std::uint16_t m_port{80};
    bool m_is_ipv6_literal{false};
    ClientOptions m_options{};
    TlsClientOptions m_tls_options{};
    NetworkContext m_net_ctx{};

    std::mutex m_pool_mutex{};
    std::vector<PooledSocket> m_idle_pool{};
    std::atomic<std::size_t> m_reused_count{0};

    COMPAT_NODISCARD static auto is_idempotent(const Method method) noexcept -> bool {
        return method == Method::GET ||
               method == Method::HEAD ||
               method == Method::PUT ||
               method == Method::DELETE ||
               method == Method::OPTIONS;
    }

    auto set_socket_io_timeouts(const socket_t sock) const noexcept -> void {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        const DWORD rcv_ms = static_cast<DWORD>(m_options.read_timeout.count() > 0 ? m_options.read_timeout.count() : 0);
        const DWORD snd_ms = static_cast<DWORD>(m_options.write_timeout.count() > 0 ? m_options.write_timeout.count() : 0);
        ::setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&rcv_ms), sizeof(rcv_ms));
        ::setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&snd_ms), sizeof(snd_ms));
#else
        struct timeval rcv_tv{};
        rcv_tv.tv_sec = static_cast<time_t>(m_options.read_timeout.count() / 1000);
        rcv_tv.tv_usec = static_cast<suseconds_t>((m_options.read_timeout.count() % 1000) * 1000);
        struct timeval snd_tv{};
        snd_tv.tv_sec = static_cast<time_t>(m_options.write_timeout.count() / 1000);
        snd_tv.tv_usec = static_cast<suseconds_t>((m_options.write_timeout.count() % 1000) * 1000);
        ::setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &rcv_tv, sizeof(rcv_tv));
        ::setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &snd_tv, sizeof(snd_tv));
#endif
    }

    static auto set_blocking_mode(const socket_t sock, const bool blocking) noexcept -> void {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        u_long mode = blocking ? 0UL : 1UL;
        ::ioctlsocket(sock, FIONBIO, &mode);
#else
        const int flags = ::fcntl(sock, F_GETFL, 0);
        if (flags != -1) {
            ::fcntl(sock, F_SETFL, blocking ? (flags & ~O_NONBLOCK) : (flags | O_NONBLOCK));
        }
#endif
    }

    auto acquire_pooled_socket() noexcept -> PooledSocket {
        PooledSocket empty{};
        if (!m_options.keep_alive) return empty;
        const auto now = std::chrono::steady_clock::now();
        std::lock_guard<std::mutex> lock(m_pool_mutex);
        while (!m_idle_pool.empty()) {
            PooledSocket ps = std::move(m_idle_pool.back());
            m_idle_pool.pop_back();
            if (now - ps.last_used <= m_options.idle_timeout) {
                return ps;
            }
            close_socket(ps.sock);
        }
        return empty;
    }

#if defined(HTTPLIB23_ENABLE_TLS)
    auto return_pooled_socket(const socket_t sock, std::shared_ptr<detail::TlsClientSession> tls_sess) noexcept -> void {
#else
    auto return_pooled_socket(const socket_t sock) noexcept -> void {
#endif
        if (sock == invalid_socket) return;
        if (!m_options.keep_alive || m_options.max_idle_connections == 0) {
            close_socket(sock);
            return;
        }
        std::lock_guard<std::mutex> lock(m_pool_mutex);
        if (m_idle_pool.size() >= m_options.max_idle_connections) {
            close_socket(sock);
            return;
        }
        PooledSocket ps{};
        ps.sock = sock;
        ps.last_used = std::chrono::steady_clock::now();
#if defined(HTTPLIB23_ENABLE_TLS)
        ps.tls = std::move(tls_sess);
#endif
        m_idle_pool.push_back(std::move(ps));
    }

    auto connect_with_timeout() const noexcept -> socket_t {
        addrinfo hints{}, *res = nullptr;
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        const std::string port_str = std::to_string(m_port);
        if (::getaddrinfo(m_host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
            return invalid_socket;
        }

        socket_t connected_sock = invalid_socket;
        for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
            const socket_t sock = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (sock == invalid_socket) continue;

            int nodelay = 1;
            ::setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));

            if (m_options.connect_timeout.count() > 0) {
                set_blocking_mode(sock, false);
                const int rc = ::connect(sock, p->ai_addr, static_cast<int>(p->ai_addrlen));
                if (rc == 0) {
                    set_blocking_mode(sock, true);
                    connected_sock = sock;
                    break;
                }
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
                const int err = ::WSAGetLastError();
                const bool in_progress = (err == WSAEWOULDBLOCK || err == WSAEINPROGRESS);
#else
                const int err = errno;
                const bool in_progress = (err == EINPROGRESS || err == EWOULDBLOCK);
#endif
                if (in_progress) {
                    fd_set wfds;
                    FD_ZERO(&wfds);
                    FD_SET(sock, &wfds);
                    struct timeval tv{};
                    tv.tv_sec = static_cast<decltype(tv.tv_sec)>(m_options.connect_timeout.count() / 1000);
                    tv.tv_usec = static_cast<decltype(tv.tv_usec)>((m_options.connect_timeout.count() % 1000) * 1000);
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
                    const int sel = ::select(0, nullptr, &wfds, nullptr, &tv);
#else
                    const int sel = ::select(sock + 1, nullptr, &wfds, nullptr, &tv);
#endif
                    if (sel > 0) {
                        int so_err = 0;
                        socklen_t so_len = static_cast<socklen_t>(sizeof(so_err));
                        if (::getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_err), &so_len) == 0 && so_err == 0) {
                            set_blocking_mode(sock, true);
                            connected_sock = sock;
                            break;
                        }
                    }
                }
            } else {
                if (::connect(sock, p->ai_addr, static_cast<int>(p->ai_addrlen)) == 0) {
                    connected_sock = sock;
                    break;
                }
            }
            close_socket(sock);
        }

        ::freeaddrinfo(res);
        if (connected_sock != invalid_socket) {
            set_socket_io_timeouts(connected_sock);
        }
        return connected_sock;
    }

    static auto send_all(const socket_t sock, const string_view data) noexcept -> bool {
        std::size_t total = 0;
        while (total < data.size()) {
#if defined(HTTPLIB23_PLATFORM_LINUX)
            const ssize_t n = ::send(sock, data.data() + total, static_cast<int>(data.size() - total), MSG_NOSIGNAL);
#else
            const ssize_t n = ::send(sock, data.data() + total, static_cast<int>(data.size() - total), 0);
#endif
            if (n <= 0) return false;
            total += static_cast<std::size_t>(n);
        }
        return true;
    }

    struct SingleAttemptResult {
        bool ok{false};
        bool pre_send_failure{false};
        bool stale_pool_socket{false};
        bool keep_socket_open{false};
        Response response{};
        std::string error{};
    };

    auto perform_attempt(
        const Method method,
        const string_view path,
        const string_view body,
        const string_view content_type,
        const HeaderMap& custom_headers
    ) noexcept -> SingleAttemptResult {
        SingleAttemptResult attempt{};

        PooledSocket pooled = acquire_pooled_socket();
        socket_t sock = pooled.sock;
        const bool from_pool = (sock != invalid_socket);
#if defined(HTTPLIB23_ENABLE_TLS)
        std::shared_ptr<detail::TlsClientSession> tls_sess = std::move(pooled.tls);
#endif
        if (!from_pool) {
            sock = connect_with_timeout();
            if (sock == invalid_socket) {
                attempt.pre_send_failure = true;
                attempt.error = "Failed to connect to host";
                return attempt;
            }
            if (m_tls_options.enabled) {
#if defined(HTTPLIB23_ENABLE_TLS)
                tls_sess = std::make_shared<detail::TlsClientSession>();
                if (!tls_sess->handshake(sock, m_host, m_tls_options)) {
                    close_socket(sock);
                    attempt.pre_send_failure = true;
                    attempt.error = "TLS handshake failed";
                    return attempt;
                }
#else
                close_socket(sock);
                attempt.pre_send_failure = true;
                attempt.error = "TLS not enabled at compile time (-DHTTPLIB23_ENABLE_TLS)";
                return attempt;
#endif
            }
        } else {
            set_socket_io_timeouts(sock);
        }

        auto transport_send = [&](const string_view d) noexcept -> bool {
#if defined(HTTPLIB23_ENABLE_TLS)
            if (tls_sess) return tls_sess->send_all(sock, d);
#endif
            return send_all(sock, d);
        };
        auto transport_recv = [&](char* b, const std::size_t cap) noexcept -> ssize_t {
#if defined(HTTPLIB23_ENABLE_TLS)
            if (tls_sess) return tls_sess->recv_some(sock, b, cap);
#endif
            return ::recv(sock, b, static_cast<int>(cap), 0);
        };

        std::string req_str;
        req_str.reserve(256 + body.size());
        req_str += std::string(method_to_string(method)) + " " + std::string(path) + " HTTP/1.1\r\n";
        req_str += "Host: ";
        if (m_is_ipv6_literal) {
            req_str += "[" + m_host + "]";
        } else {
            req_str += m_host;
        }
        req_str += "\r\n";
        req_str += "User-Agent: httplib23-Client/2.0\r\n";
        req_str += m_options.keep_alive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";

        if (!body.empty()) {
            if (!content_type.empty()) {
                req_str += "Content-Type: " + std::string(content_type) + "\r\n";
            }
            req_str += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        }

        for (const auto& kv : custom_headers) {
            req_str += kv.first + ": " + kv.second + "\r\n";
        }
        req_str += "\r\n";
        if (!body.empty()) {
            req_str.append(body.data(), body.size());
        }

        if (!transport_send(req_str)) {
            close_socket(sock);
            attempt.stale_pool_socket = from_pool;
            attempt.error = "Failed to send HTTP request";
            return attempt;
        }

        // Read response headers incrementally.
        std::string raw;
        raw.reserve(4096);
        char buf[4096];
        std::size_t header_end = std::string::npos;

        while (header_end == std::string::npos) {
            if (raw.size() > MAX_HEADER_SIZE) {
                close_socket(sock);
                attempt.error = "Response headers exceed maximum allowed size";
                return attempt;
            }
            const ssize_t n = transport_recv(buf, sizeof(buf));
            if (n <= 0) {
                close_socket(sock);
                attempt.stale_pool_socket = (from_pool && raw.empty());
                attempt.error = (n == 0) ? "Connection closed before response headers" : "Receive timeout or socket error";
                return attempt;
            }
            raw.append(buf, static_cast<std::size_t>(n));
            header_end = raw.find("\r\n\r\n");
        }

        Response response;
        const string_view header_block(raw.data(), header_end);
        std::size_t line_start = 0;
        std::size_t first_end = header_block.find("\r\n");
        const string_view status_line = (first_end == string_view::npos) ? header_block : header_block.substr(0, first_end);
        {
            const std::size_t sp1 = status_line.find(' ');
            if (sp1 != string_view::npos) {
                const string_view rest = detail::trim(status_line.substr(sp1 + 1));
                std::int32_t code = 0;
                const auto parsed = compat::from_chars(rest.data(), rest.data() + rest.size(), code);
                if (parsed.ec == std::errc{}) {
                    response.status = code;
                }
            }
        }

        bool has_content_length = false;
        std::size_t content_length = 0;
        bool is_chunked = false;
        bool server_keep_alive = true;

        if (first_end != string_view::npos) {
            line_start = first_end + 2;
            while (line_start < header_block.size()) {
                std::size_t line_end = header_block.find("\r\n", line_start);
                if (line_end == string_view::npos) line_end = header_block.size();
                const string_view line = header_block.substr(line_start, line_end - line_start);
                line_start = (line_end == header_block.size()) ? header_block.size() : (line_end + 2);
                const std::size_t colon = line.find(':');
                if (colon == string_view::npos) continue;
                const string_view key = detail::trim(line.substr(0, colon));
                const string_view val = detail::trim(line.substr(colon + 1));
                response.headers[std::string(key)] = std::string(val);

                if (CaseInsensitiveCompare{}(key, "Content-Length")) {
                    std::size_t len = 0;
                    const auto res = compat::from_chars(val.data(), val.data() + val.size(), len);
                    if (res.ec == std::errc{}) {
                        has_content_length = true;
                        content_length = len;
                    }
                } else if (CaseInsensitiveCompare{}(key, "Transfer-Encoding")) {
                    if (val.find("chunked") != string_view::npos || val.find("CHUNKED") != string_view::npos) {
                        is_chunked = true;
                    }
                } else if (CaseInsensitiveCompare{}(key, "Connection")) {
                    if (CaseInsensitiveCompare{}(val, "close")) server_keep_alive = false;
                    else if (CaseInsensitiveCompare{}(val, "keep-alive")) server_keep_alive = true;
                }
            }
        }

        const bool no_body_response =
            (method == Method::HEAD) ||
            (response.status >= 100 && response.status < 200) ||
            response.status == 204 ||
            response.status == 304;

        std::string body_bytes = raw.substr(header_end + 4);
        bool framed_ok = true;

        if (no_body_response) {
            response.body.clear();
        } else if (is_chunked) {
            detail::ChunkedDecoder decoder;
            std::size_t consumed = 0;
            auto dec_res = decoder.feed(body_bytes, MAX_BODY_SIZE, consumed);
            while (dec_res == detail::ChunkedDecoder::Result::NeedMore) {
                const ssize_t n = transport_recv(buf, sizeof(buf));
                if (n <= 0) {
                    close_socket(sock);
                    attempt.error = "Incomplete chunked response";
                    return attempt;
                }
                dec_res = decoder.feed(string_view(buf, static_cast<std::size_t>(n)), MAX_BODY_SIZE, consumed);
            }
            if (dec_res != detail::ChunkedDecoder::Result::Done) {
                close_socket(sock);
                attempt.error = "Malformed chunked response";
                return attempt;
            }
            response.body = std::move(decoder.decoded_body());
        } else if (has_content_length) {
            while (body_bytes.size() < content_length) {
                const ssize_t n = transport_recv(buf, sizeof(buf));
                if (n <= 0) {
                    close_socket(sock);
                    attempt.error = "Incomplete response body";
                    return attempt;
                }
                body_bytes.append(buf, static_cast<std::size_t>(n));
            }
            if (body_bytes.size() > content_length) {
                body_bytes.resize(content_length);
            }
            response.body = std::move(body_bytes);
        } else {
            // Read until EOF (cannot reuse socket afterwards).
            server_keep_alive = false;
            framed_ok = false;
            while (true) {
                const ssize_t n = transport_recv(buf, sizeof(buf));
                if (n <= 0) break;
                body_bytes.append(buf, static_cast<std::size_t>(n));
            }
            response.body = std::move(body_bytes);
        }

        if (from_pool) {
            m_reused_count.fetch_add(1, std::memory_order_relaxed);
        }

        if (m_options.keep_alive && server_keep_alive && framed_ok) {
#if defined(HTTPLIB23_ENABLE_TLS)
            return_pooled_socket(sock, std::move(tls_sess));
#else
            return_pooled_socket(sock);
#endif
            attempt.keep_socket_open = true;
        } else {
            close_socket(sock);
        }

        attempt.ok = true;
        attempt.response = std::move(response);
        return attempt;
    }

public:
    explicit Client(std::string host_or_url, const std::uint16_t port = 0)
        : m_host(std::move(host_or_url)), m_port(port == 0u ? static_cast<std::uint16_t>(80u) : port) {
        string_view host_sv(m_host);
        if (detail::starts_with(host_sv, "http://")) {
            m_host = m_host.substr(7);
        } else if (detail::starts_with(host_sv, "https://")) {
            m_host = m_host.substr(8);
            m_tls_options.enabled = true;
            if (port == 0u) m_port = 443u;
        } else if (detail::starts_with(host_sv, "wss://")) {
            m_host = m_host.substr(6);
            m_tls_options.enabled = true;
            if (port == 0u) m_port = 443u;
        } else if (detail::starts_with(host_sv, "ws://")) {
            m_host = m_host.substr(5);
        }

        const std::size_t slash_pos = m_host.find('/');
        if (slash_pos != std::string::npos) {
            m_host = m_host.substr(0, slash_pos);
        }

        // Handle bracketed IPv6 literals such as [::1]:8080 or [::1].
        // 處理方括號包覆之 IPv6 位址（例如 [::1]:8080 或 [::1]）。
        if (!m_host.empty() && m_host.front() == '[') {
            const std::size_t close_br = m_host.find(']');
            if (close_br != std::string::npos) {
                m_is_ipv6_literal = true;
                if (close_br + 1 < m_host.size() && m_host[close_br + 1] == ':') {
                    std::uint16_t parsed_port = 0;
                    const string_view port_sv(m_host.data() + close_br + 2, m_host.size() - close_br - 2);
                    const auto res = compat::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), parsed_port);
                    if (res.ec == std::errc{}) {
                        m_port = parsed_port;
                    }
                }
                m_host = m_host.substr(1, close_br - 1);
                return;
            }
        }

        const std::size_t colon = m_host.find(':');
        if (colon != std::string::npos && m_host.find(':', colon + 1) == std::string::npos) {
            std::uint16_t parsed_port = 0;
            const string_view port_sv(m_host.data() + colon + 1, m_host.size() - colon - 1);
            const auto res = compat::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), parsed_port);
            if (res.ec == std::errc{}) {
                m_port = parsed_port;
            }
            m_host = m_host.substr(0, colon);
        } else if (m_host.find(':') != std::string::npos) {
            m_is_ipv6_literal = true;
        }
    }

    ~Client() {
        std::lock_guard<std::mutex> lock(m_pool_mutex);
        for (const auto& ps : m_idle_pool) {
            close_socket(ps.sock);
        }
        m_idle_pool.clear();
    }

    auto set_options(const ClientOptions& opts) noexcept -> Client& { m_options = opts; return *this; }
    auto set_tls_options(TlsClientOptions opts) noexcept -> Client& { m_tls_options = std::move(opts); return *this; }
    COMPAT_NODISCARD auto get_tls_options() const noexcept -> const TlsClientOptions& { return m_tls_options; }
    auto set_connect_timeout(const std::chrono::milliseconds t) noexcept -> Client& { m_options.connect_timeout = t; return *this; }
    auto set_read_timeout(const std::chrono::milliseconds t) noexcept -> Client& { m_options.read_timeout = t; return *this; }
    auto set_write_timeout(const std::chrono::milliseconds t) noexcept -> Client& { m_options.write_timeout = t; return *this; }
    auto set_keep_alive(const bool enable) noexcept -> Client& { m_options.keep_alive = enable; return *this; }
    auto set_max_retries(const std::int32_t retries) noexcept -> Client& { m_options.max_retries = retries; return *this; }
    auto set_retry_non_idempotent(const bool enable) noexcept -> Client& { m_options.retry_non_idempotent = enable; return *this; }
    auto set_max_idle_connections(const std::size_t max_idle) noexcept -> Client& { m_options.max_idle_connections = max_idle; return *this; }

    COMPAT_NODISCARD auto reused_connection_count() const noexcept -> std::size_t {
        return m_reused_count.load(std::memory_order_relaxed);
    }

    COMPAT_NODISCARD auto Get(const string_view path, const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::GET, path, "", "", headers);
    }

    COMPAT_NODISCARD auto Head(const string_view path, const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::HEAD, path, "", "", headers);
    }

    COMPAT_NODISCARD auto Post(const string_view path, const string_view body, const string_view content_type = "application/json", const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::POST, path, body, content_type, headers);
    }

    COMPAT_NODISCARD auto Put(const string_view path, const string_view body, const string_view content_type = "application/json", const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::PUT, path, body, content_type, headers);
    }

    COMPAT_NODISCARD auto Patch(const string_view path, const string_view body, const string_view content_type = "application/json", const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::PATCH, path, body, content_type, headers);
    }

    COMPAT_NODISCARD auto Delete(const string_view path, const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::DELETE, path, "", "", headers);
    }

    COMPAT_NODISCARD auto Options(const string_view path, const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::OPTIONS, path, "", "", headers);
    }

    COMPAT_NODISCARD auto send_request(
        const Method method,
        const string_view path,
        const string_view body = "",
        const string_view content_type = "",
        const HeaderMap& custom_headers = {}
    ) noexcept -> expected<Response, std::string> {
        const std::int32_t max_attempts = (m_options.max_retries > 0) ? (m_options.max_retries + 1) : 1;
        bool stale_retried = false;
        std::string last_error = "Failed to receive response after retries";

        for (std::int32_t attempt = 0; attempt < max_attempts; ) {
            auto r = perform_attempt(method, path, body, content_type, custom_headers);
            if (r.ok) {
                return std::move(r.response);
            }
            last_error = std::move(r.error);

            // Transparently retry once when an idle keep-alive socket was closed by the peer.
            if (r.stale_pool_socket && !stale_retried) {
                stale_retried = true;
                continue;
            }

            const bool may_retry = r.pre_send_failure || is_idempotent(method) || m_options.retry_non_idempotent;
            if (!may_retry || attempt + 1 >= max_attempts) {
                break;
            }

            // Exponential backoff: 10ms, 20ms, 40ms, ... capped at 500ms.
            const std::int64_t delay_ms = (static_cast<std::int64_t>(10) << (attempt < 6 ? attempt : 6));
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms > 500 ? 500 : delay_ms));
            ++attempt;
        }
        return unexpected<std::string>(std::move(last_error));
    }
};

} // namespace httplib23
