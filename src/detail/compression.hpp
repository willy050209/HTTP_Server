// filepath: src/detail/compression.hpp
/**
 * @file compression.hpp
 * @brief Optional HTTP response compression middleware supporting gzip (zlib) and zstd
 *        gated by -DHTTPLIB23_ENABLE_ZLIB and -DHTTPLIB23_ENABLE_ZSTD (zero deps by default).
 *        可選式 HTTP 回應壓縮中介層，支援 gzip（zlib）與 zstd，
 *        透過 -DHTTPLIB23_ENABLE_ZLIB 與 -DHTTPLIB23_ENABLE_ZSTD 啟用（預設維持零外部相依）。
 */
#pragma once

#include "http_message.hpp"
#include "utils.hpp"

#if defined(HTTPLIB23_ENABLE_ZLIB)
    #include <zlib.h>
#endif
#if defined(HTTPLIB23_ENABLE_ZSTD)
    #include <zstd.h>
#endif

namespace httplib23 {

/// <summary>
/// Configuration options for HTTP response compression middleware.
/// HTTP 回應壓縮中介層之組態選項。
/// </summary>
struct CompressionOptions {
    std::size_t min_size{1024u};
    std::int32_t gzip_level{6};
    std::int32_t zstd_level{3};
    bool enable_gzip{true};
    bool enable_zstd{true};
    std::vector<std::string> content_type_allowlist{
        "text/",
        "application/json",
        "application/javascript",
        "application/xml",
        "image/svg+xml",
        "application/wasm"
    };
};

namespace detail {

/// <summary>
/// Checks whether a Content-Type header represents a compressible non-streaming media type.
/// 檢查 Content-Type 是否為可壓縮且非串流之媒體類型。
/// </summary>
COMPAT_NODISCARD inline auto is_compressible_content_type(
    const string_view content_type,
    const std::vector<std::string>& allowlist
) noexcept -> bool {
    if (content_type.empty()) return false;
    std::size_t end = content_type.find(';');
    const string_view raw_mime = trim((end == string_view::npos) ? content_type : content_type.substr(0u, end));

    std::string mime;
    mime.reserve(raw_mime.size());
    for (std::size_t i = 0; i < raw_mime.size(); ++i) {
        mime.push_back(static_cast<char>(std::tolower(static_cast<std::uint8_t>(raw_mime[i]))));
    }

    // Explicitly exclude SSE streaming and already-compressed formats.
    // 明確排除 SSE 串流與已壓縮媒體格式。
    if (mime == "text/event-stream" ||
        mime == "image/png" || mime == "image/jpeg" || mime == "image/gif" || mime == "image/webp" ||
        mime == "application/gzip" || mime == "application/zip" || mime == "application/zstd" ||
        mime == "font/woff2" ||
        starts_with(mime, "video/") || starts_with(mime, "audio/")) {
        return false;
    }

    for (const auto& prefix : allowlist) {
        if (starts_with(mime, prefix)) {
            return true;
        }
    }
    return false;
}

/// <summary>
/// Negotiates the preferred Content-Encoding ("zstd", "gzip", or "") from Accept-Encoding
/// honoring RFC 7231 q-values (q=0 excluded, zstd preferred on ties).
/// 依據 RFC 7231 q-value 協商最佳 Content-Encoding（排除 q=0，同分優先選用 zstd）。
/// </summary>
COMPAT_NODISCARD inline auto negotiate_encoding(
    const string_view accept_encoding,
    const bool allow_zstd,
    const bool allow_gzip
) noexcept -> std::string {
    if (accept_encoding.empty() || (!allow_zstd && !allow_gzip)) return "";

    double q_zstd = -1.0;
    double q_gzip = -1.0;
    double q_wild = -1.0;

    std::size_t pos = 0u;
    while (pos < accept_encoding.size()) {
        const std::size_t comma = accept_encoding.find(',', pos);
        const string_view item = trim(accept_encoding.substr(
            pos, (comma == string_view::npos ? accept_encoding.size() : comma) - pos));
        pos = (comma == string_view::npos) ? accept_encoding.size() : (comma + 1u);
        if (item.empty()) continue;

        const std::size_t semi = item.find(';');
        const string_view raw_tok = trim((semi == string_view::npos) ? item : item.substr(0u, semi));
        double q = 1.0;
        if (semi != string_view::npos) {
            const string_view params = item.substr(semi + 1u);
            const std::size_t qpos = params.find("q=");
            if (qpos == string_view::npos) {
                const std::size_t Qpos = params.find("Q=");
                if (Qpos != string_view::npos) {
                    const string_view qval = trim(params.substr(Qpos + 2u));
                    const std::string qstr(qval.data(), qval.size());
                    char* endp = nullptr;
                    const double parsed = std::strtod(qstr.c_str(), &endp);
                    if (endp != qstr.c_str()) q = parsed;
                }
            } else {
                const string_view qval = trim(params.substr(qpos + 2u));
                const std::string qstr(qval.data(), qval.size());
                char* endp = nullptr;
                const double parsed = std::strtod(qstr.c_str(), &endp);
                if (endp != qstr.c_str()) q = parsed;
            }
        }
        if (q < 0.0) q = 0.0;
        if (q > 1.0) q = 1.0;

        if (CaseInsensitiveCompare{}(raw_tok, "zstd")) {
            q_zstd = q;
        } else if (CaseInsensitiveCompare{}(raw_tok, "gzip") || CaseInsensitiveCompare{}(raw_tok, "x-gzip")) {
            q_gzip = q;
        } else if (raw_tok == "*") {
            q_wild = q;
        }
    }

    const double eff_zstd = allow_zstd ? ((q_zstd >= 0.0) ? q_zstd : ((q_wild >= 0.0) ? q_wild : 0.0)) : 0.0;
    const double eff_gzip = allow_gzip ? ((q_gzip >= 0.0) ? q_gzip : ((q_wild >= 0.0) ? q_wild : 0.0)) : 0.0;

    if (eff_zstd <= 0.0 && eff_gzip <= 0.0) return "";
    if (eff_zstd >= eff_gzip) return "zstd";
    return "gzip";
}

/// <summary>
/// Appends a token to the Vary response header without introducing duplicates.
/// 將指定 Token 附加至 Vary 回應標頭並避免重複項目。
/// </summary>
inline auto append_vary_header(Response& res, const string_view token) -> void {
    const auto existing = res.get_header_view("Vary");
    if (!existing.has_value() || existing->empty()) {
        res.set_header("Vary", std::string(token));
        return;
    }
    std::size_t pos = 0u;
    while (pos < existing->size()) {
        const std::size_t comma = existing->find(',', pos);
        const string_view part = trim(existing->substr(
            pos, (comma == string_view::npos ? existing->size() : comma) - pos));
        if (CaseInsensitiveCompare{}(part, token) || part == "*") {
            return;
        }
        pos = (comma == string_view::npos) ? existing->size() : (comma + 1u);
    }
    res.set_header("Vary", std::string(*existing) + ", " + std::string(token));
}

#if defined(HTTPLIB23_ENABLE_ZLIB)
/// <summary>
/// Compresses input bytes using zlib gzip format (RAII z_stream guard).
/// 使用 zlib gzip 格式壓縮資料（含 RAII z_stream 資源防護）。
/// </summary>
COMPAT_NODISCARD inline auto compress_gzip(const string_view input, const std::int32_t level = 6) -> optional<std::string> {
    struct DeflateGuard {
        z_stream zs{};
        bool active{false};
        ~DeflateGuard() noexcept {
            if (active) {
                (void)::deflateEnd(&zs);
            }
        }
    } guard;

    const int lvl = (level < 0 || level > 9) ? Z_DEFAULT_COMPRESSION : static_cast<int>(level);
    if (::deflateInit2(&guard.zs, lvl, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        return nullopt;
    }
    guard.active = true;

    std::string out;
    out.resize(::deflateBound(&guard.zs, static_cast<uLong>(input.size())));
    guard.zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
    guard.zs.avail_in = static_cast<uInt>(input.size());
    guard.zs.next_out = reinterpret_cast<Bytef*>(&out[0]);
    guard.zs.avail_out = static_cast<uInt>(out.size());

    const int rc = ::deflate(&guard.zs, Z_FINISH);
    if (rc != Z_STREAM_END) {
        return nullopt;
    }
    out.resize(static_cast<std::size_t>(guard.zs.total_out));
    return out;
}

/// <summary>
/// Decompresses gzip-encoded bytes using zlib with bounded output safety.
/// 使用 zlib 解壓縮 gzip 資料。
/// </summary>
COMPAT_NODISCARD inline auto decompress_gzip(const string_view input) -> optional<std::string> {
    struct InflateGuard {
        z_stream zs{};
        bool active{false};
        ~InflateGuard() noexcept {
            if (active) {
                (void)::inflateEnd(&zs);
            }
        }
    } guard;

    if (::inflateInit2(&guard.zs, 15 + 32) != Z_OK) {
        return nullopt;
    }
    guard.active = true;

    guard.zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
    guard.zs.avail_in = static_cast<uInt>(input.size());

    std::string out;
    char buf[16384]{};
    int rc = Z_OK;
    do {
        guard.zs.next_out = reinterpret_cast<Bytef*>(buf);
        guard.zs.avail_out = static_cast<uInt>(sizeof(buf));
        rc = ::inflate(&guard.zs, 0);
        if (rc != Z_OK && rc != Z_STREAM_END) {
            return nullopt;
        }
        const std::size_t produced = sizeof(buf) - static_cast<std::size_t>(guard.zs.avail_out);
        if (produced > 0u) {
            out.append(buf, produced);
        }
    } while (rc == Z_OK);

    return out;
}
#endif

#if defined(HTTPLIB23_ENABLE_ZSTD)
/// <summary>
/// Compresses input bytes using libzstd.
/// 使用 libzstd 壓縮資料。
/// </summary>
COMPAT_NODISCARD inline auto compress_zstd(const string_view input, const std::int32_t level = 3) -> optional<std::string> {
    const std::size_t bound = ::ZSTD_compressBound(input.size());
    std::string out;
    out.resize(bound);
    const std::size_t n = ::ZSTD_compress(&out[0], bound, input.data(), input.size(), static_cast<int>(level));
    if (::ZSTD_isError(n)) {
        return nullopt;
    }
    out.resize(n);
    return out;
}

/// <summary>
/// Decompresses zstd-encoded bytes using libzstd frame size header with streaming fallback.
/// 使用 libzstd 解壓縮資料（優先讀取 Frame Size，並支援串流回退）。
/// </summary>
COMPAT_NODISCARD inline auto decompress_zstd(const string_view input) -> optional<std::string> {
    const unsigned long long content_size = ::ZSTD_getFrameContentSize(input.data(), input.size());
    if (content_size != ZSTD_CONTENTSIZE_ERROR && content_size != ZSTD_CONTENTSIZE_UNKNOWN) {
        std::string out;
        out.resize(static_cast<std::size_t>(content_size));
        const std::size_t n = ::ZSTD_decompress(&out[0], out.size(), input.data(), input.size());
        if (::ZSTD_isError(n)) {
            return nullopt;
        }
        out.resize(n);
        return out;
    }

    ZSTD_DStream* dstream = ::ZSTD_createDStream();
    if (!dstream) return nullopt;
    struct DStreamGuard {
        ZSTD_DStream* ds{nullptr};
        ~DStreamGuard() noexcept {
            if (ds) (void)::ZSTD_freeDStream(ds);
        }
    } guard{dstream};

    if (::ZSTD_isError(::ZSTD_initDStream(dstream))) return nullopt;
    ZSTD_inBuffer in_buf{input.data(), input.size(), 0u};
    std::string out;
    char tmp[16384]{};
    while (in_buf.pos < in_buf.size) {
        ZSTD_outBuffer out_buf{tmp, sizeof(tmp), 0u};
        const std::size_t ret = ::ZSTD_decompressStream(dstream, &out_buf, &in_buf);
        if (::ZSTD_isError(ret)) return nullopt;
        if (out_buf.pos > 0u) {
            out.append(tmp, out_buf.pos);
        }
    }
    return out;
}
#endif

} // namespace detail

/// <summary>
/// Creates a response middleware that negotiates and compresses eligible HTTP payloads
/// using zstd or gzip when compiled with -DHTTPLIB23_ENABLE_ZSTD / -DHTTPLIB23_ENABLE_ZLIB.
/// 建立回應壓縮中介層，於啟用編譯旗標時自動依 Accept-Encoding 執行 zstd 或 gzip 壓縮。
/// </summary>
COMPAT_NODISCARD inline auto make_compression_middleware(CompressionOptions opts = CompressionOptions{}) -> std::function<void(const Request&, Response&)> {
    return [opts](const Request& req, Response& res) -> void {
        if (res.file.active || res.chunked || res.body.size() < opts.min_size) return;
        if (res.status < 200 || res.status == 204 || res.status == 304) return;
        if (res.get_header_view("Content-Encoding").has_value()) return;

        const auto ct_opt = res.get_header_view("Content-Type");
        if (!ct_opt.has_value() || !detail::is_compressible_content_type(*ct_opt, opts.content_type_allowlist)) {
            return;
        }

        detail::append_vary_header(res, "Accept-Encoding");

#if defined(HTTPLIB23_ENABLE_ZSTD)
        const bool can_zstd = opts.enable_zstd;
#else
        const bool can_zstd = false;
#endif
#if defined(HTTPLIB23_ENABLE_ZLIB)
        const bool can_gzip = opts.enable_gzip;
#else
        const bool can_gzip = false;
#endif

        const auto accept_opt = req.get_header_view("Accept-Encoding");
        if (!accept_opt.has_value()) return;
        const std::string chosen = detail::negotiate_encoding(*accept_opt, can_zstd, can_gzip);
        if (chosen.empty()) return;

        optional<std::string> compressed = nullopt;
#if defined(HTTPLIB23_ENABLE_ZSTD)
        if (chosen == "zstd") {
            compressed = detail::compress_zstd(res.body, opts.zstd_level);
        }
#endif
#if defined(HTTPLIB23_ENABLE_ZLIB)
        if (chosen == "gzip") {
            compressed = detail::compress_gzip(res.body, opts.gzip_level);
        }
#endif

        if (compressed.has_value() && compressed->size() < res.body.size()) {
            res.body = std::move(*compressed);
            res.set_header("Content-Encoding", chosen);
        }
    };
}

} // namespace httplib23
