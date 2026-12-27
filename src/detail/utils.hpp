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

/// <summary>
/// Escapes HTML special characters to prevent XSS in generated documentation pages.
/// 跳脫 HTML 特殊字元以防止生成之文件頁面發生 XSS 攻擊。
/// </summary>
COMPAT_NODISCARD inline auto escape_html(const string_view str) -> std::string {
    std::string out;
    out.reserve(str.size() + 16);
    for (std::size_t i = 0; i < str.size(); ++i) {
        const char c = str[i];
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

/// <summary>
/// Escapes a string for safe embedding inside a JavaScript quoted string literal.
/// 跳脫字串以安全嵌入 JavaScript 引號字串常值中。
/// </summary>
COMPAT_NODISCARD inline auto escape_js_string(const string_view str) -> std::string {
    std::string out;
    out.reserve(str.size() + 16);
    for (std::size_t i = 0; i < str.size(); ++i) {
        const char c = str[i];
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"':  out += "\\\""; break;
            case '\'': out += "\\'"; break;
            case '<':  out += "\\u003c"; break;
            case '>':  out += "\\u003e"; break;
            case '&':  out += "\\u0026"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<std::uint8_t>(c) < 0x20) {
                    out += format_hex_u4(static_cast<std::uint8_t>(c));
                } else {
                    out.push_back(c);
                }
                break;
        }
    }
    return out;
}

/// <summary>
/// Lightweight RFC 8259 JSON syntax validator with bounded recursion depth.
/// 具遞迴深度上限之輕量級 RFC 8259 JSON 語法驗證器。
/// </summary>
class JsonSyntaxValidator {
private:
    static constexpr std::size_t MAX_DEPTH = 64;
    string_view m_s{};
    std::size_t m_pos{0};

    auto skip_ws() noexcept -> void {
        while (m_pos < m_s.size()) {
            const char c = m_s[m_pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++m_pos;
            } else {
                break;
            }
        }
    }

    COMPAT_NODISCARD auto parse_string() noexcept -> bool {
        if (m_pos >= m_s.size() || m_s[m_pos] != '"') return false;
        ++m_pos;
        while (m_pos < m_s.size()) {
            const unsigned char c = static_cast<unsigned char>(m_s[m_pos]);
            if (c == '"') {
                ++m_pos;
                return true;
            }
            if (c < 0x20) return false;
            if (c == '\\') {
                ++m_pos;
                if (m_pos >= m_s.size()) return false;
                const char e = m_s[m_pos];
                if (e == '"' || e == '\\' || e == '/' || e == 'b' || e == 'f' || e == 'n' || e == 'r' || e == 't') {
                    ++m_pos;
                } else if (e == 'u') {
                    ++m_pos;
                    if (m_pos + 4 > m_s.size()) return false;
                    for (std::size_t k = 0; k < 4; ++k) {
                        const unsigned char h = static_cast<unsigned char>(m_s[m_pos + k]);
                        if (!std::isxdigit(h)) return false;
                    }
                    m_pos += 4;
                } else {
                    return false;
                }
            } else {
                ++m_pos;
            }
        }
        return false;
    }

    COMPAT_NODISCARD auto parse_number() noexcept -> bool {
        if (m_pos < m_s.size() && m_s[m_pos] == '-') ++m_pos;
        if (m_pos >= m_s.size()) return false;
        if (m_s[m_pos] == '0') {
            ++m_pos;
        } else if (m_s[m_pos] >= '1' && m_s[m_pos] <= '9') {
            while (m_pos < m_s.size() && m_s[m_pos] >= '0' && m_s[m_pos] <= '9') ++m_pos;
        } else {
            return false;
        }
        if (m_pos < m_s.size() && m_s[m_pos] == '.') {
            ++m_pos;
            if (m_pos >= m_s.size() || m_s[m_pos] < '0' || m_s[m_pos] > '9') return false;
            while (m_pos < m_s.size() && m_s[m_pos] >= '0' && m_s[m_pos] <= '9') ++m_pos;
        }
        if (m_pos < m_s.size() && (m_s[m_pos] == 'e' || m_s[m_pos] == 'E')) {
            ++m_pos;
            if (m_pos < m_s.size() && (m_s[m_pos] == '+' || m_s[m_pos] == '-')) ++m_pos;
            if (m_pos >= m_s.size() || m_s[m_pos] < '0' || m_s[m_pos] > '9') return false;
            while (m_pos < m_s.size() && m_s[m_pos] >= '0' && m_s[m_pos] <= '9') ++m_pos;
        }
        return true;
    }

    COMPAT_NODISCARD auto parse_literal(const string_view lit) noexcept -> bool {
        if (m_pos + lit.size() > m_s.size()) return false;
        if (m_s.substr(m_pos, lit.size()) != lit) return false;
        m_pos += lit.size();
        return true;
    }

    COMPAT_NODISCARD auto parse_value(const std::size_t depth) noexcept -> bool {
        if (depth > MAX_DEPTH) return false;
        skip_ws();
        if (m_pos >= m_s.size()) return false;
        const char c = m_s[m_pos];
        if (c == '{') return parse_object(depth + 1);
        if (c == '[') return parse_array(depth + 1);
        if (c == '"') return parse_string();
        if (c == 't') return parse_literal("true");
        if (c == 'f') return parse_literal("false");
        if (c == 'n') return parse_literal("null");
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number();
        return false;
    }

    COMPAT_NODISCARD auto parse_object(const std::size_t depth) noexcept -> bool {
        ++m_pos; // '{'
        skip_ws();
        if (m_pos < m_s.size() && m_s[m_pos] == '}') {
            ++m_pos;
            return true;
        }
        while (true) {
            skip_ws();
            if (!parse_string()) return false;
            skip_ws();
            if (m_pos >= m_s.size() || m_s[m_pos] != ':') return false;
            ++m_pos;
            if (!parse_value(depth)) return false;
            skip_ws();
            if (m_pos >= m_s.size()) return false;
            if (m_s[m_pos] == '}') {
                ++m_pos;
                return true;
            }
            if (m_s[m_pos] != ',') return false;
            ++m_pos;
        }
    }

    COMPAT_NODISCARD auto parse_array(const std::size_t depth) noexcept -> bool {
        ++m_pos; // '['
        skip_ws();
        if (m_pos < m_s.size() && m_s[m_pos] == ']') {
            ++m_pos;
            return true;
        }
        while (true) {
            if (!parse_value(depth)) return false;
            skip_ws();
            if (m_pos >= m_s.size()) return false;
            if (m_s[m_pos] == ']') {
                ++m_pos;
                return true;
            }
            if (m_s[m_pos] != ',') return false;
            ++m_pos;
        }
    }

public:
    explicit JsonSyntaxValidator(const string_view s) noexcept : m_s(s) {}

    COMPAT_NODISCARD auto validate() noexcept -> bool {
        if (!parse_value(0)) return false;
        skip_ws();
        return m_pos == m_s.size();
    }
};

/// <summary>
/// Validates whether the input view is syntactically valid RFC 8259 JSON.
/// 驗證輸入視圖是否符合 RFC 8259 JSON 語法規範。
/// </summary>
COMPAT_NODISCARD inline auto validate_json_syntax(const string_view json_sv) noexcept -> bool {
    JsonSyntaxValidator validator(json_sv);
    return validator.validate();
}

/// <summary>
/// Result of validating HTTP/1.1 request line and headers for framing and smuggling attacks.
/// HTTP/1.1 請求列與標頭框架/夾帶攻擊驗證結果。
/// </summary>
struct HeaderInspectResult {
    std::int32_t error_status{0}; // 0 = OK, otherwise 400 / 413 / 414 / 431
    string_view error_message{};
    std::size_t content_length{0};
    bool has_content_length{false};
    bool has_transfer_encoding{false};
    bool is_chunked{false};
    bool keep_alive{true};
    bool expect_continue{false};
    std::size_t header_count{0};
};

/// <summary>
/// Validates request line URI length, header count, Content-Length conflicts, and CL+TE smuggling.
/// 驗證請求列 URI 長度、標頭數量上限、重複衝突之 Content-Length 與 CL+TE 請求夾帶攻擊。
/// </summary>
COMPAT_NODISCARD inline auto inspect_request_headers(
    const string_view header_sv,
    const ServerLimits& limits
) noexcept -> HeaderInspectResult {
    HeaderInspectResult out{};

    const std::size_t req_line_end = header_sv.find("\r\n");
    const string_view req_line = (req_line_end == string_view::npos) ? header_sv : header_sv.substr(0, req_line_end);

    const std::size_t sp1 = req_line.find(' ');
    if (sp1 == string_view::npos) {
        out.error_status = 400;
        out.error_message = "Malformed Request Line";
        return out;
    }
    const std::size_t sp2 = req_line.find(' ', sp1 + 1);
    if (sp2 == string_view::npos) {
        out.error_status = 400;
        out.error_message = "Malformed Request Line";
        return out;
    }
    const string_view target = req_line.substr(sp1 + 1, sp2 - sp1 - 1);
    if (target.size() > limits.max_uri_length) {
        out.error_status = 414;
        out.error_message = "URI Too Long";
        return out;
    }

    if (req_line_end == string_view::npos) return out;
    std::size_t pos = req_line_end + 2;
    while (pos < header_sv.size()) {
        std::size_t line_end = header_sv.find("\r\n", pos);
        if (line_end == string_view::npos) line_end = header_sv.size();
        const string_view line = header_sv.substr(pos, line_end - pos);
        pos = (line_end == header_sv.size()) ? header_sv.size() : (line_end + 2);
        if (line.empty()) continue;

        ++out.header_count;
        if (out.header_count > limits.max_header_count) {
            out.error_status = 431;
            out.error_message = "Request Header Fields Too Large";
            return out;
        }

        const std::size_t colon = line.find(':');
        if (colon == string_view::npos) {
            out.error_status = 400;
            out.error_message = "Malformed Header Line";
            return out;
        }
        const string_view key = trim(line.substr(0, colon));
        const string_view val = trim(line.substr(colon + 1));

        if (CaseInsensitiveCompare{}(key, "Content-Length")) {
            if (val.empty()) {
                out.error_status = 400;
                out.error_message = "Invalid Content-Length";
                return out;
            }
            for (std::size_t k = 0; k < val.size(); ++k) {
                if (val[k] < '0' || val[k] > '9') {
                    out.error_status = 400;
                    out.error_message = "Invalid Content-Length";
                    return out;
                }
            }
            std::size_t parsed_len = 0;
            const auto res = compat::from_chars(val.data(), val.data() + val.size(), parsed_len);
            if (res.ec != std::errc{} || res.ptr != val.data() + val.size()) {
                out.error_status = 400;
                out.error_message = "Invalid Content-Length";
                return out;
            }
            if (out.has_content_length && out.content_length != parsed_len) {
                out.error_status = 400;
                out.error_message = "Conflicting Content-Length Headers";
                return out;
            }
            out.has_content_length = true;
            out.content_length = parsed_len;
        } else if (CaseInsensitiveCompare{}(key, "Transfer-Encoding")) {
            out.has_transfer_encoding = true;
            if (val.find("chunked") != string_view::npos || val.find("CHUNKED") != string_view::npos) {
                out.is_chunked = true;
            }
        } else if (CaseInsensitiveCompare{}(key, "Connection")) {
            if (CaseInsensitiveCompare{}(val, "close")) {
                out.keep_alive = false;
            } else if (CaseInsensitiveCompare{}(val, "keep-alive")) {
                out.keep_alive = true;
            }
        } else if (CaseInsensitiveCompare{}(key, "Expect")) {
            if (CaseInsensitiveCompare{}(val, "100-continue")) {
                out.expect_continue = true;
            }
        }
    }

    // Reject requests specifying both Content-Length and Transfer-Encoding (RFC 7230 smuggling guard).
    // 同時出現 Content-Length 與 Transfer-Encoding 時立即拒絕（防範 HTTP 請求夾帶攻擊）。
    if (out.has_content_length && out.has_transfer_encoding) {
        out.error_status = 400;
        out.error_message = "Ambiguous Content-Length and Transfer-Encoding";
        return out;
    }

    if (out.content_length > limits.max_body_size) {
        out.error_status = 413;
        out.error_message = "Payload Too Large";
        return out;
    }

    return out;
}

} // namespace detail

} // namespace httplib23
