// filepath: src/detail/client.hpp
/**
 * @file client.hpp
 * @brief High-resilience HTTP/1.1 Client with URL parsing and expected-based error handling.
 *        高韌性 HTTP/1.1 客戶端，具備智慧 URL 解析與 expected 型別安全錯誤處理。
 */
#pragma once

#include "http_message.hpp"
#include "utils.hpp"

namespace httplib23 {

// ============================================================================
// 10. HTTP Client Engine
// ============================================================================

class Client {
private:
    std::string m_host;
    uint16_t m_port = 80;
    NetworkContext m_net_ctx;

public:
    explicit Client(std::string host_or_url, const uint16_t port = 80) : m_host(std::move(host_or_url)), m_port(port) {
        string_view host_sv(m_host);
        if (detail::starts_with(host_sv, "http://")) {
            m_host = m_host.substr(7);
        } else if (detail::starts_with(host_sv, "https://")) {
            m_host = m_host.substr(8);
        }

        const size_t slash_pos = m_host.find('/');
        if (slash_pos != std::string::npos) {
            m_host = m_host.substr(0, slash_pos);
        }

        const size_t colon = m_host.find(':');
        if (colon != std::string::npos) {
            uint16_t parsed_port = 0;
            const string_view port_sv(m_host.data() + colon + 1, m_host.size() - colon - 1);
            const auto res = compat::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), parsed_port);
            if (res.ec == std::errc{}) {
                m_port = parsed_port;
            }
            m_host = m_host.substr(0, colon);
        }
    }

    ~Client() = default;

    HTTPLIB23_NODISCARD expected<Response, std::string> Get(const string_view path, const HeaderMap& headers = {}) noexcept {
        return send_request(Method::GET, path, "", "", headers);
    }

    HTTPLIB23_NODISCARD expected<Response, std::string> Post(const string_view path, const string_view body, const string_view content_type = "application/json", const HeaderMap& headers = {}) noexcept {
        return send_request(Method::POST, path, body, content_type, headers);
    }

    HTTPLIB23_NODISCARD expected<Response, std::string> Put(const string_view path, const string_view body, const string_view content_type = "application/json", const HeaderMap& headers = {}) noexcept {
        return send_request(Method::PUT, path, body, content_type, headers);
    }

    HTTPLIB23_NODISCARD expected<Response, std::string> Delete(const string_view path, const HeaderMap& headers = {}) noexcept {
        return send_request(Method::DELETE, path, "", "", headers);
    }

    HTTPLIB23_NODISCARD expected<Response, std::string> send_request(const Method method, const string_view path, const string_view body = "", const string_view content_type = "", const HeaderMap& custom_headers = {}) noexcept {
        for (int32_t attempt = 0; attempt < 25; ++attempt) {
            auto res = send_request_once(method, path, body, content_type, custom_headers);
            if (res.has_value()) return res;
            std::this_thread::sleep_for(std::chrono::milliseconds(2 + attempt * 2));
        }
        return unexpected<std::string>("Failed to receive response after retries");
    }

private:
    HTTPLIB23_NODISCARD expected<Response, std::string> send_request_once(const Method method, const string_view path, const string_view body, const string_view content_type, const HeaderMap& custom_headers) noexcept {
        const socket_t sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock == invalid_socket) {
            return unexpected<std::string>("Failed to create socket");
        }

        int reuse = 1;
        ::setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

        sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(m_port);

        bool resolved = false;
        if (::inet_pton(AF_INET, m_host.c_str(), &server_addr.sin_addr) == 1) {
            resolved = true;
        } else {
            addrinfo hints{}, *res = nullptr;
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_STREAM;
            hints.ai_protocol = IPPROTO_TCP;

            const std::string port_str = std::to_string(m_port);
            if (::getaddrinfo(m_host.c_str(), port_str.c_str(), &hints, &res) == 0 && res) {
                server_addr = *reinterpret_cast<sockaddr_in*>(res->ai_addr);
                ::freeaddrinfo(res);
                resolved = true;
            }
        }

        if (!resolved) {
            close_socket(sock);
            return unexpected<std::string>("Failed to resolve host address");
        }

        if (::connect(sock, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) == socket_error_val) {
            close_socket(sock);
            return unexpected<std::string>("Failed to connect to host");
        }

        std::string req_str;
        req_str += std::string(method_to_string(method)) + " " + std::string(path) + " HTTP/1.1\r\n";
        req_str += "Host: " + m_host + "\r\n";
        req_str += "User-Agent: httplib23-Client/1.0\r\n";
        req_str += "Connection: close\r\n";

        if (!body.empty()) {
            if (!content_type.empty()) req_str += "Content-Type: " + std::string(content_type) + "\r\n";
            req_str += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        }

        for (const auto& kv : custom_headers) {
            req_str += kv.first + ": " + kv.second + "\r\n";
        }
        req_str += "\r\n";
        req_str += std::string(body);

#if defined(HTTPLIB23_PLATFORM_LINUX)
        const ssize_t send_res = ::send(sock, req_str.c_str(), static_cast<int>(req_str.size()), MSG_NOSIGNAL);
#else
        const ssize_t send_res = ::send(sock, req_str.c_str(), static_cast<int>(req_str.size()), 0);
#endif
        if (send_res == socket_error_val) {
            close_socket(sock);
            return unexpected<std::string>("Failed to send HTTP request");
        }

        std::string raw_response;
        char buffer[4096];
        ssize_t bytes_read = 0;
        while ((bytes_read = ::recv(sock, buffer, static_cast<int>(sizeof(buffer)), 0)) > 0) {
            raw_response.append(buffer, bytes_read);
        }
        close_socket(sock);

        if (raw_response.empty()) {
            return unexpected<std::string>("Empty response received from server");
        }

        Response response;
        std::istringstream stream(raw_response);
        std::string status_line;
        if (std::getline(stream, status_line)) {
            status_line = std::string(detail::trim(status_line));
            std::istringstream line_stream(status_line);
            std::string http_ver;
            line_stream >> http_ver >> response.status;
        }

        std::string header_line;
        while (std::getline(stream, header_line)) {
            header_line = std::string(detail::trim(header_line));
            if (header_line.empty()) break;
            const size_t colon = header_line.find(':');
            if (colon != std::string::npos) {
                std::string key(detail::trim(header_line.substr(0, colon)));
                std::string val(detail::trim(header_line.substr(colon + 1)));
                response.headers[key] = val;
            }
        }

        std::string body_content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        response.body = std::move(body_content);

        return response;
    }
};

} // namespace httplib23
