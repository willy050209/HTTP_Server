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

## 2. 高韌性連線與漸進式退避重試 (Progressive Backoff Retry)

在微服務與高併發環境中，短暫的網路抖動或伺服器隊列等待容易導致連線失敗。`httplib23::Client` 內建自動重試機制：

1. **雙軌位址解析**：
   - **快速路徑 (`inet_pton`)**：直接將 IPv4 字串轉為二進位網路位址，零 DNS 查詢開銷。
   - **域名解析 (`getaddrinfo`)**：當 `inet_pton` 未命中時自動啟用系統域名解析，並以 RAII 自動釋放記憶體。
2. **漸進式指數退避重試 (Backoff Retry)**：
   - 每次請求最多自動進行 **25 次重試**。
   - 每次重試間隔為 `2 + attempt * 2` 毫秒（2ms ~ 50ms 漸進延遲），有效抵禦短暫的網路握手延遲，避免高併發下連線閃斷。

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

### 3.3 PUT 與 DELETE 請求

```cpp
httplib23::Client client("127.0.0.1", 8080);

// PUT 請求更新資源
auto put_res = client.Put("/api/v1/users/42", R"({"name": "Updated Charlie"})");

// DELETE 請求刪除資源
auto del_res = client.Delete("/api/v1/users/42");
```

### 3.4 底層通用請求方法 (`send_request`)

對於其他 HTTP 動詞（如 `PATCH`, `OPTIONS`, `HEAD`）或需動態指定 Method 的情境，可直接使用 `send_request`：

```cpp
httplib23::Client client("127.0.0.1", 8080);

auto patch_res = client.send_request(
    httplib23::Method::PATCH,
    "/api/v1/users/42",
    R"({"role": "Admin"})",
    "application/json"
);

auto options_res = client.send_request(
    httplib23::Method::OPTIONS,
    "/api/v1/users"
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
    
    // 存取回應標頭
    auto content_type = res->headers.find("Content-Type");
    if (content_type != res->headers.end()) {
        std::cout << "Content-Type: " << content_type->second << "\n";
    }
} else {
    // 獲取失敗原因 (例如："Failed to connect to host", "Failed to resolve host address")
    std::string err_msg = res.error();
    std::cerr << "Network Error: " << err_msg << "\n";
}
```

### 跨 C++ 標準無縫支援
- 在 **C++23** 中，底層採用標準庫 `std::expected` 與 `std::unexpected`。
- 在 **C++20 / C++17 / C++14 / C++11** 中，底層無縫替換為 `httplib23::compat::expected`，開發者程式碼完全無須改動！
