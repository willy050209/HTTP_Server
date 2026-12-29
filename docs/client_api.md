# Client API 使用說明 (Client API Reference)

`httplib23::Client` 提供高效能、輕量且具備高度網路韌性的 HTTP Client 實作。採用 C++23 `std::expected<Response, std::string>`（或向下相容層 `compat::expected`）作為回傳型別，提供型別安全且優雅的錯誤處理。

---

## 1. 初始化與 URL 解析 (Initialization & URL Parsing)

`httplib23::Client` 具備智慧型 URL 解析器，支援完整 URL、主機名稱與通訊埠：

```cpp
#include "httplib23.hpp"

// 1. 直接傳入完整 HTTP URL (自動解析 Host, Port 與截除子路徑)
httplib23::Client client1("http://127.0.0.1:8080/api/v1");

// 2. 傳入 Host:Port 格式
httplib23::Client client2("localhost:9000");

// 3. 傳入主機名與連接埠引數 (預設 port 為 80)
httplib23::Client client3("api.example.com", 443);
```

### 解析器特性
- **通訊協定前綴處理**：自動識別並去除 `http://` 或 `https://` 前綴。
- **路徑截斷**：若傳入包含路徑的 URL（如 `http://host:8080/users`），自動保留主機與 Port，不影響後續請求路徑拼接。
- **通訊埠擷取**：透過零配置 `from_chars` 高效解析 `:port` 字串。

---

## 2. Keep-Alive 連線池、逾時、IPv6 與智慧重試

`httplib23::Client`（v2）支援：
1. **IPv6 與雙棧 URL**：支援 `http://[::1]:8080/api` 方括號格式，並透過 `getaddrinfo(AF_UNSPEC)` 自動嘗試解析位址。
2. **Thread-Safe Keep-Alive 連線池**：預設重用閒置連線（可透過 `reused_connection_count()` 查詢），遇對端關閉之陳舊連線會自動透明重連一次。
3. **可配置逾時 (`ClientOptions`)**：`set_connect_timeout`、`set_read_timeout`、`set_write_timeout`（預設皆為 `5000 ms`）。
4. **完整 HTTP/1.1 回應框架**：精確支援 `Content-Length`、`Transfer-Encoding: chunked` 增量解碼與 `HEAD`/`204`/`304` 無 Body 回應。
5. **智慧冪等指數退避重試**：預設 `max_retries = 3`；連線失敗前可重試，已送出後僅重試冪等方法（`GET`/`HEAD`/`PUT`/`DELETE`/`OPTIONS`），避免 `POST` 重複寫入（可透過 `set_retry_non_idempotent(true)` 覆寫）。
6. **便捷方法擴充**：新增 `Head`、`Patch`、`Options`。

```cpp
// 支援 IPv6 方括號位址與鏈式連線池/逾時設定
httplib23::Client client("http://[::1]:8080");
client.set_connect_timeout(std::chrono::milliseconds(2000))
      .set_read_timeout(std::chrono::milliseconds(3000))
      .set_write_timeout(std::chrono::milliseconds(3000))
      .set_keep_alive(true)
      .set_max_retries(3)
      .set_retry_non_idempotent(false)
      .set_max_idle_connections(16);

auto r1 = client.Get("/ping");
auto r2 = client.Get("/ping");
std::size_t reused = client.reused_connection_count(); // >= 1
```

---

## 3. 發送 HTTP 請求 (Sending Requests)

### 3.1 GET 請求

```cpp
httplib23::Client client("127.0.0.1", 8080);

// 基本 GET 請求
auto res = client.Get("/ping");
if (res.has_value()) {
    std::cout << "Status: " << res->status << "\n";
    std::cout << "Body  : " << res->body << "\n";
} else {
    std::cerr << "Request failed: " << res.error() << "\n";
}

// 帶有自訂 Headers 的 GET 請求
httplib23::HeaderMap headers;
headers["Authorization"] = "Bearer token_secret_123";
headers["Accept"] = "application/json";

auto auth_res = client.Get("/api/v1/profile", headers);
```

### 3.2 POST 請求

```cpp
httplib23::Client client("127.0.0.1", 8080);

std::string json_body = R"({"name": "Charlie", "email": "charlie@example.com"})";

// Post 參數：路徑、Payload、Content-Type (預設 application/json)、Headers (選填)
auto post_res = client.Post("/api/v1/users", json_body, "application/json");
if (post_res && post_res->status == 201) {
    std::cout << "User created successfully! Response: " << post_res->body << "\n";
}
```

### 3.3 PUT、DELETE、HEAD、PATCH 與 OPTIONS 請求

```cpp
httplib23::Client client("127.0.0.1", 8080);

// PUT 請求更新資源
auto put_res = client.Put("/api/v1/users/42", R"({"name": "Updated Charlie"})");

// PATCH 請求部分更新資源
auto patch_res = client.Patch("/api/v1/users/42", R"({"role": "Admin"})");

// DELETE 請求刪除資源
auto del_res = client.Delete("/api/v1/users/42");

// HEAD 請求 (自動略過回應 Body)
auto head_res = client.Head("/api/v1/users/42");

// OPTIONS 預檢請求
auto options_res = client.Options("/api/v1/users");
```

### 3.4 底層通用請求方法 (`send_request`)

若需在執行期動態指定 `Method`，可直接使用 `send_request`：

```cpp
httplib23::Client client("127.0.0.1", 8080);

auto res = client.send_request(
    httplib23::Method::PATCH,
    "/api/v1/users/42",
    R"({"role": "Admin"})",
    "application/json"
);
```

---

## 4. 錯誤處理與回傳型別說明 (`expected<Response, std::string>`)

`httplib23::Client` 遵循現代 C++ 錯誤處理準則，不依賴昂貴的例外 (Exceptions)，而是回傳 `expected<Response, std::string>`：

```cpp
auto res = client.Get("/data");

// 檢查是否成功收到伺服器回應
if (res) {
    // 存取 httplib23::Response 物件
    int32_t status_code = res->status;
    const std::string& body = res->body;
    
    // 存取回應標頭 (不分大小寫；C++20+ get_header_view 為零配置透明查詢)
    if (auto content_type = res->get_header_view("Content-Type")) {
        std::cout << "Content-Type: " << *content_type << "\n";
    }
    auto content_type_str = res->get_header("Content-Type");
} else {
    // 獲取失敗原因 (例如："Failed to connect to host", "Failed to resolve host address")
    std::string err_msg = res.error();
    std::cerr << "Network Error: " << err_msg << "\n";
}
```

### 跨 C++ 標準無縫支援
- 在 **C++23** 中，底層採用標準庫 `std::expected` 與 `std::unexpected`。
- 在 **C++20 / C++17 / C++14 / C++11** 中，底層無縫替換為 `httplib23::compat::expected`，開發者程式碼完全無須改動！

---

## 5. HTTPS / `wss://` TLS 連線（`-DHTTPLIB23_ENABLE_TLS=1`）

當編譯時啟用 `-DHTTPLIB23_ENABLE_TLS=1`，傳入 `https://` 或 `wss://` URL 會自動啟用 TLS（預設通訊埠 `443`，並預設開啟 `verify_peer = true` 憑證驗證）：

```cpp
httplib23::Client client("https://api.example.com");
httplib23::TlsClientOptions tls_opts;
tls_opts.enabled = true;
tls_opts.verify_peer = true;
tls_opts.ca_file = "/path/to/ca.pem"; // OpenSSL 可自訂 CA bundle
client.set_tls_options(tls_opts);

auto res = client.Get("/v1/status");
```
