// filepath: fuzz/fuzz_http_parser.cpp
/**
 * @file fuzz_http_parser.cpp
 * @brief libFuzzer harness exercising HTTP header inspection, chunked decoder,
 *        byte-range parser, and RFC 6455 WebSocket frame decoder.
 *        libFuzzer 模糊測試目標：覆蓋 HTTP 標頭驗證、Chunked 解碼、Range 解析與 WebSocket 訊框解碼。
 */
#include "httplib23.hpp"
#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    if (!data || size == 0) return 0;
    const httplib23::string_view input(reinterpret_cast<const char*>(data), size);

    // 1. HTTP request line & smuggling header inspector
    httplib23::ServerLimits limits;
    limits.max_body_size = 64u * 1024u;
    const auto hdr_res = httplib23::detail::inspect_request_headers(input, limits);
    (void)hdr_res;

    // 2. Incremental ChunkedDecoder
    {
        httplib23::detail::ChunkedDecoder dec;
        std::size_t consumed = 0;
        const auto res = dec.feed(input, 64u * 1024u, consumed);
        (void)res;
        if (size > 2) {
            dec.reset();
            const std::size_t mid = size / 2;
            const auto r1 = dec.feed(input.substr(0, mid), 64u * 1024u, consumed);
            if (r1 == httplib23::detail::ChunkedDecoder::Result::NeedMore) {
                const auto r2 = dec.feed(input.substr(mid), 64u * 1024u, consumed);
                (void)r2;
            }
        }
    }

    // 3. HTTP Range parser
    const auto br = httplib23::detail::parse_byte_range(input, 1024ULL);
    (void)br;

    // 4. WebSocket RFC 6455 frame decoder
    {
        httplib23::WsFrameDecoder ws_dec;
        ws_dec.append(input);
        httplib23::WsFrame frame;
        for (std::int32_t i = 0; i < 8; ++i) {
            const auto r = ws_dec.next_frame(frame, 64u * 1024u);
            if (r != httplib23::WsFrameDecoder::Result::FrameReady) break;
        }
    }

    return 0;
}
