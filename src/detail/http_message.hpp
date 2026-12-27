// filepath: src/detail/http_message.hpp
/**
 * @file http_message.hpp
 * @brief HTTP Request, Response, and HandlerFunc data structures.
 *        HTTP Request、Response 與 HandlerFunc 核心資料結構。
 */
#pragma once

#include "types.hpp"
#include "utils.hpp"

namespace httplib23 {

// ============================================================================
// 3. Request & Response Objects
// ============================================================================

struct Request {
    Method method = Method::GET;
    std::string path;
    std::string raw_target;
    HeaderMap headers;
    std::string body;
    std::map<std::string, std::string> query_params;
    std::unordered_map<std::string, std::string> path_params;
    std::string remote_ip{};

    /// <summary>
    /// Finds a header value by key using transparent zero-allocation lookup on C++20+.
    /// 依據鍵值查詢標頭值（C++20+ 採用透明零配置查詢）。
    /// </summary>
    COMPAT_NODISCARD auto get_header_view(const string_view key) const noexcept -> optional<string_view> {
#if defined(HTTPLIB23_CPP20)
        const auto it = headers.find(key);
#else
        const auto it = headers.find(std::string(key));
#endif
        if (it != headers.end()) return string_view(it->second);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_header(const string_view key) const noexcept -> optional<std::string> {
        const auto view = get_header_view(key);
        if (view.has_value()) return std::string(*view);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_param_view(const string_view key) const noexcept -> optional<string_view> {
        const auto it = query_params.find(std::string(key));
        if (it != query_params.end()) return string_view(it->second);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_param(const string_view key) const noexcept -> optional<std::string> {
        const auto it = query_params.find(std::string(key));
        if (it != query_params.end()) return it->second;
        return nullopt;
    }

    COMPAT_NODISCARD auto get_path_param_view(const string_view key) const noexcept -> optional<string_view> {
        const auto it = path_params.find(std::string(key));
        if (it != path_params.end()) return string_view(it->second);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_path_param(const string_view key) const noexcept -> optional<std::string> {
        const auto it = path_params.find(std::string(key));
        if (it != path_params.end()) return it->second;
        return nullopt;
    }
};

struct Response {
    int32_t status = 200;
    HeaderMap headers;
    std::string body;

    void set_content(const string_view content, const string_view content_type = "text/plain") {
        if (detail::contains_crlf(content_type)) {
            throw std::invalid_argument("CRLF injection detected in Content-Type");
        }
        body = std::string(content);
        headers["Content-Type"] = std::string(content_type);
    }

    void set_json(std::string json_content) {
        set_content(std::move(json_content), "application/json; charset=utf-8");
    }

    void set_header(std::string key, std::string value) {
        if (detail::contains_crlf(key) || detail::contains_crlf(value)) {
            throw std::invalid_argument("CRLF injection detected in Header key or value");
        }
        headers[std::move(key)] = std::move(value);
    }

    void set_redirect(const string_view location, const int32_t redirect_status = 302) {
        if (detail::contains_crlf(location)) {
            throw std::invalid_argument("CRLF injection detected in Redirect Location");
        }
        status = redirect_status;
        headers["Location"] = std::string(location);
    }

    bool keep_alive = true;

    HTTPLIB23_NODISCARD std::string serialize_headers() const {
        std::string res;
        res.reserve(256 + headers.size() * 64);
        res += "HTTP/1.1 " + std::to_string(status) + " " + std::string(get_status_message(status)) + "\r\n";

        bool has_content_length = false;
        bool has_server = false;
        bool has_connection = false;

        for (const auto& kv : headers) {
            const auto& k = kv.first;
            const auto& v = kv.second;
            if (CaseInsensitiveCompare{}(k, "Content-Length")) has_content_length = true;
            if (CaseInsensitiveCompare{}(k, "Server")) has_server = true;
            if (CaseInsensitiveCompare{}(k, "Connection")) has_connection = true;
            res += k + ": " + v + "\r\n";
        }

        if (!has_content_length) {
            res += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        }
        if (!has_server) {
            res += "Server: httplib23/1.0 (High Performance Engine)\r\n";
        }
        if (!has_connection) {
            if (keep_alive) {
                res += "Connection: keep-alive\r\n";
            } else {
                res += "Connection: close\r\n";
            }
        }
        res += "\r\n";
        return res;
    }
};

using HandlerFunc = std::function<void(const Request&, Response&)>;

} // namespace httplib23
