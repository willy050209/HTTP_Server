// filepath: src/detail/utils.hpp
/**
 * @file utils.hpp
 * @brief Pure string, URL, query string, and JSON escaping utility functions.
 *        純函數式字串處理、URL 編解碼、Query String 解析與 JSON 跳脫工具函式。
 */
#pragma once

#include "types.hpp"

namespace httplib23 {

// ============================================================================
// 2. Utility Pure Functions
// ============================================================================

namespace detail {

HTTPLIB23_NODISCARD inline bool starts_with(const string_view s, const string_view prefix) noexcept {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}
HTTPLIB23_NODISCARD inline bool starts_with(const string_view s, char c) noexcept {
    return !s.empty() && s[0] == c;
}
HTTPLIB23_NODISCARD inline bool ends_with(const string_view s, const string_view suffix) noexcept {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}
HTTPLIB23_NODISCARD inline bool ends_with(const string_view s, char c) noexcept {
    return !s.empty() && s[s.size() - 1] == c;
}

HTTPLIB23_NODISCARD inline bool contains_crlf(const string_view str) noexcept {
    return str.find('\r') != string_view::npos || str.find('\n') != string_view::npos;
}

HTTPLIB23_NODISCARD inline string_view trim(const string_view str) noexcept {
    const size_t first = str.find_first_not_of(" \t\r\n");
    if (first == string_view::npos) return "";
    const size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

HTTPLIB23_NODISCARD inline std::string url_encode(const string_view str) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex;
    for (size_t i = 0; i < str.size(); ++i) {
        char c = str[i];
        const auto uc = static_cast<uint8_t>(c);
        if (std::isalnum(uc) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << c;
        } else {
            escaped << '%' << std::uppercase << static_cast<int32_t>(uc);
        }
    }
    return escaped.str();
}

HTTPLIB23_NODISCARD inline std::string url_decode(const string_view str) {
    std::string result;
    result.reserve(str.size());
    for (size_t i = 0; i < str.size(); ++i) {
        if (str[i] == '%') {
            if (i + 2 < str.size()) {
                const string_view hex_sv = str.substr(i + 1, 2);
                int32_t value = 0;
                const auto res = compat::from_chars(hex_sv.data(), hex_sv.data() + 2, value, 16);
                if (res.ec == std::errc{}) {
                    result += static_cast<char>(value);
                    i += 2;
                } else {
                    result += str[i];
                }
            } else {
                result += str[i];
            }
        } else if (str[i] == '+') {
            result += ' ';
        } else {
            result += str[i];
        }
    }
    return result;
}

HTTPLIB23_NODISCARD inline std::map<std::string, std::string> parse_query_string(const string_view query_str) {
    std::map<std::string, std::string> params;
    size_t start = 0;
    while (start < query_str.size()) {
        const size_t end = query_str.find('&', start);
        const string_view pair = query_str.substr(start, (end == string_view::npos ? query_str.size() : end) - start);
        const size_t eq = pair.find('=');
        if (eq != string_view::npos) {
            std::string key = url_decode(pair.substr(0, eq));
            std::string val = url_decode(pair.substr(eq + 1));
            params[std::move(key)] = std::move(val);
        } else if (!pair.empty()) {
            std::string key = url_decode(pair);
            params[std::move(key)] = "";
        }
        if (end == string_view::npos) break;
        start = end + 1;
    }
    return params;
}

HTTPLIB23_NODISCARD inline std::string format_hex_u4(uint8_t c) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
    return std::string(buf);
}

HTTPLIB23_NODISCARD inline std::string escape_json(const string_view str) {
    std::string out;
    out.reserve(str.size() + 16);
    for (size_t i = 0; i < str.size(); ++i) {
        char c = str[i];
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<uint8_t>(c) < 0x20) {
                    out += format_hex_u4(static_cast<uint8_t>(c));
                } else {
                    out += c;
                }
                break;
        }
    }
    return out;
}

} // namespace detail

} // namespace httplib23
