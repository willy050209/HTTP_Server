// filepath: src/detail/types.hpp
/**
 * @file types.hpp
 * @brief Core HTTP enums, status code messages, methods, and case-insensitive header maps.
 *        核心 HTTP 列舉型別、狀態碼文字對照、請求動詞與不分大小寫 Header Map。
 */
#pragma once

#include "compat.hpp"

namespace httplib23 {

// ============================================================================
// 1. Core HTTP Enums & Types
// ============================================================================

/// <summary>
/// 定義 HTTP 協定狀態碼。
/// </summary>
enum class StatusCode : std::int32_t {
    Continue = 100,
    SwitchingProtocols = 101,
    OK = 200,
    Created = 201,
    Accepted = 202,
    NoContent = 204,
    PartialContent = 206,
    MovedPermanently = 301,
    Found = 302,
    SeeOther = 303,
    NotModified = 304,
    BadRequest = 400,
    Unauthorized = 401,
    Forbidden = 403,
    NotFound = 404,
    MethodNotAllowed = 405,
    Conflict = 409,
    PayloadTooLarge = 413,
    URITooLong = 414,
    RangeNotSatisfiable = 416,
    TooManyRequests = 429,
    RequestHeaderFieldsTooLarge = 431,
    InternalServerError = 500,
    NotImplemented = 501,
    BadGateway = 502,
    ServiceUnavailable = 503
};

/// <summary>
/// 根據 HTTP 狀態碼獲得標準文字描述。
/// </summary>
COMPAT_NODISCARD COMPAT_CONSTEXPR_14 auto get_status_message(const std::int32_t code) noexcept -> string_view {
    switch (code) {
        case 100: return "Continue";
        case 101: return "Switching Protocols";
        case 200: return "OK";
        case 201: return "Created";
        case 202: return "Accepted";
        case 204: return "No Content";
        case 206: return "Partial Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 303: return "See Other";
        case 304: return "Not Modified";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 414: return "URI Too Long";
        case 416: return "Range Not Satisfiable";
        case 429: return "Too Many Requests";
        case 431: return "Request Header Fields Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        default:  return "Unknown Status";
    }
}

HTTPLIB23_NODISCARD inline constexpr string_view get_status_message(const StatusCode status) noexcept {
    return get_status_message(static_cast<int32_t>(status));
}

/// <summary>
/// 定義 HTTP 請求動詞。
/// </summary>
enum class Method : uint8_t {
    GET,
    POST,
    PUT,
    DELETE,
    PATCH,
    OPTIONS,
    HEAD,
    UNKNOWN
};

HTTPLIB23_NODISCARD inline constexpr string_view method_to_string(const Method method) noexcept {
    switch (method) {
        case Method::GET:     return "GET";
        case Method::POST:    return "POST";
        case Method::PUT:     return "PUT";
        case Method::DELETE:  return "DELETE";
        case Method::PATCH:   return "PATCH";
        case Method::OPTIONS: return "OPTIONS";
        case Method::HEAD:    return "HEAD";
        default:              return "GET";
    }
}

HTTPLIB23_NODISCARD inline Method string_to_method(const string_view method_str) noexcept {
    if (method_str == "GET") return Method::GET;
    if (method_str == "POST") return Method::POST;
    if (method_str == "PUT") return Method::PUT;
    if (method_str == "DELETE") return Method::DELETE;
    if (method_str == "PATCH") return Method::PATCH;
    if (method_str == "OPTIONS") return Method::OPTIONS;
    if (method_str == "HEAD") return Method::HEAD;
    return Method::UNKNOWN;
}

/// <summary>
/// Case-insensitive transparent comparator for HTTP headers (zero-alloc string_view lookup on C++20+).
/// 不分大小寫之透明 HTTP Header 比較器（C++20+ 支援 string_view 零配置查詢）。
/// </summary>
struct CaseInsensitiveCompare {
    using is_transparent = void;

    COMPAT_NODISCARD auto operator()(const string_view a, const string_view b) const noexcept -> bool {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (std::tolower(static_cast<std::uint8_t>(a[i])) != std::tolower(static_cast<std::uint8_t>(b[i]))) {
                return false;
            }
        }
        return true;
    }
};

/// <summary>
/// Case-insensitive transparent hasher for HTTP headers (FNV-1a based).
/// 不分大小寫之透明 HTTP Header 雜湊計算器（基於 FNV-1a）。
/// </summary>
struct CaseInsensitiveHash {
    using is_transparent = void;

    COMPAT_NODISCARD auto operator()(const string_view str) const noexcept -> std::size_t {
        std::size_t h = static_cast<std::size_t>(1469598103934665603ULL);
        for (std::size_t i = 0; i < str.size(); ++i) {
            h ^= static_cast<std::size_t>(std::tolower(static_cast<std::uint8_t>(str[i])));
            h *= static_cast<std::size_t>(1099511628211ULL);
        }
        return h;
    }
};

using HeaderMap = std::unordered_map<std::string, std::string, CaseInsensitiveHash, CaseInsensitiveCompare>;

/// <summary>
/// Resolves a standard MIME content type from a file path or extension.
/// 依據檔案路徑或副檔名解析標準 MIME Content-Type。
/// </summary>
COMPAT_NODISCARD inline auto get_mime_type(const string_view path_or_ext) noexcept -> string_view {
    const std::size_t dot = path_or_ext.find_last_of('.');
    const string_view ext = (dot != string_view::npos) ? path_or_ext.substr(dot) : path_or_ext;
    if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".js" || ext == ".mjs") return "application/javascript; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".xml") return "application/xml; charset=utf-8";
    if (ext == ".txt" || ext == ".log" || ext == ".md") return "text/plain; charset=utf-8";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".gif") return "image/gif";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".webp") return "image/webp";
    if (ext == ".woff2") return "font/woff2";
    if (ext == ".woff") return "font/woff";
    if (ext == ".pdf") return "application/pdf";
    if (ext == ".wasm") return "application/wasm";
    if (ext == ".csv") return "text/csv; charset=utf-8";
    return "application/octet-stream";
}

} // namespace httplib23
