// filepath: src/detail/middleware.hpp
/**
 * @file middleware.hpp
 * @brief Built-in production HTTP middleware factories: CORS, Token-Bucket Rate Limiter,
 *        and Static Files with path traversal protection, HEAD, Range, and TransmitFile.
 *        內建生產級 HTTP 中介層工廠：CORS、權杖桶速率限制器與靜態檔案服務（含路徑穿越防護、Range 與 TransmitFile）。
 */
#pragma once

#include "http_message.hpp"
#include "utils.hpp"

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    #include <sys/stat.h>
#else
    #include <sys/stat.h>
#endif

namespace httplib23 {

// ============================================================================
// 13. Built-in Middleware Factories (CORS, Rate Limiter, Static Files)
// ============================================================================

struct CorsOptions {
    std::string allow_origin{"*"};
    std::string allow_methods{"GET, POST, PUT, PATCH, DELETE, OPTIONS, HEAD"};
    std::string allow_headers{"Content-Type, Authorization, X-Requested-With"};
    std::string expose_headers{};
    bool allow_credentials{false};
    std::int32_t max_age_seconds{600};
};

/// <summary>
/// Creates a CORS middleware handling response headers and OPTIONS preflight requests.
/// 建立處理 CORS 回應標頭與 OPTIONS 預檢請求之中介層。
/// </summary>
COMPAT_NODISCARD inline auto make_cors_middleware(CorsOptions opts = CorsOptions{}) -> std::function<bool(Request&, Response&)> {
    return [opts](Request& req, Response& res) -> bool {
        const auto origin_opt = req.get_header_view("Origin");
        if (opts.allow_origin == "*" && !opts.allow_credentials) {
            res.set_header("Access-Control-Allow-Origin", "*");
        } else if (origin_opt.has_value() && (opts.allow_origin == "*" || *origin_opt == opts.allow_origin)) {
            res.set_header("Access-Control-Allow-Origin", std::string(*origin_opt));
            res.set_header("Vary", "Origin");
        }
        res.set_header("Access-Control-Allow-Methods", opts.allow_methods);
        res.set_header("Access-Control-Allow-Headers", opts.allow_headers);
        if (!opts.expose_headers.empty()) {
            res.set_header("Access-Control-Expose-Headers", opts.expose_headers);
        }
        if (opts.allow_credentials) {
            res.set_header("Access-Control-Allow-Credentials", "true");
        }
        if (req.method == Method::OPTIONS && req.get_header_view("Access-Control-Request-Method").has_value()) {
            res.set_header("Access-Control-Max-Age", std::to_string(opts.max_age_seconds));
            res.status = 204;
            res.body.clear();
            return false;
        }
        return true;
    };
}

struct RateLimitOptions {
    double requests_per_second{20.0};
    double burst{20.0};
    std::string key_header{}; // If empty, uses req.remote_ip
};

/// <summary>
/// Creates a thread-safe per-client Token Bucket rate limiter middleware (HTTP 429).
/// 建立執行緒安全之權杖桶速率限制器中介層（超限回傳 HTTP 429 與 Retry-After）。
/// </summary>
COMPAT_NODISCARD inline auto make_rate_limiter_middleware(RateLimitOptions opts = RateLimitOptions{}) -> std::function<bool(Request&, Response&)> {
    struct Bucket {
        double tokens{0.0};
        std::chrono::steady_clock::time_point last_refill{};
    };
    struct State {
        std::mutex mutex{};
        std::unordered_map<std::string, Bucket> buckets{};
    };
    auto state = std::make_shared<State>();

    return [opts, state](Request& req, Response& res) -> bool {
        std::string key;
        if (!opts.key_header.empty()) {
            const auto hv = req.get_header_view(opts.key_header);
            if (hv.has_value()) key = std::string(*hv);
        }
        if (key.empty()) {
            key = req.remote_ip.empty() ? std::string("unknown") : req.remote_ip;
        }

        const auto now = std::chrono::steady_clock::now();
        bool allowed = false;
        std::int32_t retry_after = 1;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            auto it = state->buckets.find(key);
            if (it == state->buckets.end()) {
                Bucket b;
                b.tokens = opts.burst;
                b.last_refill = now;
                it = state->buckets.emplace(std::move(key), b).first;
            }
            const double elapsed_sec = std::chrono::duration<double>(now - it->second.last_refill).count();
            if (elapsed_sec > 0.0) {
                it->second.tokens += elapsed_sec * opts.requests_per_second;
                if (it->second.tokens > opts.burst) {
                    it->second.tokens = opts.burst;
                }
                it->second.last_refill = now;
            }
            if (it->second.tokens >= 1.0) {
                it->second.tokens -= 1.0;
                allowed = true;
            } else {
                const double deficit = 1.0 - it->second.tokens;
                const double wait_sec = (opts.requests_per_second > 0.0) ? (deficit / opts.requests_per_second) : 1.0;
                retry_after = static_cast<std::int32_t>(wait_sec) + 1;
            }
        }

        if (!allowed) {
            res.status = 429;
            res.set_header("Retry-After", std::to_string(retry_after));
            res.set_content("429 Too Many Requests", "text/plain");
            return false;
        }
        return true;
    };
}

struct StaticFilesOptions {
    std::string url_prefix{"/static"};
    std::string root_dir{"./public"};
    std::string index_file{"index.html"};
};

namespace detail {

COMPAT_NODISCARD inline auto is_safe_relative_subpath(const string_view rel) noexcept -> bool {
    if (rel.find('\0') != string_view::npos) return false;
    if (rel.find('\\') != string_view::npos) return false;
    if (rel.find("..") != string_view::npos) return false;
    if (rel.find(':') != string_view::npos) return false;
    return true;
}

COMPAT_NODISCARD inline auto stat_regular_file_size(const std::string& path, std::uint64_t& out_size) noexcept -> bool {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    struct _stat64 st{};
    if (_stat64(path.c_str(), &st) != 0) return false;
    if ((st.st_mode & _S_IFREG) == 0) return false;
    out_size = static_cast<std::uint64_t>(st.st_size);
    return true;
#else
    struct stat st{};
    if (::stat(path.c_str(), &st) != 0) return false;
    if (!S_ISREG(st.st_mode)) return false;
    out_size = static_cast<std::uint64_t>(st.st_size);
    return true;
#endif
}

} // namespace detail

/// <summary>
/// Creates a static files middleware supporting path traversal defense, MIME detection,
/// HTTP Range (206/416), HEAD, and zero-copy TransmitFile delivery.
/// 建立靜態檔案服務中介層，支援路徑穿越防護、MIME 偵測、HTTP Range、HEAD 與 TransmitFile 零拷貝。
/// </summary>
COMPAT_NODISCARD inline auto make_static_files_middleware(StaticFilesOptions opts) -> std::function<bool(Request&, Response&)> {
    // Normalize trailing slashes on prefix and root_dir.
    while (opts.url_prefix.size() > 1 && opts.url_prefix.back() == '/') opts.url_prefix.pop_back();
    while (opts.root_dir.size() > 1 && (opts.root_dir.back() == '/' || opts.root_dir.back() == '\\')) opts.root_dir.pop_back();

    return [opts](Request& req, Response& res) -> bool {
        if (req.method != Method::GET && req.method != Method::HEAD) return true;

        const string_view req_path(req.path);
        const string_view prefix(opts.url_prefix);
        if (!detail::starts_with(req_path, prefix)) return true;
        if (req_path.size() > prefix.size() && req_path[prefix.size()] != '/' && prefix != "/") return true;

        string_view raw_sub = (prefix == "/") ? req_path : req_path.substr(prefix.size());
        const std::string decoded_sub = detail::url_decode(raw_sub);
        if (!detail::is_safe_relative_subpath(decoded_sub)) {
            res.status = 403;
            res.set_content("403 Forbidden", "text/plain");
            return false;
        }

        std::string rel = decoded_sub;
        if (rel.empty() || rel == "/") {
            rel = "/" + opts.index_file;
        } else if (rel.back() == '/') {
            rel += opts.index_file;
        }

        const std::string full_path = opts.root_dir + rel;
        std::uint64_t total_size = 0;
        if (!detail::stat_regular_file_size(full_path, total_size)) {
            return true; // Let router return 404 or handle dynamically.
        }

        const string_view mime = get_mime_type(full_path);
        const auto range_opt = req.get_header_view("Range");
        if (range_opt.has_value()) {
            const auto br = detail::parse_byte_range(*range_opt, total_size);
            if (br.status == detail::ByteRange::Status::Unsatisfiable) {
                res.status = 416;
                res.set_header("Content-Range", "bytes */" + std::to_string(total_size));
                res.set_content("416 Range Not Satisfiable", "text/plain");
                return false;
            }
            if (br.status == detail::ByteRange::Status::Ok) {
                const std::uint64_t len = br.end - br.start + 1;
                res.status = 206;
                res.set_header("Content-Range", "bytes " + std::to_string(br.start) + "-" + std::to_string(br.end) + "/" + std::to_string(total_size));
                res.set_file(full_path, mime, br.start, len, total_size);
                return false;
            }
        }

        res.status = 200;
        res.set_file(full_path, mime, 0, total_size, total_size);
        return false;
    };
}

} // namespace httplib23
