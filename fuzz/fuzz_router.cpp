// filepath: fuzz/fuzz_router.cpp
/**
 * @file fuzz_router.cpp
 * @brief libFuzzer harness exercising the zero-allocation compressed Radix Tree router.
 *        libFuzzer 模糊測試目標：覆蓋零配置路徑壓縮 Radix Tree 路由引擎。
 */
#include "httplib23.hpp"
#include <cstddef>
#include <cstdint>

static auto build_fuzz_router() -> httplib23::Router {
    httplib23::Router r;
    auto noop = [](const httplib23::Request&, httplib23::Response&) noexcept {};
    r.add_route(httplib23::Method::GET, "/").handler = noop;
    r.add_route(httplib23::Method::GET, "/ping").handler = noop;
    r.add_route(httplib23::Method::GET, "/api/v1").handler = noop;
    r.add_route(httplib23::Method::GET, "/api/v1/users").handler = noop;
    r.add_route(httplib23::Method::GET, "/api/v1/users/me").handler = noop;
    r.add_route(httplib23::Method::GET, "/api/v1/users/{id}").handler = noop;
    r.add_route(httplib23::Method::GET, "/api/v1/users/{id}/profile").handler = noop;
    r.add_route(httplib23::Method::POST, "/api/v1/posts").handler = noop;
    r.add_route(httplib23::Method::GET, "/files/:name").handler = noop;
    return r;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    static const httplib23::Router router = build_fuzz_router();
    if (!data || size == 0) return 0;

    const auto method = static_cast<httplib23::Method>(data[0] % 7u);
    const httplib23::string_view path(reinterpret_cast<const char*>(data + 1), size - 1);

    httplib23::HandlerFunc handler;
    httplib23::ParamView params[16]{};
    std::size_t count = 0;
    const bool matched = router.match_views(method, path, handler, params, 16, count, true);
    (void)matched;
    return 0;
}
