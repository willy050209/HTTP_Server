// filepath: src/test_runner.cpp
#include "../include/httplib23.hpp"
#include <iostream>
#ifdef NDEBUG
    #undef NDEBUG
#endif
#include <cassert>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <stdexcept>

#if defined(HTTPLIB23_CPP23) && __has_include(<print>) && defined(__cpp_lib_print)
    #include <print>
#elif defined(HTTPLIB23_CPP20) && __has_include(<format>) && defined(__cpp_lib_format)
    #include <format>
    namespace std {
        template <typename... Args>
        inline void println(std::format_string<Args...> fmt, Args&&... args) {
            std::cout << std::format(fmt, std::forward<Args>(args)...) << '\n';
        }
        template <typename... Args>
        inline void println(std::FILE* stream, std::format_string<Args...> fmt, Args&&... args) {
            std::string s = std::format(fmt, std::forward<Args>(args)...) + '\n';
            std::fputs(s.c_str(), stream);
        }
        template <typename... Args>
        inline void print(std::format_string<Args...> fmt, Args&&... args) {
            std::cout << std::format(fmt, std::forward<Args>(args)...);
        }
    }
#else
    namespace std {
        template <typename... Args>
        inline void println(const char* fmt, Args&&... args) {
            std::cout << httplib23::compat::format(fmt, std::forward<Args>(args)...) << '\n';
        }
        template <typename... Args>
        inline void println(std::FILE* stream, const char* fmt, Args&&... args) {
            std::string s = httplib23::compat::format(fmt, std::forward<Args>(args)...) + '\n';
            std::fputs(s.c_str(), stream);
        }
        template <typename... Args>
        inline void print(const char* fmt, Args&&... args) {
            std::cout << httplib23::compat::format(fmt, std::forward<Args>(args)...);
        }
    }
#endif

void assert_get_status_with_retries(httplib23::Client& client, const char* path, int expected_status) {
    constexpr int32_t MAX_RETRIES = 10;
    for (int32_t attempt = 0; attempt < MAX_RETRIES; ++attempt) {
        const auto res = client.Get(path);
        if (res.has_value() && res->status == expected_status) {
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    assert(false);
}

/// <summary>
/// 測試 1: Utility 工具函式測試
/// </summary>
void test_utilities() {
    std::println("[TEST] Running Utility Tests...");

    // URL Encoding / Decoding
    const std::string original = "Hello World! @ 2026 #C++23";
    const std::string encoded = httplib23::detail::url_encode(original);
    const std::string decoded = httplib23::detail::url_decode(encoded);
    assert(decoded == original);

    // Query String Parsing
    const auto params = httplib23::detail::parse_query_string("name=John%20Doe&age=30&city=Taipei");
    assert(params.at("name") == "John Doe");
    assert(params.at("age") == "30");
    assert(params.at("city") == "Taipei");

    // JSON Escaping
    const std::string raw_json = "Line 1\nLine 2 \"Quote\" \t Tab";
    const std::string escaped = httplib23::detail::escape_json(raw_json);
    assert(escaped.find("\\n") != std::string::npos);
    assert(escaped.find("\\\"") != std::string::npos);

    std::println("  -> Utility tests passed!");
}

/// <summary>
/// 測試: 非同步 Producer-Consumer Logger 功能測試
/// </summary>
void test_logger() {
    std::println("[TEST] Running Asynchronous Logger Tests...");

    std::vector<std::string> received_logs;
    std::mutex log_mutex;

    httplib23::Logger::instance().set_sink([&received_logs, &log_mutex](httplib23::LogLevel level, httplib23::string_view msg) {
        std::lock_guard<std::mutex> lock(log_mutex);
        received_logs.push_back(httplib23::compat::format("[{}] {}", httplib23::level_to_string(level), msg));
    });

    httplib23::Logger::instance().set_level(httplib23::LogLevel::INFO);

    // DEBUG 訊息應被過濾 (zero overhead)
    httplib23::log_debug("This debug message should be filtered {}", 123);
    
    // INFO, WARN, ERROR 訊息應正常記錄
    httplib23::log_info("Hello Async Logger {}", 42);
    httplib23::log_warn("Warning event {}", "TestWarn");
    httplib23::log_error("Error event code {}", 500);

    // 確定性 flush 雙緩衝批次佇列
    httplib23::Logger::instance().flush();

    {
        std::lock_guard<std::mutex> lock(log_mutex);
        assert(received_logs.size() == 3);
        assert(received_logs[0].find("Hello Async Logger 42") != std::string::npos);
        assert(received_logs[1].find("Warning event TestWarn") != std::string::npos);
        assert(received_logs[2].find("Error event code 500") != std::string::npos);
        assert(received_logs[0].find("test_runner.cpp") != std::string::npos); // std::source_location
    }

    // 測試 LogLevel::OFF
    httplib23::Logger::instance().set_level(httplib23::LogLevel::OFF);
    httplib23::log_error("This error message should be completely ignored when OFF");
    httplib23::Logger::instance().flush();

    {
        std::lock_guard<std::mutex> lock(log_mutex);
        assert(received_logs.size() == 3);
    }

    // 測試高頻批次寫入與 timestamp 快取
    httplib23::Logger::instance().set_level(httplib23::LogLevel::INFO);
    for (std::int32_t i = 0; i < 500; ++i) {
        httplib23::log_info("Batch log {}", i);
    }
    httplib23::Logger::instance().flush();
    {
        std::lock_guard<std::mutex> lock(log_mutex);
        assert(received_logs.size() == 503);
    }

    // 恢復預設 Sink 與 INFO 層級
    httplib23::Logger::instance().set_sink(nullptr);
    httplib23::Logger::instance().set_level(httplib23::LogLevel::INFO);

    std::println("  -> Asynchronous Logger tests passed!");
}

/// <summary>
/// 測試 2: Router 路由配對測試 (包含動態參數與靜態路徑)
/// </summary>
void test_router_matching() {
    std::println("[TEST] Running Router Matching Tests...");

    httplib23::Router router;
    
    router.add_route(httplib23::Method::GET, "/users/{id}", "Get User By ID").handler = [](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("User Endpoint");
    };

    router.add_route(httplib23::Method::POST, "/api/v1/posts", "Create Post").handler = [](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("Post Created");
    };

    httplib23::HandlerFunc handler;
    std::unordered_map<std::string, std::string> params;

    // Test Dynamic Route Match
    const bool match1 = router.match(httplib23::Method::GET, "/users/123", handler, params);
    assert(match1 == true);
    assert(params["id"] == "123");

    // Test Exact Match
    params.clear();
    const bool match2 = router.match(httplib23::Method::POST, "/api/v1/posts", handler, params);
    assert(match2 == true);
    assert(params.empty());

    // Test Mismatch Route
    const bool match3 = router.match(httplib23::Method::GET, "/nonexistent", handler, params);
    assert(match3 == false);

    // Test Radix Tree prefix splitting, static-over-param priority, backtracking, and :param syntax
    router.add_route(httplib23::Method::GET, "/", "Root").handler = [](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("root");
    };
    router.add_route(httplib23::Method::GET, "/users/me", "Current User").handler = [](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("me");
    };
    router.add_route(httplib23::Method::GET, "/users/{id}/profile", "User Profile").handler = [](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("profile");
    };
    router.add_route(httplib23::Method::GET, "/api/v1/users", "List Users").handler = [](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("list_users");
    };
    router.add_route(httplib23::Method::GET, "/api/v1", "API v1").handler = [](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("api_v1");
    };
    router.add_route(httplib23::Method::GET, "/files/:name", "Get File").handler = [](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("file");
    };

    // Root match
    params.clear();
    assert(router.match(httplib23::Method::GET, "/", handler, params) == true);
    assert(params.empty());

    // Static /users/me wins over /users/{id}
    httplib23::Response tmp_res;
    httplib23::Request tmp_req;
    params.clear();
    assert(router.match(httplib23::Method::GET, "/users/me", handler, params) == true);
    assert(params.empty());
    handler(tmp_req, tmp_res);
    assert(tmp_res.body == "me");

    // Backtracking: /users/me/profile fails under static /users/me and backtracks to /users/{id}/profile
    params.clear();
    assert(router.match(httplib23::Method::GET, "/users/me/profile", handler, params) == true);
    assert(params["id"] == "me");

    // Prefix split: /api/v1 and /api/v1/users both match
    params.clear();
    assert(router.match(httplib23::Method::GET, "/api/v1", handler, params) == true);
    params.clear();
    assert(router.match(httplib23::Method::GET, "/api/v1/users", handler, params) == true);

    // Zero-alloc match_views with :param
    httplib23::ParamView pviews[4]{};
    std::size_t pcount = 0;
    assert(router.match_views(httplib23::Method::GET, "/files/report.pdf", handler, pviews, 4, pcount) == true);
    assert(pcount == 1);
    assert(pviews[0].name == "name");
    assert(pviews[0].value == "report.pdf");

    // Transparent header lookup & MIME helper
    tmp_req.headers["Content-Type"] = "application/json";
    const auto hv = tmp_req.get_header_view("content-type");
    assert(hv.has_value() && *hv == "application/json");
    assert(httplib23::get_mime_type("index.html") == "text/html; charset=utf-8");
    assert(httplib23::get_mime_type("data.wasm") == "application/wasm");

    std::println("  -> Router matching tests passed!");
}

/// <summary>
/// 測試 3: Client URL 解析與例外捕捉測試
/// </summary>
void test_client_url_parsing_and_exceptions() {
    std::println("[TEST] Running Client URL Parsing & Exception Tests...");

    // Test Client URL Host / Port / Path extraction
    httplib23::Client client1("http://localhost:8080/api/v1");
    httplib23::Client client2("http://localhost/");
    httplib23::Client client3("http://127.0.0.1:9090");

    // CRLF Injection Validation
    httplib23::Response res;
    bool caught_crlf = false;
    try {
        res.set_header("X-Custom\r\nHeader", "value");
    } catch (const std::invalid_argument&) {
        caught_crlf = true;
    }
    assert(caught_crlf == true);

    // Invalid Route Pattern Validation
    httplib23::Router router;
    bool caught_invalid_pattern = false;
    try {
        router.add_route(httplib23::Method::GET, "invalid_pattern");
    } catch (const std::invalid_argument&) {
        caught_invalid_pattern = true;
    }
    assert(caught_invalid_pattern == true);

    std::println("  -> Client URL Parsing & Exception tests passed!");
}

/// <summary>
/// 測試 4: OpenAPI 3.0 與 Scalar HTML 產生器測試
/// </summary>
void test_openapi_generator() {
    std::println("[TEST] Running OpenAPI Generator Tests...");

    httplib23::Router router;
    auto& entry = router.add_route(httplib23::Method::GET, "/items/{item_id}", "Get Item");
    entry.meta.tags.push_back("Inventory");

    httplib23::ParameterMeta param;
    param.name = "item_id";
    param.in_type = "path";
    param.required = true;
    param.description = "Item ID";
    param.data_type = "integer";
    entry.meta.parameters.push_back(param);

    httplib23::ResponseMeta resp;
    resp.status_code = 200;
    resp.description = "Item found";
    entry.meta.responses.push_back(resp);

    const auto routes = router.get_routes();
    const std::string openapi_json = httplib23::OpenApiGenerator::generate_spec(routes, "Test API", "2.0.0");
    assert(openapi_json.find("openapi") != std::string::npos);
    assert(openapi_json.find("3.0.3") != std::string::npos);
    assert(openapi_json.find("Inventory") != std::string::npos);
    assert(openapi_json.find("item_id") != std::string::npos);

    // Verify JSON brace balance and no accidental double-brace artifacts outside string literals
    int brace_count = 0;
    int bracket_count = 0;
    bool in_string = false;
    bool escaped = false;
    for (size_t i = 0; i < openapi_json.size(); ++i) {
        char c = openapi_json[i];
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_string = false;
            }
        } else {
            if (c == '"') {
                in_string = true;
            } else if (c == '{') {
                brace_count++;
                if (i + 1 < openapi_json.size() && openapi_json[i + 1] == '{') {
                    assert(false && "Found illegal double brace '{{' outside string in OpenAPI JSON!");
                }
            } else if (c == '}') {
                brace_count--;
                if (i + 1 < openapi_json.size() && openapi_json[i + 1] == '}') {
                    assert(false && "Found illegal double brace '}}' outside string in OpenAPI JSON!");
                }
            } else if (c == '[') {
                bracket_count++;
            } else if (c == ']') {
                bracket_count--;
            }
        }
    }
    assert(brace_count == 0 && "OpenAPI JSON braces are not balanced!");
    assert(bracket_count == 0 && "OpenAPI JSON brackets are not balanced!");

    // 測試 FluentRoute::body 與 RequestBodyMeta
    auto& post_entry = router.add_route(httplib23::Method::POST, "/items", "Create Item");
    httplib23::FluentRoute fluent_post(post_entry.meta, post_entry.handler);
    fluent_post.tag("Inventory")
               .summary("Create Item")
               .description("Create a new item in the catalog")
               .body("Item creation payload", "{\"name\": \"Gadget\", \"price\": 99.9}", "{\"type\": \"object\", \"properties\": {\"name\": {\"type\": \"string\"}, \"price\": {\"type\": \"number\"}}}", true)
               .response(201, "Item created");

    assert(post_entry.meta.request_body.has_value());
    assert(post_entry.meta.request_body->description == "Item creation payload");
    assert(post_entry.meta.request_body->example_json == "{\"name\": \"Gadget\", \"price\": 99.9}");
    assert(post_entry.meta.request_body->required == true);

    // 測試預設 schema 與無 example 之 RequestBody (required = false)
    auto& put_entry = router.add_route(httplib23::Method::PUT, "/items/{item_id}", "Update Item");
    httplib23::FluentRoute fluent_put(put_entry.meta, put_entry.handler);
    fluent_put.body("Update item payload", "", "", false);

    assert(put_entry.meta.request_body.has_value());
    assert(put_entry.meta.request_body->required == false);
    assert(put_entry.meta.request_body->schema_json.empty());
    assert(put_entry.meta.request_body->example_json.empty());

    // 測試 Server::Post 鏈式呼叫 .body()
    {
        httplib23::Server server_fluent;
        server_fluent.Post("/api/v1/products", "Create product")
            .body("Product payload", "{\"sku\": \"ABC\"}", "{\"type\": \"object\"}", true)
            .handle([](const httplib23::Request&, httplib23::Response& res) {
                res.status = 201;
            });
    }

    const auto routes_with_body = router.get_routes();
    const std::string openapi_with_body = httplib23::OpenApiGenerator::generate_spec(routes_with_body, "Extended API", "2.1.0");

    assert(openapi_with_body.find("\"requestBody\"") != std::string::npos);
    assert(openapi_with_body.find("Item creation payload") != std::string::npos);
    assert(openapi_with_body.find("\"example\": {\"name\": \"Gadget\"") != std::string::npos);
    assert(openapi_with_body.find("\"properties\"") != std::string::npos);
    assert(openapi_with_body.find("Update item payload") != std::string::npos);
    assert(openapi_with_body.find("\"required\": false") != std::string::npos);
    assert(openapi_with_body.find("\"type\": \"object\"") != std::string::npos);

    // 驗證擴充後的 OpenAPI JSON 括號平衡無雙大括號
    int brace_count2 = 0;
    int bracket_count2 = 0;
    bool in_string2 = false;
    bool escaped2 = false;
    for (size_t i = 0; i < openapi_with_body.size(); ++i) {
        char c = openapi_with_body[i];
        if (in_string2) {
            if (escaped2) {
                escaped2 = false;
            } else if (c == '\\') {
                escaped2 = true;
            } else if (c == '"') {
                in_string2 = false;
            }
        } else {
            if (c == '"') {
                in_string2 = true;
            } else if (c == '{') {
                brace_count2++;
            } else if (c == '}') {
                brace_count2--;
            } else if (c == '[') {
                bracket_count2++;
            } else if (c == ']') {
                bracket_count2--;
            }
        }
    }
    assert(brace_count2 == 0 && "OpenAPI JSON with requestBody braces are not balanced!");
    assert(bracket_count2 == 0 && "OpenAPI JSON with requestBody brackets are not balanced!");

    const std::string scalar_html = httplib23::ScalarDocGenerator::generate_html("/openapi.json");
    assert(scalar_html.find("<script id=\"api-reference\"") != std::string::npos);

    std::println("  -> OpenAPI Generator tests passed!");
}

/// <summary>
/// 測試 5: Server / Client 完整整合、例外捕捉與高併發壓力測試
/// </summary>
void test_server_client_integration() {
    std::println("[TEST] Running Server/Client Integration, Exception & High-Concurrency Tests...");

    httplib23::Server server;

    // 1. GET /ping
    server.Get("/ping", "Ping Check")
        .tag("Health")
        .handle([](const httplib23::Request&, httplib23::Response& res) noexcept {
            res.set_content("pong", "text/plain");
        });

    // 2. GET /users/{id}
    server.Get("/users/{id}", "Get User")
        .tag("Users")
        .handle([](const httplib23::Request& req, httplib23::Response& res) noexcept {
            const auto id_opt = req.get_path_param("id");
            const std::string id = id_opt.has_value() ? id_opt.value() : "0";
            res.set_json(httplib23::compat::format("{{\"id\":{},\"name\":\"User_{}\"}}", id, id));
        });

    // 3. POST /echo
    server.Post("/echo", "Echo Request Body")
        .tag("Test")
        .handle([](const httplib23::Request& req, httplib23::Response& res) noexcept {
            res.set_json(httplib23::compat::format("{{\"echo\":\"{}\"}}", req.body));
        });

    // 4. GET /throw (測試 Route Handler 拋出未捕獲例外)
    server.Get("/throw", "Throw Exception Test")
        .tag("Test")
        .handle([](const httplib23::Request&, httplib23::Response&) {
            throw std::runtime_error("Simulated Uncaught Exception in Route Handler");
        });

    const uint16_t port = 18080;
    const bool started = server.listen("127.0.0.1", port);
    assert(started == true);
    std::println("  -> Server started on port {}", port);

    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    // 使用帶有完整 URL 的 Client 初始化
    httplib23::Client client("http://127.0.0.1:18080/api/v1");

    // 1. Test GET /ping
    const auto res_ping = client.Get("/ping");
    assert(res_ping.has_value());
    assert(res_ping->status == 200);
    assert(res_ping->body == "pong");

    // 2. Test GET /users/42
    const auto res_user = client.Get("/users/42");
    assert(res_user.has_value());
    assert(res_user->status == 200);
    assert(res_user->body.find("\"id\":42") != std::string::npos);

    // 3. Test POST /echo
    const auto res_echo = client.Post("/echo", "Hello C++23");
    assert(res_echo.has_value());
    assert(res_echo->status == 200);
    assert(res_echo->body.find("Hello C++23") != std::string::npos);

    // 4. Test Route Handler Uncaught Exception -> Expect 500 Internal Server Error
    const auto res_throw = client.Get("/throw");
    assert(res_throw.has_value());
    assert(res_throw->status == 500);
    assert(res_throw->body.find("Simulated Uncaught Exception") != std::string::npos);
    std::println("  -> Route Handler uncaught exception caught safely with status 500!");

    // 5. Test OpenAPI Spec Endpoint /openapi.json
    const auto res_openapi = client.Get("/openapi.json");
    assert(res_openapi.has_value());
    assert(res_openapi->status == 200);
    assert(res_openapi->body.find("openapi") != std::string::npos);

    // 6. Test Swagger UI Endpoint /docs (Default path)
    const auto res_swagger = client.Get("/docs");
    assert(res_swagger.has_value());
    assert(res_swagger->status == 200);
    assert(res_swagger->body.find("swagger-ui") != std::string::npos);

    // 7. Test Scalar UI Endpoint /scalar (Default path)
    const auto res_scalar = client.Get("/scalar");
    assert(res_scalar.has_value());
    assert(res_scalar->status == 200);
    assert(res_scalar->body.find("api-reference") != std::string::npos);

    // 7. High Concurrency Stress Test: 30 Threads x 10 requests = 300 requests
    std::println("  -> Starting High Concurrency Stress Test (30 threads x 10 requests = 300 requests)...");
    constexpr int32_t NUM_THREADS = 30;
    constexpr int32_t REQS_PER_THREAD = 10;
    constexpr int32_t MAX_RETRIES_PER_REQUEST = 3;
    std::atomic<int32_t> success_count{0};

    std::vector<std::thread> workers;
    for (int32_t t = 0; t < NUM_THREADS; ++t) {
        workers.emplace_back([port, &success_count, REQS_PER_THREAD, MAX_RETRIES_PER_REQUEST]() {
            httplib23::Client thread_client("127.0.0.1", port);
            for (int32_t r = 0; r < REQS_PER_THREAD; ++r) {
                bool request_succeeded = false;
                for (int32_t attempt = 0; attempt < MAX_RETRIES_PER_REQUEST; ++attempt) {
                    const auto res = thread_client.Get("/ping");
                    if (res.has_value() && res->status == 200 && res->body == "pong") {
                        request_succeeded = true;
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                if (request_succeeded) {
                    ++success_count;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }

    for (auto& w : workers) {
        if (w.joinable()) w.join();
    }

    if (success_count != NUM_THREADS * REQS_PER_THREAD) {
        std::println(stderr, "  [FAIL] success_count: {} != expected: {}", success_count.load(), NUM_THREADS * REQS_PER_THREAD);
    }
    assert(success_count == NUM_THREADS * REQS_PER_THREAD);
    std::println("  -> High Concurrency Stress Test passed! All {} requests succeeded!", success_count.load());

    server.stop();
    std::println("  -> Server stopped gracefully.");
}

/// <summary>
/// 測試 6: API 文件啟用/停用與自訂路徑測試 (Swagger UI / Scalar UI / OpenAPI Spec)
/// </summary>
void test_doc_configuration() {
    std::println("[TEST] Running API Documentation Configuration Tests...");

    // 1. 測試關閉 API 文件功能 (enable_docs(false))
    {
        httplib23::Server server;
        server.enable_docs(false);
        server.Get("/ping").handle([](const httplib23::Request&, httplib23::Response& res) {
            res.set_content("pong");
        });

        const uint16_t port = 18081;
        assert(server.listen("127.0.0.1", port) == true);

        httplib23::Client client("127.0.0.1", port);
        assert_get_status_with_retries(client, "/ping", 200);
        assert_get_status_with_retries(client, "/docs", 404);
        assert_get_status_with_retries(client, "/scalar", 404);
        assert_get_status_with_retries(client, "/openapi.json", 404);

        server.stop();
    }

    // 2. 測試自訂路徑 (set_doc_options)
    {
        httplib23::Server server;
        httplib23::DocOptions opts;
        opts.enabled = true;
        opts.openapi_path = "/custom-spec.json";
        opts.swagger_path = "/custom-swagger";
        opts.scalar_path = "/custom-scalar";
        opts.title = "Custom Title API";
        opts.version = "3.0.0";
        server.set_doc_options(opts);

        const uint16_t port = 18082;
        assert(server.listen("127.0.0.1", port) == true);

        httplib23::Client client("127.0.0.1", port);

        const auto res_swagger = client.Get("/custom-swagger");
        assert(res_swagger.has_value() && res_swagger->status == 200);
        assert(res_swagger->body.find("swagger-ui") != std::string::npos);

        const auto res_scalar = client.Get("/custom-scalar");
        assert(res_scalar.has_value() && res_scalar->status == 200);
        assert(res_scalar->body.find("api-reference") != std::string::npos);

        const auto res_spec = client.Get("/custom-spec.json");
        assert(res_spec.has_value() && res_spec->status == 200);
        assert(res_spec->body.find("Custom Title API") != std::string::npos);

        server.stop();
    }

    // 3. 測試單獨開啟/關閉 Swagger UI 或 Scalar UI
    {
        httplib23::Server server1;
        server1.enable_swagger(true).enable_scalar(false);
        const uint16_t port1 = 18083;
        assert(server1.listen("127.0.0.1", port1) == true);

        httplib23::Client client1("127.0.0.1", port1);
        assert_get_status_with_retries(client1, "/docs", 200);     // Swagger UI 啟用
        assert_get_status_with_retries(client1, "/scalar", 404);   // Scalar UI 關閉
        assert_get_status_with_retries(client1, "/openapi.json", 200);
        server1.stop();

        httplib23::Server server2;
        server2.enable_swagger(false).enable_scalar(true);
        const uint16_t port2 = 18084;
        assert(server2.listen("127.0.0.1", port2) == true);

        httplib23::Client client2("127.0.0.1", port2);
        assert_get_status_with_retries(client2, "/docs", 404);     // Swagger UI 關閉
        assert_get_status_with_retries(client2, "/scalar", 200);   // Scalar UI 啟用
        assert_get_status_with_retries(client2, "/openapi.json", 200);
        server2.stop();
    }

    std::println("  -> API Documentation configuration tests passed!");
}

/// <summary>
/// P0 穩定性測試: 大回應完整傳輸 (>2.5MB)、HTTP/1.1 Pipelining 與快速斷線生命週期壓力測試。
/// </summary>
void test_p0_iocp_stability() {
    std::println("[TEST] Running P0 Stability Tests (Large Payload, Pipelining, Rapid Disconnect)...");

    httplib23::Server server;
    server.enable_docs(false);

    const std::size_t LARGE_SIZE = 2u * 1024u * 1024u + 512u * 1024u; // 2.5 MB
    std::string expected_large(LARGE_SIZE, 'A');
    for (std::size_t i = 0; i < LARGE_SIZE; i += 1024) {
        expected_large[i] = static_cast<char>('A' + ((i / 1024) % 26));
    }

    server.Get("/large").handle([&expected_large](const httplib23::Request&, httplib23::Response& res) {
        res.set_content(expected_large, "application/octet-stream");
    });

    server.Get("/pipe/{id}").handle([](const httplib23::Request& req, httplib23::Response& res) {
        const auto id_opt = req.get_path_param("id");
        res.set_content(id_opt.has_value() ? *id_opt : "?", "text/plain");
    });

    const std::uint16_t port = 18085;
    assert(server.listen("127.0.0.1", port) == true);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // 1. Large >2.5 MB response integrity test
    {
        httplib23::Client client("127.0.0.1", port);
        const auto res = client.Get("/large");
        assert(res.has_value());
        assert(res->status == 200);
        assert(res->body.size() == LARGE_SIZE);
        assert(res->body == expected_large);
        std::println("  -> Large payload (2.5 MB) transferred intact!");
    }

    // 2. HTTP/1.1 Pipelining test (10 requests in one TCP send)
    {
        const socket_t sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        assert(sock != invalid_socket);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        assert(::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != socket_error_val);

        std::string batch;
        for (std::int32_t i = 0; i < 10; ++i) {
            batch += "GET /pipe/" + std::to_string(i) + " HTTP/1.1\r\nHost: 127.0.0.1\r\n";
            batch += (i == 9) ? "Connection: close\r\n\r\n" : "Connection: keep-alive\r\n\r\n";
        }
        std::size_t sent_total = 0;
        while (sent_total < batch.size()) {
            const ssize_t n = ::send(sock, batch.data() + sent_total, static_cast<int>(batch.size() - sent_total), 0);
            assert(n > 0);
            sent_total += static_cast<std::size_t>(n);
        }

        std::string raw;
        char buf[4096];
        while (true) {
            const ssize_t n = ::recv(sock, buf, static_cast<int>(sizeof(buf)), 0);
            if (n <= 0) break;
            raw.append(buf, static_cast<std::size_t>(n));
        }
        close_socket(sock);

        std::size_t pos = 0;
        for (std::int32_t i = 0; i < 10; ++i) {
            const std::size_t hdr_end = raw.find("\r\n\r\n", pos);
            assert(hdr_end != std::string::npos);
            const std::string expected_body = std::to_string(i);
            const std::size_t body_start = hdr_end + 4;
            assert(body_start + expected_body.size() <= raw.size());
            assert(raw.substr(body_start, expected_body.size()) == expected_body);
            pos = body_start + expected_body.size();
        }
        std::println("  -> HTTP/1.1 Pipelining (10 back-to-back requests) passed!");
    }

    // 3. Rapid connect/disconnect churn stress test (lifetime / CancelIoEx)
    {
        std::vector<std::thread> churn;
        for (std::int32_t t = 0; t < 16; ++t) {
            churn.emplace_back([port]() {
                for (std::int32_t i = 0; i < 15; ++i) {
                    const socket_t sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
                    if (sock == invalid_socket) continue;
                    sockaddr_in addr{};
                    addr.sin_family = AF_INET;
                    addr.sin_port = htons(port);
                    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
                    if (::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != socket_error_val) {
                        const char req[] = "GET /large HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
                        ::send(sock, req, static_cast<int>(sizeof(req) - 1), 0);
                    }
                    close_socket(sock);
                }
            });
        }
        for (auto& th : churn) {
            if (th.joinable()) th.join();
        }
        std::println("  -> Rapid connect/disconnect churn stress test passed!");
    }

    server.stop();
}

static auto raw_http_exchange(const std::uint16_t port, const std::string& raw_req) -> std::string {
    const socket_t sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == invalid_socket) return "";
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == socket_error_val) {
        close_socket(sock);
        return "";
    }
    ::send(sock, raw_req.data(), static_cast<int>(raw_req.size()), 0);
    std::string resp;
    char buf[4096];
    while (true) {
        const ssize_t n = ::recv(sock, buf, static_cast<int>(sizeof(buf)), 0);
        if (n <= 0) break;
        resp.append(buf, static_cast<std::size_t>(n));
    }
    close_socket(sock);
    return resp;
}

/// <summary>
/// 安全性與生產韌性測試: CL+TE 防護、上限、503 背壓、優雅排空、XSS 跳脫與 JSON 驗證。
/// </summary>
void test_security_and_resilience() {
    std::println("[TEST] Running Security & Production Resilience Tests...");

    // 1. JSON syntax validator unit tests
    assert(httplib23::detail::validate_json_syntax(R"({"a":1,"b":[true,false,null,"hi\n"]})") == true);
    assert(httplib23::detail::validate_json_syntax(R"({"bad": })") == false);
    assert(httplib23::detail::validate_json_syntax(R"({unquoted: 1})") == false);
    assert(httplib23::detail::validate_json_syntax(R"("trailing" garbage)") == false);

    // 2. OpenAPI invalid schema/example resilience & Swagger/Scalar XSS escaping
    {
        httplib23::Router router;
        auto& e = router.add_route(httplib23::Method::POST, "/safe", "Safe");
        httplib23::FluentRoute(e.meta, e.handler).body("desc", "{broken", "{invalid_schema", true);
        const std::string spec = httplib23::OpenApiGenerator::generate_spec(router.get_routes(), "Sec", "1.0");
        assert(httplib23::detail::validate_json_syntax(spec) == true);
        assert(spec.find("\"type\": \"object\"") != std::string::npos);

        const std::string xss_title = "<script>alert('xss')</script>";
        const std::string xss_url = "/openapi.json\"<script>";
        const std::string sw = httplib23::SwaggerDocGenerator::generate_html(xss_url, xss_title);
        const std::string sc = httplib23::ScalarDocGenerator::generate_html(xss_url, xss_title);
        assert(sw.find("<script>alert") == std::string::npos);
        assert(sw.find("&lt;script&gt;") != std::string::npos);
        assert(sw.find("\\u003cscript\\u003e") != std::string::npos);
        assert(sc.find("<script>alert") == std::string::npos);
        assert(sc.find("&lt;script&gt;") != std::string::npos);
    }

    // 3. Protocol attack defenses (CL+TE smuggling, conflicting CL, URI > limit, headers > limit)
    {
        httplib23::Server server;
        server.enable_docs(false);
        httplib23::ServerLimits limits;
        limits.max_uri_length = 64;
        limits.max_header_count = 5;
        server.set_limits(limits);
        server.Get("/ok").handle([](const httplib23::Request&, httplib23::Response& res) {
            res.set_content("ok");
        });
        server.Get("/slow").handle([](const httplib23::Request&, httplib23::Response& res) {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            res.set_content("drained");
        });

        const std::uint16_t port = 18086;
        assert(server.listen("127.0.0.1", port) == true);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));

        // CL + TE smuggling -> 400
        const std::string r_smug = raw_http_exchange(port,
            "POST /ok HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\nhello");
        assert(r_smug.find("400 Bad Request") != std::string::npos);

        // Conflicting Content-Length -> 400
        const std::string r_dup_cl = raw_http_exchange(port,
            "POST /ok HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 3\r\nContent-Length: 7\r\nConnection: close\r\n\r\nabc");
        assert(r_dup_cl.find("400 Bad Request") != std::string::npos);

        // Invalid non-numeric Content-Length -> 400
        const std::string r_bad_cl = raw_http_exchange(port,
            "POST /ok HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 12abc\r\nConnection: close\r\n\r\n");
        assert(r_bad_cl.find("400 Bad Request") != std::string::npos);

        // URI > 64 -> 414
        const std::string long_uri(100, 'a');
        const std::string r_uri = raw_http_exchange(port,
            "GET /" + long_uri + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
        assert(r_uri.find("414 URI Too Long") != std::string::npos);

        // Header count > 5 -> 431
        const std::string r_hdrs = raw_http_exchange(port,
            "GET /ok HTTP/1.1\r\nHost: 127.0.0.1\r\nX-1: 1\r\nX-2: 2\r\nX-3: 3\r\nX-4: 4\r\nX-5: 5\r\nConnection: close\r\n\r\n");
        assert(r_hdrs.find("431 Request Header Fields Too Large") != std::string::npos);

        // Graceful drain: start slow request, call stop(2000ms), verify response is "drained"
        std::string slow_resp;
        std::thread client_th([port, &slow_resp]() {
            slow_resp = raw_http_exchange(port,
                "GET /slow HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
        server.stop(std::chrono::milliseconds(2000));
        client_th.join();
        assert(slow_resp.find("200 OK") != std::string::npos);
        assert(slow_resp.find("drained") != std::string::npos);
    }

    // 4. max_connections backpressure -> 503 Service Unavailable
    {
        httplib23::Server server;
        server.enable_docs(false);
        server.set_max_connections(1);
        server.Get("/ok").handle([](const httplib23::Request&, httplib23::Response& res) {
            res.set_content("ok");
        });

        const std::uint16_t port = 18087;
        assert(server.listen("127.0.0.1", port) == true);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));

        // Hold 1 idle keep-alive socket open
        const socket_t held = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        assert(held != invalid_socket);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        assert(::connect(held, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != socket_error_val);
        // Send one keep-alive request on held socket so server registration is deterministically complete.
        const char ka_req[] = "GET /ok HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: keep-alive\r\n\r\n";
        ::send(held, ka_req, static_cast<int>(sizeof(ka_req) - 1), 0);
        char ka_buf[256]{};
        const ssize_t ka_n = ::recv(held, ka_buf, static_cast<int>(sizeof(ka_buf) - 1), 0);
        assert(ka_n > 0);
        assert(std::string(ka_buf, static_cast<std::size_t>(ka_n)).find("200 OK") != std::string::npos);

        const std::string r_503 = raw_http_exchange(port,
            "GET /ok HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
        assert(r_503.find("503 Service Unavailable") != std::string::npos);

        close_socket(held);
        server.stop();
    }

    std::println("  -> Security & Production Resilience tests passed!");
}

/// <summary>
/// P2 Part 1 測試: Chunked 編碼、Expect: 100-continue、HEAD、Range (206/416) 與 TransmitFile 零拷貝。
/// </summary>
void test_http11_semantics() {
    std::println("[TEST] Running HTTP/1.1 Semantics & TransmitFile Tests...");

    // Create temporary test file for TransmitFile & Range tests
    const std::string tmp_path = "httplib23_range_test.bin";
    std::string file_data;
    file_data.reserve(4096);
    for (std::size_t i = 0; i < 4096; ++i) {
        file_data.push_back(static_cast<char>('0' + (i % 10)));
    }
    {
        std::ofstream ofs(tmp_path, std::ios::binary | std::ios::trunc);
        assert(ofs.is_open());
        ofs.write(file_data.data(), static_cast<std::streamsize>(file_data.size()));
    }

    httplib23::Server server;
    server.enable_docs(false);

    server.Post("/chunked").handle([](const httplib23::Request& req, httplib23::Response& res) {
        res.set_content(req.body, "text/plain");
    });

    server.Get("/hello").handle([](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("Hello World!", "text/plain");
    });

    server.Get("/file").handle([&tmp_path, &file_data](const httplib23::Request& req, httplib23::Response& res) {
        const std::uint64_t total = static_cast<std::uint64_t>(file_data.size());
        const auto range_opt = req.get_header_view("Range");
        if (range_opt.has_value()) {
            const auto br = httplib23::detail::parse_byte_range(*range_opt, total);
            if (br.status == httplib23::detail::ByteRange::Status::Unsatisfiable) {
                res.status = 416;
                res.set_header("Content-Range", "bytes */" + std::to_string(total));
                res.set_content("Range Not Satisfiable", "text/plain");
                return;
            }
            if (br.status == httplib23::detail::ByteRange::Status::Ok) {
                const std::uint64_t len = br.end - br.start + 1;
                res.status = 206;
                res.set_header("Content-Range", "bytes " + std::to_string(br.start) + "-" + std::to_string(br.end) + "/" + std::to_string(total));
                res.set_file(tmp_path, "application/octet-stream", br.start, len, total);
                return;
            }
        }
        res.set_file(tmp_path, "application/octet-stream", 0, total, total);
    });

    const std::uint16_t port = 18088;
    assert(server.listen("127.0.0.1", port) == true);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // 1. Chunked POST with chunk extension and trailer header
    {
        const std::string chunked_req =
            "POST /chunked HTTP/1.1\r\n"
            "Host: 127.0.0.1\r\n"
            "Transfer-Encoding: chunked\r\n"
            "Connection: close\r\n\r\n"
            "5;ext=1\r\nHello\r\n"
            "6\r\n World\r\n"
            "0\r\nX-Trailer: done\r\n\r\n";
        const std::string resp = raw_http_exchange(port, chunked_req);
        assert(resp.find("200 OK") != std::string::npos);
        assert(resp.find("Hello World") != std::string::npos);
    }

    // 2. Expect: 100-continue handshake
    {
        const socket_t sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        assert(sock != invalid_socket);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        assert(::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != socket_error_val);

        const char hdr[] =
            "POST /chunked HTTP/1.1\r\n"
            "Host: 127.0.0.1\r\n"
            "Content-Length: 4\r\n"
            "Expect: 100-continue\r\n"
            "Connection: close\r\n\r\n";
        ::send(sock, hdr, static_cast<int>(sizeof(hdr) - 1), 0);

        char cont_buf[128]{};
        const ssize_t n1 = ::recv(sock, cont_buf, static_cast<int>(sizeof(cont_buf) - 1), 0);
        assert(n1 > 0);
        assert(std::string(cont_buf, static_cast<std::size_t>(n1)).find("100 Continue") != std::string::npos);

        ::send(sock, "ping", 4, 0);
        std::string final_resp;
        char buf[1024];
        while (true) {
            const ssize_t n = ::recv(sock, buf, static_cast<int>(sizeof(buf)), 0);
            if (n <= 0) break;
            final_resp.append(buf, static_cast<std::size_t>(n));
        }
        close_socket(sock);
        assert(final_resp.find("200 OK") != std::string::npos);
        assert(final_resp.find("ping") != std::string::npos);
    }

    // 3. HEAD auto-skip body with GET fallback
    {
        const std::string resp = raw_http_exchange(port,
            "HEAD /hello HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
        const std::size_t sep = resp.find("\r\n\r\n");
        assert(sep != std::string::npos);
        const std::string hdrs = resp.substr(0, sep);
        const std::string body = resp.substr(sep + 4);
        assert(hdrs.find("200 OK") != std::string::npos);
        assert(hdrs.find("Content-Length: 12") != std::string::npos);
        assert(body.empty());
    }

    // 4. TransmitFile full download
    {
        const std::string resp = raw_http_exchange(port,
            "GET /file HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
        const std::size_t sep = resp.find("\r\n\r\n");
        assert(sep != std::string::npos);
        assert(resp.substr(0, sep).find("200 OK") != std::string::npos);
        assert(resp.substr(sep + 4) == file_data);
    }

    // 5. Range: bytes=10-29 -> 206 Partial Content
    {
        const std::string resp = raw_http_exchange(port,
            "GET /file HTTP/1.1\r\nHost: 127.0.0.1\r\nRange: bytes=10-29\r\nConnection: close\r\n\r\n");
        const std::size_t sep = resp.find("\r\n\r\n");
        assert(sep != std::string::npos);
        const std::string hdrs = resp.substr(0, sep);
        assert(hdrs.find("206 Partial Content") != std::string::npos);
        assert(hdrs.find("Content-Range: bytes 10-29/4096") != std::string::npos);
        assert(resp.substr(sep + 4) == file_data.substr(10, 20));
    }

    // 6. Range: bytes=99999- -> 416 Range Not Satisfiable
    {
        const std::string resp = raw_http_exchange(port,
            "GET /file HTTP/1.1\r\nHost: 127.0.0.1\r\nRange: bytes=99999-\r\nConnection: close\r\n\r\n");
        assert(resp.find("416 Range Not Satisfiable") != std::string::npos);
    }

    server.stop();
    std::remove(tmp_path.c_str());
    std::println("  -> HTTP/1.1 Semantics & TransmitFile tests passed!");
}

/// <summary>
/// P2 Part 2 測試: Client Keep-Alive 連線池重用、Chunked 解碼、逾時、非冪等不重試與 IPv6 雙棧。
/// </summary>
void test_client_pool_and_ipv6() {
    std::println("[TEST] Running Client Pool, Timeouts, Retry & IPv6 Dual-Stack Tests...");

    httplib23::Server server;
    server.enable_docs(false);
    std::atomic<std::int32_t> post_hits{0};

    server.Get("/ping").handle([](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("pong", "text/plain");
    });

    server.Get("/chunked-resp").handle([](const httplib23::Request&, httplib23::Response& res) {
        res.set_chunked(true);
        res.set_header("Content-Type", "text/plain");
        res.body = httplib23::detail::encode_chunk("Hello ") +
                   httplib23::detail::encode_chunk("Chunked!") +
                   "0\r\n\r\n";
    });

    server.Get("/slow").handle([](const httplib23::Request&, httplib23::Response& res) {
        std::this_thread::sleep_for(std::chrono::milliseconds(350));
        res.set_content("late", "text/plain");
    });

    server.Post("/once").handle([&post_hits](const httplib23::Request&, httplib23::Response& res) {
        post_hits.fetch_add(1, std::memory_order_relaxed);
        std::this_thread::sleep_for(std::chrono::milliseconds(350));
        res.set_content("done", "text/plain");
    });

    // Listen dual-stack on "::" (accepts both IPv4 127.0.0.1 and IPv6 [::1])
    const std::uint16_t port = 18089;
    const bool dual_ok = server.listen("::", port);
    if (dual_ok) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));

        // 1. Dual-stack IPv4 & IPv6 connectivity
        httplib23::Client c_v4("http://127.0.0.1:" + std::to_string(port));
        const auto rv4 = c_v4.Get("/ping");
        assert(rv4.has_value() && rv4->status == 200 && rv4->body == "pong");

        httplib23::Client c_v6("http://[::1]:" + std::to_string(port));
        const auto rv6 = c_v6.Get("/ping");
        assert(rv6.has_value() && rv6->status == 200 && rv6->body == "pong");

        // 2. Keep-Alive pool reuse
        for (std::int32_t i = 0; i < 4; ++i) {
            const auto rk = c_v4.Get("/ping");
            assert(rk.has_value() && rk->status == 200);
        }
        assert(c_v4.reused_connection_count() >= 4);

        // 3. Client chunked response decoding
        const auto rchk = c_v4.Get("/chunked-resp");
        assert(rchk.has_value() && rchk->status == 200 && rchk->body == "Hello Chunked!");

        // 4. Client HEAD helper
        const auto rhd = c_v4.Head("/ping");
        assert(rhd.has_value() && rhd->status == 200 && rhd->body.empty());

        // 5. Read timeout triggers error without hanging
        httplib23::Client c_to("127.0.0.1", port);
        c_to.set_read_timeout(std::chrono::milliseconds(80)).set_max_retries(0);
        const auto rto = c_to.Get("/slow");
        assert(!rto.has_value());

        // 6. Non-idempotent POST must NOT retry after send
        httplib23::Client c_post("127.0.0.1", port);
        c_post.set_read_timeout(std::chrono::milliseconds(80)).set_max_retries(3).set_retry_non_idempotent(false);
        const auto rp = c_post.Post("/once", "{}");
        assert(!rp.has_value());
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        assert(post_hits.load(std::memory_order_relaxed) == 1);

        server.stop();
        std::println("  -> Client Pool, Timeouts, Retry & IPv6 Dual-Stack tests passed!");
    } else {
        // Fallback if host has IPv6 disabled
        assert(server.listen("127.0.0.1", port) == true);
        httplib23::Client c_v4("127.0.0.1", port);
        for (std::int32_t i = 0; i < 5; ++i) {
            const auto rk = c_v4.Get("/ping");
            assert(rk.has_value() && rk->status == 200);
        }
        assert(c_v4.reused_connection_count() >= 4);
        const auto rchk = c_v4.Get("/chunked-resp");
        assert(rchk.has_value() && rchk->body == "Hello Chunked!");
        server.stop();
        std::println("  -> Client Pool & Chunked tests passed (IPv6 unavailable on host)!");
    }
}

static auto encode_masked_ws_frame(const httplib23::WsOpcode opcode, const httplib23::string_view payload) -> std::string {
    std::string out;
    out.push_back(static_cast<char>(0x80u | static_cast<std::uint8_t>(opcode)));
    const std::size_t len = payload.size();
    if (len <= 125u) {
        out.push_back(static_cast<char>(0x80u | static_cast<std::uint8_t>(len)));
    } else {
        out.push_back(static_cast<char>(0x80u | 126u));
        out.push_back(static_cast<char>((len >> 8u) & 0xFFu));
        out.push_back(static_cast<char>(len & 0xFFu));
    }
    const std::uint8_t mask[4]{0x12u, 0x34u, 0x56u, 0x78u};
    for (std::size_t i = 0; i < 4u; ++i) out.push_back(static_cast<char>(mask[i]));
    for (std::size_t i = 0; i < len; ++i) {
        out.push_back(static_cast<char>(static_cast<std::uint8_t>(payload[i]) ^ mask[i & 3u]));
    }
    return out;
}

/// <summary>
/// P2 Part 3 測試: SHA-1/RFC 6455、SSE 串流、WebSocket 完整交握/Ping-Pong/Close 與內建 Middleware。
/// </summary>
void test_streaming_and_middlewares() {
    std::println("[TEST] Running SSE, WebSocket (RFC 6455) & Middleware Tests...");

    // 1. Exact RFC 6455 Section 1.3 handshake vector
    assert(httplib23::detail::compute_websocket_accept("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");

    // Create temp static dir/file
    const std::string static_dir = "httplib23_static_test";
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    ::CreateDirectoryA(static_dir.c_str(), NULL);
#else
    ::mkdir(static_dir.c_str(), 0755);
#endif
    const std::string index_path = static_dir + "/hello.txt";
    const std::string static_body = "0123456789ABCDEF";
    {
        std::ofstream ofs(index_path, std::ios::binary | std::ios::trunc);
        assert(ofs.is_open());
        ofs.write(static_body.data(), static_cast<std::streamsize>(static_body.size()));
    }

    httplib23::Server server;
    server.enable_docs(false);

    // CORS middleware
    httplib23::CorsOptions cors;
    cors.allow_origin = "https://example.com";
    cors.allow_credentials = true;
    server.Use(httplib23::make_cors_middleware(cors));

    // Static files middleware
    httplib23::StaticFilesOptions sfo;
    sfo.url_prefix = "/static";
    sfo.root_dir = static_dir;
    server.Use(httplib23::make_static_files_middleware(sfo));

    // Rate limiter on a scoped header key so other tests are unaffected
    httplib23::RateLimitOptions rlo;
    rlo.requests_per_second = 0.0;
    rlo.burst = 2.0;
    rlo.key_header = "X-Rate-Key";
    auto rl_mw = httplib23::make_rate_limiter_middleware(rlo);
    server.Use([rl_mw](httplib23::Request& req, httplib23::Response& res) -> bool {
        if (req.path == "/limited") return rl_mw(req, res);
        return true;
    });

    server.Get("/limited").handle([](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("ok", "text/plain");
    });

    // SSE endpoint sending 3 events
    server.Sse("/events", [](const httplib23::Request&, httplib23::SseWriter& sse) {
        sse.send_event("first", "msg", "1");
        sse.send_event("line1\nline2", "msg", "2");
        sse.send_event("done", "end", "3");
    });

    // WebSocket echo endpoint
    std::atomic<bool> ws_opened{false};
    std::atomic<bool> ws_closed{false};
    httplib23::WebSocketCallbacks wscb;
    wscb.on_open = [&ws_opened](httplib23::WebSocketSession&) {
        ws_opened.store(true, std::memory_order_release);
    };
    wscb.on_message = [](httplib23::WebSocketSession& ws, httplib23::string_view payload, bool is_binary) {
        if (is_binary) ws.send_binary(payload);
        else ws.send_text(payload);
    };
    wscb.on_close = [&ws_closed](httplib23::WebSocketSession&, std::uint16_t, httplib23::string_view) {
        ws_closed.store(true, std::memory_order_release);
    };
    server.Ws("/ws", wscb);

    const std::uint16_t port = 18090;
    assert(server.listen("127.0.0.1", port) == true);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // 2. SSE end-to-end (Client decodes chunked stream)
    {
        httplib23::Client client("127.0.0.1", port);
        const auto res = client.Get("/events");
        assert(res.has_value() && res->status == 200);
        assert(res->body.find("event: msg\ndata: first\n\n") != std::string::npos);
        assert(res->body.find("data: line1\ndata: line2\n\n") != std::string::npos);
        assert(res->body.find("event: end\ndata: done\n\n") != std::string::npos);
    }

    // 3. CORS preflight & response header
    {
        httplib23::HeaderMap hdrs;
        hdrs["Origin"] = "https://example.com";
        hdrs["Access-Control-Request-Method"] = "POST";
        httplib23::Client client("127.0.0.1", port);
        const auto opt_res = client.Options("/limited", hdrs);
        assert(opt_res.has_value() && opt_res->status == 204);
        assert(opt_res->get_header("Access-Control-Allow-Origin").value() == "https://example.com");
        assert(opt_res->get_header("Access-Control-Allow-Credentials").value() == "true");
    }

    // 4. Token-bucket rate limiter (burst=2 -> 3rd gets 429)
    {
        httplib23::Client client("127.0.0.1", port);
        httplib23::HeaderMap hdrs;
        hdrs["X-Rate-Key"] = "client-a";
        assert(client.Get("/limited", hdrs)->status == 200);
        assert(client.Get("/limited", hdrs)->status == 200);
        const auto r3 = client.Get("/limited", hdrs);
        assert(r3.has_value() && r3->status == 429);
        assert(r3->get_header("Retry-After").has_value());
    }

    // 5. Static files (200, Range 206, 416, HEAD, path traversal 403)
    {
        httplib23::Client client("127.0.0.1", port);
        const auto rs = client.Get("/static/hello.txt");
        assert(rs.has_value() && rs->status == 200 && rs->body == static_body);

        httplib23::HeaderMap rh;
        rh["Range"] = "bytes=2-5";
        const auto r206 = client.Get("/static/hello.txt", rh);
        assert(r206.has_value() && r206->status == 206 && r206->body == "2345");

        const auto rhead = client.Head("/static/hello.txt");
        assert(rhead.has_value() && rhead->status == 200 && rhead->body.empty());

        const std::string trav = raw_http_exchange(port,
            "GET /static/%2e%2e/README.md HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
        assert(trav.find("403 Forbidden") != std::string::npos);
    }

    // 6. WebSocket RFC 6455 handshake + Text echo + Binary echo + Ping/Pong + Close
    {
        const socket_t sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        assert(sock != invalid_socket);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        assert(::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != socket_error_val);

        const char hs[] =
            "GET /ws HTTP/1.1\r\n"
            "Host: 127.0.0.1\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
            "Sec-WebSocket-Version: 13\r\n\r\n";
        ::send(sock, hs, static_cast<int>(sizeof(hs) - 1), 0);

        std::string hs_buf;
        char tmp[1024];
        while (hs_buf.find("\r\n\r\n") == std::string::npos) {
            const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
            assert(n > 0);
            hs_buf.append(tmp, static_cast<std::size_t>(n));
        }
        assert(hs_buf.find("101 Switching Protocols") != std::string::npos);
        assert(hs_buf.find("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") != std::string::npos);

        httplib23::WsFrameDecoder dec;
        const std::size_t sep = hs_buf.find("\r\n\r\n");
        if (sep + 4 < hs_buf.size()) dec.append(httplib23::string_view(hs_buf).substr(sep + 4));

        auto read_next_frame = [&](httplib23::WsFrame& frame) {
            while (true) {
                const auto dr = dec.next_frame(frame, 65536);
                if (dr == httplib23::WsFrameDecoder::Result::FrameReady) return;
                assert(dr == httplib23::WsFrameDecoder::Result::NeedMore);
                const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
                assert(n > 0);
                dec.append(httplib23::string_view(tmp, static_cast<std::size_t>(n)));
            }
        };

        // Text echo
        const std::string tframe = encode_masked_ws_frame(httplib23::WsOpcode::Text, "hello ws!");
        ::send(sock, tframe.data(), static_cast<int>(tframe.size()), 0);
        httplib23::WsFrame f_out;
        read_next_frame(f_out);
        assert(f_out.opcode == httplib23::WsOpcode::Text && f_out.payload == "hello ws!");

        // Binary echo
        const std::string bin_data("\x00\x01\x02\xFE\xFF", 5);
        const std::string bframe = encode_masked_ws_frame(httplib23::WsOpcode::Binary, bin_data);
        ::send(sock, bframe.data(), static_cast<int>(bframe.size()), 0);
        read_next_frame(f_out);
        assert(f_out.opcode == httplib23::WsOpcode::Binary && f_out.payload == bin_data);

        // Ping -> auto Pong
        const std::string pframe = encode_masked_ws_frame(httplib23::WsOpcode::Ping, "hb");
        ::send(sock, pframe.data(), static_cast<int>(pframe.size()), 0);
        read_next_frame(f_out);
        assert(f_out.opcode == httplib23::WsOpcode::Pong && f_out.payload == "hb");

        // Close handshake
        const std::string cpayload("\x03\xE8", 2); // 1000
        const std::string cframe = encode_masked_ws_frame(httplib23::WsOpcode::Close, cpayload);
        ::send(sock, cframe.data(), static_cast<int>(cframe.size()), 0);
        read_next_frame(f_out);
        assert(f_out.opcode == httplib23::WsOpcode::Close);
        close_socket(sock);

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        assert(ws_opened.load(std::memory_order_acquire) == true);
        assert(ws_closed.load(std::memory_order_acquire) == true);
    }

    server.stop();
    std::remove(index_path.c_str());
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    ::RemoveDirectoryA(static_dir.c_str());
#else
    ::rmdir(static_dir.c_str());
#endif
    std::println("  -> SSE, WebSocket (RFC 6455) & Middleware tests passed!");
}

/// <summary>
/// Issue #3 & #4 test: Large payload (> 3 MB), zero-copy sendfile static file (> 2 MB + Range),
/// Connection: close non-truncation, and 32-request HTTP/1.1 pipelining.
/// 大負載（> 3 MB）、零拷貝 sendfile 靜態檔案（> 2 MB 與 Range）、Connection: close 防截斷與 32 請求 Pipelining 測試。
/// </summary>
void test_large_payload_sendfile_and_pipelining() {
    std::println("[TEST] Running Large Payload, sendfile & Pipelining Tests...");

    const std::string large_body(3u * 1024u * 1024u + 137u, 'A');
    const std::string file_path = "httplib23_large_sendfile.bin";
    std::string file_data;
    file_data.resize(2u * 1024u * 1024u + 513u);
    for (std::size_t i = 0; i < file_data.size(); ++i) {
        file_data[i] = static_cast<char>('a' + (i % 26u));
    }
    {
        std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
        assert(ofs.is_open());
        ofs.write(file_data.data(), static_cast<std::streamsize>(file_data.size()));
    }

    httplib23::Server server;
    server.enable_docs(false);
    server.Get("/large-mem").handle([&large_body](const httplib23::Request&, httplib23::Response& res) {
        res.set_content(large_body, "application/octet-stream");
    });
    server.Get("/large-file").handle([&file_path, &file_data](const httplib23::Request& req, httplib23::Response& res) {
        const std::uint64_t total = static_cast<std::uint64_t>(file_data.size());
        const auto range_opt = req.get_header_view("Range");
        if (range_opt.has_value()) {
            const auto br = httplib23::detail::parse_byte_range(*range_opt, total);
            if (br.status == httplib23::detail::ByteRange::Status::Ok) {
                const std::uint64_t len = br.end - br.start + 1u;
                res.status = 206;
                res.set_header("Content-Range", "bytes " + std::to_string(br.start) + "-" + std::to_string(br.end) + "/" + std::to_string(total));
                res.set_file(file_path, "application/octet-stream", br.start, len, total);
                return;
            }
        }
        res.set_file(file_path, "application/octet-stream", 0u, total, total);
    });
    server.Get("/echo/{id}").handle([](const httplib23::Request& req, httplib23::Response& res) {
        const auto id_opt = req.get_path_param("id");
        res.set_content(id_opt.has_value() ? *id_opt : std::string(""), "text/plain");
    });

    const std::uint16_t port = 18091;
    assert(server.listen("127.0.0.1", port) == true);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // 1. > 3 MB body with Connection: close (must NOT be truncated)
    {
        const std::string resp = raw_http_exchange(port,
            "GET /large-mem HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
        const std::size_t sep = resp.find("\r\n\r\n");
        assert(sep != std::string::npos);
        assert(resp.substr(0, sep).find("200 OK") != std::string::npos);
        const std::string body = resp.substr(sep + 4u);
        assert(body.size() == large_body.size());
        assert(body == large_body);
    }

    // 2. > 2 MB static file via sendfile / TransmitFile with Connection: close
    {
        const std::string resp = raw_http_exchange(port,
            "GET /large-file HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
        const std::size_t sep = resp.find("\r\n\r\n");
        assert(sep != std::string::npos);
        assert(resp.substr(0, sep).find("200 OK") != std::string::npos);
        const std::string body = resp.substr(sep + 4u);
        assert(body.size() == file_data.size());
        assert(body == file_data);
    }

    // 3. Large Range request (512 KB slice from middle of > 2 MB file)
    {
        const std::uint64_t rstart = 700000u;
        const std::uint64_t rend = rstart + 512u * 1024u - 1u;
        const std::string req = "GET /large-file HTTP/1.1\r\nHost: 127.0.0.1\r\nRange: bytes=" +
            std::to_string(rstart) + "-" + std::to_string(rend) + "\r\nConnection: close\r\n\r\n";
        const std::string resp = raw_http_exchange(port, req);
        const std::size_t sep = resp.find("\r\n\r\n");
        assert(sep != std::string::npos);
        assert(resp.substr(0, sep).find("206 Partial Content") != std::string::npos);
        const std::string body = resp.substr(sep + 4u);
        assert(body.size() == static_cast<std::size_t>(rend - rstart + 1u));
        assert(body == file_data.substr(static_cast<std::size_t>(rstart), body.size()));
    }

    // 4. 32 back-to-back pipelined requests on a single socket
    {
        std::string batch;
        for (std::int32_t i = 0; i < 32; ++i) {
            batch += "GET /echo/" + std::to_string(i) + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: " +
                (i == 31 ? "close" : "keep-alive") + "\r\n\r\n";
        }
        const std::string raw = raw_http_exchange(port, batch);
        std::size_t pos = 0;
        for (std::int32_t i = 0; i < 32; ++i) {
            const std::size_t sep = raw.find("\r\n\r\n", pos);
            assert(sep != std::string::npos);
            const std::string expected = std::to_string(i);
            const std::size_t body_start = sep + 4u;
            assert(body_start + expected.size() <= raw.size());
            assert(raw.substr(body_start, expected.size()) == expected);
            pos = body_start + expected.size();
        }
    }

    server.stop();
    std::remove(file_path.c_str());
    std::println("  -> Large Payload, sendfile & Pipelining tests passed!");
}

/// <summary>
/// Issue #7 test: Shared-nothing per-core Multi-Reactor with SO_REUSEPORT,
/// concurrent Keep-Alive, SSE streaming, and graceful shutdown.
/// 無共享每核心 Multi-Reactor（SO_REUSEPORT）併發長連線、SSE 串流與優雅關閉測試。
/// </summary>
void test_multi_reactor() {
    std::println("[TEST] Running Multi-Reactor (SO_REUSEPORT) Tests...");

    httplib23::Server server;
    server.enable_docs(false);
    server.set_reactor_threads(4u);

    server.Get("/ping").handle([](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("pong", "text/plain");
    });
    server.Sse("/events", [](const httplib23::Request&, httplib23::SseWriter& sse) {
        sse.send_event("mr-1", "msg", "1");
        sse.send_event("mr-2", "msg", "2");
    });
    server.Get("/slow").handle([](const httplib23::Request&, httplib23::Response& res) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        res.set_content("mr-drained", "text/plain");
    });

    const std::uint16_t port = 18092;
    assert(server.listen("127.0.0.1", port) == true);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // Concurrent Keep-Alive requests across 4 reactors
    std::atomic<std::int32_t> ok_count{0};
    std::vector<std::thread> workers;
    for (std::int32_t t = 0; t < 16; ++t) {
        workers.emplace_back([port, &ok_count]() {
            httplib23::Client client("127.0.0.1", port);
            for (std::int32_t i = 0; i < 15; ++i) {
                const auto res = client.Get("/ping");
                if (res.has_value() && res->status == 200 && res->body == "pong") {
                    ok_count.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }
    for (auto& th : workers) th.join();
    assert(ok_count.load(std::memory_order_relaxed) == 240);

    // Cross-thread SSE event delivery onto pinned reactor
    {
        httplib23::Client client("127.0.0.1", port);
        const auto sse_res = client.Get("/events");
        assert(sse_res.has_value() && sse_res->status == 200);
        assert(sse_res->body.find("data: mr-1\n\n") != std::string::npos);
        assert(sse_res->body.find("data: mr-2\n\n") != std::string::npos);
    }

    // Graceful drain with in-flight request across multi-reactor
    std::string slow_resp;
    std::thread slow_th([port, &slow_resp]() {
        slow_resp = raw_http_exchange(port,
            "GET /slow HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    server.stop(std::chrono::milliseconds(2000));
    slow_th.join();
    assert(slow_resp.find("200 OK") != std::string::npos);
    assert(slow_resp.find("mr-drained") != std::string::npos);

    std::println("  -> Multi-Reactor (SO_REUSEPORT) tests passed!");
}

/// <summary>
/// Issue #5 test: Accept-Encoding q-value negotiation, Content-Type allowlist,
/// and optional gzip/zstd compression round-trip verification.
/// Accept-Encoding q-value 協商、Content-Type 白名單與可選 gzip/zstd 壓縮往返測試。
/// </summary>
void test_compression_middleware() {
    std::println("[TEST] Running Compression Middleware Tests...");

    // 1. Always verify RFC 7231 negotiation & MIME allowlist (even in zero-dep builds)
    assert(httplib23::detail::negotiate_encoding("gzip, deflate", true, true) == "gzip");
    assert(httplib23::detail::negotiate_encoding("gzip, zstd", true, true) == "zstd");
    assert(httplib23::detail::negotiate_encoding("zstd;q=0.5, gzip;q=0.9", true, true) == "gzip");
    assert(httplib23::detail::negotiate_encoding("zstd;q=0, gzip;q=0.8", true, true) == "gzip");
    assert(httplib23::detail::negotiate_encoding("gzip;q=0, zstd;q=0", true, true).empty());
    assert(httplib23::detail::negotiate_encoding("br", true, true).empty());
    assert(httplib23::detail::negotiate_encoding("*", true, true) == "zstd");
    assert(httplib23::detail::negotiate_encoding("*", false, true) == "gzip");

    httplib23::CompressionOptions opts;
    opts.min_size = 64u;
    assert(httplib23::detail::is_compressible_content_type("application/json; charset=utf-8", opts.content_type_allowlist) == true);
    assert(httplib23::detail::is_compressible_content_type("text/plain", opts.content_type_allowlist) == true);
    assert(httplib23::detail::is_compressible_content_type("text/event-stream", opts.content_type_allowlist) == false);
    assert(httplib23::detail::is_compressible_content_type("image/png", opts.content_type_allowlist) == false);
    assert(httplib23::detail::is_compressible_content_type("application/gzip", opts.content_type_allowlist) == false);

#if defined(HTTPLIB23_ENABLE_ZLIB) || defined(HTTPLIB23_ENABLE_ZSTD)
    const std::string big_text = [&]() {
        std::string s;
        for (std::int32_t i = 0; i < 200; ++i) s += "httplib23 compression payload line!\n";
        return s;
    }();
    const std::string png_fake(2048u, 'P');

    httplib23::Server server;
    server.enable_docs(false);
    server.enable_compression(opts);
    server.Get("/text").handle([&big_text](const httplib23::Request&, httplib23::Response& res) {
        res.set_content(big_text, "text/plain; charset=utf-8");
    });
    server.Get("/tiny").handle([](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("small", "text/plain");
    });
    server.Get("/img").handle([&png_fake](const httplib23::Request&, httplib23::Response& res) {
        res.set_content(png_fake, "image/png");
    });
    server.Sse("/sse", [](const httplib23::Request&, httplib23::SseWriter& sse) {
        sse.send_event("hello", "msg", "1");
    });

    const std::uint16_t port = 18093;
    assert(server.listen("127.0.0.1", port) == true);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    httplib23::Client client("127.0.0.1", port);

#if defined(HTTPLIB23_ENABLE_ZLIB)
    {
        httplib23::HeaderMap h;
        h["Accept-Encoding"] = "gzip";
        const auto res = client.Get("/text", h);
        assert(res.has_value() && res->status == 200);
        const auto ce = res->get_header("Content-Encoding");
        assert(ce.has_value() && *ce == "gzip");
        const auto vary = res->get_header("Vary");
        assert(vary.has_value() && vary->find("Accept-Encoding") != std::string::npos);
        assert(res->body.size() < big_text.size());
        const auto decomp = httplib23::detail::decompress_gzip(res->body);
        assert(decomp.has_value() && *decomp == big_text);

        // Skip below threshold
        const auto rt = client.Get("/tiny", h);
        assert(rt.has_value() && !rt->get_header("Content-Encoding").has_value() && rt->body == "small");

        // Skip image/png
        const auto ri = client.Get("/img", h);
        assert(ri.has_value() && !ri->get_header("Content-Encoding").has_value() && ri->body == png_fake);

        // Skip SSE streaming
        const auto rs = client.Get("/sse", h);
        assert(rs.has_value() && !rs->get_header("Content-Encoding").has_value());

        // Respect q=0
        httplib23::HeaderMap h0;
        h0["Accept-Encoding"] = "gzip;q=0";
        const auto r0 = client.Get("/text", h0);
        assert(r0.has_value() && !r0->get_header("Content-Encoding").has_value() && r0->body == big_text);
    }
#endif

#if defined(HTTPLIB23_ENABLE_ZSTD)
    {
        httplib23::HeaderMap h;
        h["Accept-Encoding"] = "gzip, zstd";
        const auto res = client.Get("/text", h);
        assert(res.has_value() && res->status == 200);
        const auto ce = res->get_header("Content-Encoding");
        assert(ce.has_value() && *ce == "zstd");
        assert(res->body.size() < big_text.size());
        const auto decomp = httplib23::detail::decompress_zstd(res->body);
        assert(decomp.has_value() && *decomp == big_text);
    }
#endif

    server.stop();
#endif

    std::println("  -> Compression Middleware tests passed!");
}

/// <summary>
/// Issue #2 test: Optional TLS transport (Windows Schannel / POSIX OpenSSL) covering
/// HTTPS GET/POST, Keep-Alive pool reuse, HTTPS SSE, wss:// WebSocket, and verify_peer rejection.
/// 可選 TLS 傳輸層測試（Windows Schannel / POSIX OpenSSL）：HTTPS GET/POST、Keep-Alive 連線池重用、
/// HTTPS SSE 串流、wss:// WebSocket 雙向通訊與憑證驗證拒絕測試。
/// </summary>
void test_tls_https_sse_wss() {
#if defined(HTTPLIB23_ENABLE_TLS)
    std::println("[TEST] Running TLS (HTTPS / Keep-Alive / SSE / wss://) Tests...");

    httplib23::Server server;
    server.enable_docs(false);
    server.Get("/hello").handle([](const httplib23::Request&, httplib23::Response& res) {
        res.set_content("hello-tls", "text/plain");
    });
    server.Post("/echo").handle([](const httplib23::Request& req, httplib23::Response& res) {
        res.set_content(req.body, "text/plain");
    });
    server.Sse("/events", [](const httplib23::Request&, httplib23::SseWriter& sse) {
        sse.send_event("tls-ev-1", "msg", "1");
        sse.send_event("tls-ev-2", "msg", "2");
    });
    httplib23::WebSocketCallbacks wscb;
    wscb.on_message = [](httplib23::WebSocketSession& ws, httplib23::string_view msg, bool is_bin) {
        if (is_bin) ws.send_binary(msg);
        else ws.send_text(msg);
    };
    server.Ws("/ws", wscb);

    httplib23::TlsServerOptions tls_srv;
    tls_srv.enabled = true;
    tls_srv.generate_self_signed_for_test = true;

    const std::uint16_t port = 18094;
    assert(server.listen_tls("127.0.0.1", port, tls_srv) == true);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // 1. Security negative test: verify_peer=true MUST reject untrusted self-signed cert
    {
        httplib23::Client strict_client("https://127.0.0.1:" + std::to_string(port));
        strict_client.set_max_retries(0);
        const auto bad = strict_client.Get("/hello");
        assert(!bad.has_value());
    }

    // 2. HTTPS GET, POST & Keep-Alive connection reuse
    {
        httplib23::Client client("https://127.0.0.1:" + std::to_string(port));
        httplib23::TlsClientOptions co;
        co.enabled = true;
        co.verify_peer = false;
        client.set_tls_options(co);

        for (std::int32_t i = 0; i < 4; ++i) {
            const auto r = client.Get("/hello");
            assert(r.has_value() && r->status == 200 && r->body == "hello-tls");
        }
        assert(client.reused_connection_count() >= 3u);

        const auto rp = client.Post("/echo", "secure-payload-123", "text/plain");
        assert(rp.has_value() && rp->status == 200 && rp->body == "secure-payload-123");

        // 3. HTTPS SSE streaming
        const auto rs = client.Get("/events");
        assert(rs.has_value() && rs->status == 200);
        assert(rs->body.find("data: tls-ev-1\n\n") != std::string::npos);
        assert(rs->body.find("data: tls-ev-2\n\n") != std::string::npos);
    }

    // 4. wss:// WebSocket echo + binary + ping/pong + close over TLS
    {
        const socket_t sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        assert(sock != invalid_socket);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        assert(::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != socket_error_val);

        httplib23::TlsClientOptions co;
        co.enabled = true;
        co.verify_peer = false;
        httplib23::detail::TlsClientSession tls;
        assert(tls.handshake(sock, "localhost", co) == true);

        const std::string hs =
            "GET /ws HTTP/1.1\r\n"
            "Host: localhost\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
            "Sec-WebSocket-Version: 13\r\n\r\n";
        assert(tls.send_all(sock, hs) == true);

        std::string hs_buf;
        char tmp[2048]{};
        while (hs_buf.find("\r\n\r\n") == std::string::npos) {
            const ssize_t n = tls.recv_some(sock, tmp, sizeof(tmp));
            assert(n > 0);
            hs_buf.append(tmp, static_cast<std::size_t>(n));
        }
        assert(hs_buf.find("101 Switching Protocols") != std::string::npos);

        httplib23::WsFrameDecoder dec;
        const std::size_t sep = hs_buf.find("\r\n\r\n");
        if (sep + 4u < hs_buf.size()) dec.append(httplib23::string_view(hs_buf).substr(sep + 4u));

        auto read_ws = [&](httplib23::WsFrame& frame) {
            while (true) {
                const auto dr = dec.next_frame(frame, 65536u);
                if (dr == httplib23::WsFrameDecoder::Result::FrameReady) return;
                assert(dr == httplib23::WsFrameDecoder::Result::NeedMore);
                const ssize_t n = tls.recv_some(sock, tmp, sizeof(tmp));
                assert(n > 0);
                dec.append(httplib23::string_view(tmp, static_cast<std::size_t>(n)));
            }
        };

        assert(tls.send_all(sock, encode_masked_ws_frame(httplib23::WsOpcode::Text, "hello wss")) == true);
        httplib23::WsFrame f;
        read_ws(f);
        assert(f.opcode == httplib23::WsOpcode::Text && f.payload == "hello wss");

        const std::string bin("\x01\x02\xFE\xFF", 4);
        assert(tls.send_all(sock, encode_masked_ws_frame(httplib23::WsOpcode::Binary, bin)) == true);
        read_ws(f);
        assert(f.opcode == httplib23::WsOpcode::Binary && f.payload == bin);

        assert(tls.send_all(sock, encode_masked_ws_frame(httplib23::WsOpcode::Ping, "p")) == true);
        read_ws(f);
        assert(f.opcode == httplib23::WsOpcode::Pong && f.payload == "p");

        assert(tls.send_all(sock, encode_masked_ws_frame(httplib23::WsOpcode::Close, std::string("\x03\xE8", 2))) == true);
        read_ws(f);
        assert(f.opcode == httplib23::WsOpcode::Close);

        tls.close();
        close_socket(sock);
    }

    server.stop();
    std::println("  -> TLS (HTTPS / Keep-Alive / SSE / wss://) tests passed!");
#endif
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::cout << std::unitbuf;

    std::println("========================================================");
    std::println("Running httplib23 C++23 Comprehensive Test Suite");
    std::println("========================================================");

    test_utilities();
    test_logger();
    test_router_matching();
    test_client_url_parsing_and_exceptions();
    test_openapi_generator();
    test_server_client_integration();
    test_doc_configuration();
    test_p0_iocp_stability();
    test_security_and_resilience();
    test_http11_semantics();
    test_client_pool_and_ipv6();
    test_streaming_and_middlewares();
    test_large_payload_sendfile_and_pipelining();
    test_multi_reactor();
    test_compression_middleware();
    test_tls_https_sse_wss();

    std::println("\n[ALL TESTS PASSED SUCCESSFULLY!]\n");

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    // Memory Leak Check
    const int32_t leaks = _CrtDumpMemoryLeaks();
    if (leaks != 0) {
        std::println(stderr, "[WARNING] Memory leak detected!");
    }
#endif

    return 0;
}
