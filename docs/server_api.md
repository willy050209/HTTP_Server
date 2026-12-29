# Server API 使用說明 (Server API Reference)

`httplib23::Server` 提供高效能、跨平台的 HTTP Server 實作，支援鏈式 (Fluent API) 路由標註、OpenAPI 3.0.3 規格產生、Swagger UI / Scalar UI 雙文件介面、全域例外防護與高效非同步日誌。

---

## 1. 初始化與生命週期 (Lifecycle)

```cpp
#include "httplib23.hpp"

httplib23::Server server;

// 1. 啟動伺服器並監聽指定 IP 與 Port (返回 bool 表示啟動是否成功)
bool is_started = server.listen("127.0.0.1", 8080);

// 2. 優雅關閉伺服器 (預設最多等待 5,000 ms 排空進行中請求)
server.stop(std::chrono::milliseconds(5000));
```

### 1.1 安全性上限、背壓與雙棧監聽
- 支援 IPv4 (`"127.0.0.1"`)、IPv6 (`"::1"`) 與雙棧 (`"::"`，自動啟用 `IPV6_V6ONLY = 0`)。
- 透過 `server.set_limits(ServerLimits)` / `server.set_max_connections(n)` / `server.get_limits()` 可調整或查詢 `max_header_size` (64 KB)、`max_body_size` (10 MB)、`max_header_count` (100)、`max_uri_length` (8192)、`rx_buffer_shrink_threshold` (64 KB) 與 `max_connections` (10,000，超限自動回傳 `503`)。
- 內建 CL+TE Request Smuggling 防護與衝突/非法 `Content-Length` 拒絕 (`400`)。

### 1.2 SSE、WebSocket (RFC 6455) 與內建中介層
- `server.Sse("/events", [](const Request&, SseWriter& sse) { sse.send_event("hi", "msg", "1"); });`（於 `ThreadPool` 執行，非同步 Chunked 輸出不阻塞 IOCP）。
- `server.Ws("/ws", WebSocketCallbacks{...});`（自動處理 `101` 交握、遮罩解碼、自動 `Pong` 回應與 `Close` 交握）。
- 內建中介層工廠：`make_cors_middleware(CorsOptions)`、`make_rate_limiter_middleware(RateLimitOptions)`（Token Bucket `429` + `Retry-After`）、`make_static_files_middleware(StaticFilesOptions)`（防路徑穿越、MIME、`HEAD`、`Range` 206/416、`TransmitFile`）。

---

## 2. API 文件產生與控制 (API Documentation Options)

`httplib23::Server` 內建自動產生的 **Swagger UI** (`/docs`)、**Scalar UI** (`/scalar`) 與 **OpenAPI 3.0.3 Spec** (`/openapi.json`)，支援全域開關與單獨開關控制。

### 2.1 DocOptions 結構體欄位

| 欄位名稱 | 類型 | 預設值 | 說明 |
| :--- | :--- | :--- | :--- |
| `enabled` | `bool` | `true` | 是否開啟全域 API 文件功能 (設為 false 則完全不註冊文件端點) |
| `enable_swagger` | `bool` | `true` | 是否單獨啟用 Swagger UI 頁面 (`/docs`) |
| `enable_scalar` | `bool` | `true` | 是否單獨啟用 Scalar UI 頁面 (`/scalar`) |
| `openapi_path` | `std::string` | `"/openapi.json"` | OpenAPI 3.0.3 Spec JSON 的存取路徑 |
| `swagger_path` | `std::string` | `"/docs"` | Swagger UI 互動式網頁存取路徑 |
| `scalar_path` | `std::string` | `"/scalar"` | Scalar UI 現代化網頁存取路徑 |
| `title` | `std::string` | `"httplib23 API Documentation"` | API 文件頁面與 OpenAPI 規格之系統標題 |
| `version` | `std::string` | `"1.0.0"` | API 版本號 |

### 2.2 配置方式與流暢 API

```cpp
httplib23::Server server;

// 方式 A：透過結構體一次性完整配置
server.set_doc_options({
    .enabled = true,
    .enable_swagger = true,
    .enable_scalar = true,
    .openapi_path = "/openapi.json",
    .swagger_path = "/docs",
    .scalar_path = "/scalar",
    .title = "企業微服務 API 文件",
    .version = "2.0.0"
});

// 方式 B：透過鏈式方法單獨控制開關
server.enable_swagger(true)   // 單獨開啟/關閉 Swagger UI
      .enable_scalar(false);  // 單獨開啟/關閉 Scalar UI

// 方式 C：生產環境一鍵停用所有文件路由
server.enable_docs(false);

// 取得目前文件設定
const httplib23::DocOptions& opts = server.get_doc_options();
```

---

## 3. 路由定義與流暢介面 (Routing & Fluent API)

支援標準 HTTP 動詞：`Get`, `Post`, `Put`, `Delete`, `Patch`, `Options`, `Head`。每個方法均返回 `FluentRoute` 物件以鏈式設定 API 元資料與處理常式。

### 3.1 FluentRoute 鏈式方法

| 方法 | 說明 |
| :--- | :--- |
| `.tag(std::string name)` | 加入 API 分類標籤 (OpenAPI Tags) |
| `.summary(std::string sum)` | 設定 API 簡要摘要說明 (Summary) |
| `.description(std::string desc)` | 設定 API 詳細說明 (Description) |
| `.param(name, desc, req, in, type)` | 定義 Query、Path 或 Header 參數元資料 |
| `.body(desc, example, schema, req)` | 定義請求負載 Body 元資料 (自動產生 OpenAPI `requestBody`) |
| `.body(RequestBodyMeta meta)` | 傳入自訂 `RequestBodyMeta` 物件設定請求負載 |
| `.response(status, desc, content_type)` | 宣告回應狀態碼、說明與 MIME 類型 |
| `.handle(HandlerFunc fn)` | 註冊最終請求處理 Lambda 函式 |

### 3.2 RequestBodyMeta 結構體說明

```cpp
struct RequestBodyMeta {
    std::string description;                        // 請求負載描述
    std::string example_json;                       // 範例 JSON 字串 (選填)
    std::string schema_json;                        // OpenAPI Schema JSON (預設 object)
    bool required = true;                           // 是否必填
    std::string content_type = "application/json";  // 請求內容類型
};
```

### 3.3 完整範例 (包含 Query、Path 與 RequestBody)

```cpp
// 1. GET 路由：包含動態路徑參數與 OpenAPI 標註
server.Get("/api/v1/users/{id}", "取得用戶詳情")
    .tag("Users")
    .summary("依據 User ID 獲取用戶資料")
    .description("查詢指定使用者的個人資料與角色權限")
    .param("id", "使用者唯一 ID", true, "path", "integer")
    .response(200, "成功取得用戶資訊", "application/json")
    .response(404, "找不到指定用戶", "application/json")
    .handle([](const httplib23::Request& req, httplib23::Response& res) {
        auto id = req.get_path_param("id").value_or("0");
        res.set_json(std::format(R"({{"id":{}, "name":"Alice", "role":"admin"}})", id));
    });

// 2. POST 路由：包含 RequestBody 與 Example
server.Post("/api/v1/users", "建立新用戶")
    .tag("Users")
    .summary("新增使用者資料")
    .body(
        "建立用戶的 JSON 負載",
        R"({"name": "Bob", "email": "bob@example.com"})",
        R"({"type": "object", "properties": {"name": {"type": "string"}, "email": {"type": "string"}}})",
        true
    )
    .response(201, "用戶建立成功", "application/json")
    .response(400, "請求格式錯誤", "application/json")
    .handle([](const httplib23::Request& req, httplib23::Response& res) {
        res.status = 201;
        res.set_json(std::format(R"({{"status":"created", "received":{}}})", req.body));
    });
```

---

## 4. Request 與 Response 物件詳細說明

### 4.1 `httplib23::Request`

| 成員變數 / 成員函式 | 型別 | 說明 |
| :--- | :--- | :--- |
| `method` | `Method` | HTTP 動詞 (`Method::GET`, `Method::POST`, 等) |
| `path` | `std::string` | 請求路徑 (例如 `/api/v1/users`) |
| `raw_target` | `std::string` | 原始目標字串 (包含 Query String，例如 `/search?q=cpp`) |
| `headers` | `HeaderMap` | 不分大小寫的 Header 鍵值對 (`std::unordered_map`) |
| `body` | `std::string` | 請求主體 Payload |
| `query_params` | `std::map<string, string>` | 已解析的 URL 查詢參數字典 |
| `path_params` | `std::unordered_map<string, string>` | 已解析的動態路徑參數字典 |
| `remote_ip` | `std::string` | 客戶端來源 IP（支援 IPv4 與 IPv6） |
| `get_header_view(key)` | `optional<string_view>` | 零配置查詢指定 Header 視圖（C++20+ 啟用透明雜湊） |
| `get_header(key)` | `optional<std::string>` | 安全獲取指定 Header 值 (忽略鍵名大小寫) |
| `get_param_view(key)` | `optional<string_view>` | 零配置查詢指定 Query 參數視圖 |
| `get_param(key)` | `optional<std::string>` | 安全獲取指定 Query 參數值 |
| `get_path_param_view(key)` | `optional<string_view>` | 零配置查詢動態路徑參數視圖 |
| `get_path_param(key)` | `optional<std::string>` | 安全獲取動態路徑參數值 (如 `{id}` 或 `:id`) |

### 4.2 `httplib23::Response`

| 成員變數 / 成員函式 | 說明 |
| :--- | :--- |
| `status` | HTTP 狀態碼 (整數，預設為 `200`) |
| `headers` | 回應標頭字典 (`HeaderMap`) |
| `body` | 回應主體內容 (`std::string`) |
| `chunked` | 是否啟用 `Transfer-Encoding: chunked` 回應 (`bool`) |
| `file` | 零拷貝檔案回應規格 (`FileResponseSpec`) |
| `keep_alive` | 是否保持長連線 (預設為 `true`) |
| `set_content(content, content_type)` | 設定回應 Body 與 Content-Type (內建 CRLF 注入防禦) |
| `set_file(path, content_type, offset, length, total_size)` | 設定檔案區段零拷貝傳輸 (Windows `TransmitFile` / Linux & macOS `sendfile()`) |
| `set_chunked(enable = true)` | 啟用或停用 Chunked 傳輸編碼標頭 |
| `set_json(json_content)` | 便捷設定 JSON 回應 (自動填入 `application/json; charset=utf-8`) |
| `set_header(key, value)` | 設定自訂 Response Header (內建 CRLF 注入防禦) |
| `get_header_view(key)` | 零配置查詢已設定之回應標頭視圖 (忽略鍵名大小寫) |
| `get_header(key)` | 安全獲取已設定之回應標頭值 (忽略鍵名大小寫) |
| `set_redirect(location, status = 302)` | 設定 HTTP 重導向 Header 與狀態碼 |
| `serialize_headers()` | 序列化 HTTP 狀態行與標頭 (含 Server、Content-Length 自動補齊) |

---

## 5. 中間件 (Middleware) 與全域例外防護機制

### 5.1 全域中間件 (Middleware)
透過 `server.Use(...)` 註冊中間件，可於路由執行前攔截請求、檢查驗證或注入標頭：

```cpp
server.Use([](httplib23::Request& req, httplib23::Response& res) -> bool {
    // 跨來源資源共享 (CORS) 標頭
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type, Authorization");

    if (req.method == httplib23::Method::OPTIONS) {
        res.status = 204;
        return false; // 終止後續處理常式，直接回應 204
    }
    return true; // 繼續交由下一個中間件或 Route Handler
});
```

### 5.1.1 後置回應中介層 (`UseAfter`) 與 gzip/zstd 壓縮 (`enable_compression`)
透過 `server.UseAfter(...)` 註冊於路由處理後、序列化前執行之中介層；若編譯時啟用 `-DHTTPLIB23_ENABLE_ZLIB=1` 或 `-DHTTPLIB23_ENABLE_ZSTD=1`，可一鍵啟用依 `Accept-Encoding` q-value 協商之自動壓縮（自動略過 SSE、WebSocket、零拷貝靜態檔、已壓縮 MIME 與低於門檻之回應）：

```cpp
httplib23::CompressionOptions comp;
comp.min_size = 1024;
server.enable_compression(comp);
```

### 5.1.2 POSIX 多核心 Reactor 與雙後端 TLS (`set_reactor_threads` / `listen_tls`)
```cpp
// 指定 POSIX 每核心 Reactor 執行緒數（0 = 自動偵測硬體核心數，支援 SO_REUSEPORT）
server.set_reactor_threads(4);

// 啟用選配 TLS（需編譯旗標 -DHTTPLIB23_ENABLE_TLS=1；Windows Schannel / POSIX OpenSSL）
httplib23::TlsServerOptions tls;
tls.cert_file = "server.crt"; // POSIX OpenSSL PEM
tls.key_file  = "server.key";
// tls.pfx_file = "server.pfx"; // Windows Schannel PFX
server.listen_tls("0.0.0.0", 8443, tls);
```

### 5.2 全域例外安全保護 (Fail-Safe Exception Handling)
若 Route Handler 內部拋出未攔截的例外，`httplib23::Server` 會自動捕獲並轉化為 HTTP 500 回應，防止主執行緒崩潰：
- 捕獲 `std::exception`：回應 `500 Internal Server Error: <what()>`。
- 捕獲未知例外 `...`：回應 `500 Internal Server Error: Unknown Exception`。

---

## 6. 非同步日誌記錄器 (Asynchronous Double-Buffered Logger)

`httplib23` 內建輕量、高併發、零外部相依的 **Double-Buffering 批次非同步 Logger**，並採用 `thread_local` 每秒時間戳快取消除重複的 `localtime_s`/`strftime` 開銷：

```cpp
#include "httplib23.hpp"

int main() {
    // 1. 設定日誌門檻 (DEBUG, INFO, WARN, ERROR, OFF)
    httplib23::Logger::instance().set_level(httplib23::LogLevel::INFO);

    // 2. 註冊自訂 Log Sink (選擇性：預設輸出至 Console)
    httplib23::Logger::instance().set_sink([](httplib23::LogLevel level, httplib23::string_view msg) {
        // 自訂非同步日誌落盤或轉發
    });

    // 3. 全域輔助函式 (自動捕捉檔名與行號，零巨集)
    httplib23::log_info("伺服器正在啟動於 port {}", 8080);
    httplib23::log_warn("高負載警報: 目前併發連線數 {}", 1000);
    httplib23::log_error("連線異常中斷");

    // 4. 顯式刷新緩衝區，確保批次日誌即時寫出
    httplib23::Logger::instance().flush();

    // 5. 當設定為 LogLevel::OFF 時，具備零運算開銷
    httplib23::Logger::instance().set_level(httplib23::LogLevel::OFF);
    httplib23::log_debug("這行會極早期返回，完全無字串格式化開銷");

    return 0;
}
```
