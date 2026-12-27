// filepath: fuzz/fuzz_url_decoder.cpp
/**
 * @file fuzz_url_decoder.cpp
 * @brief libFuzzer harness exercising URL decoder, query parser, JSON syntax validator,
 *        and HTML/JS escaping utilities.
 *        libFuzzer 模糊測試目標：覆蓋 URL 解碼、Query 解析、JSON 語法驗證與 HTML/JS 跳脫函式。
 */
#include "httplib23.hpp"
#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (!data || size == 0) return 0;
    const httplib23::string_view input(reinterpret_cast<const char*>(data), size);

    const std::string decoded = httplib23::detail::url_decode(input);
    (void)decoded;

    const auto query = httplib23::detail::parse_query_string(input);
    (void)query;

    const bool valid_json = httplib23::detail::validate_json_syntax(input);
    (void)valid_json;

    const std::string esc_html = httplib23::detail::escape_html(input);
    const std::string esc_js = httplib23::detail::escape_js_string(input);
    const std::string esc_json = httplib23::detail::escape_json(input);
    (void)esc_html;
    (void)esc_js;
    (void)esc_json;

    return 0;
}
