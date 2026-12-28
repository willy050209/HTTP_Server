# OpenAPI 3.0.3, Swagger UI & Scalar UI 整合說明 (API Documentation)

`httplib23` 內建自動化 **OpenAPI 3.0.3 Specification** 規範產生器，並同時提供業界標準的 **Swagger UI** 與極簡現代化的 **Scalar API Reference** 雙互動式網頁文件，支援獨立開關與完整路由路徑自訂。

---

## 1. 預設內建 Endpoints

當啟動 `httplib23::Server` 時，若未關閉 API 文件生成，系統會自動掛載以下三個端點：

1. **`/docs`** (Swagger UI):
   - 嵌入官方 Swagger UI v5 前端介面，支援在線發送請求、即時測試 API、檢視狀態碼與回應標頭。
2. **`/scalar`** (Scalar UI):
   - 嵌入 `@scalar/api-reference` 前端介面，提供極速流暢的現代化文件瀏覽、多語言程式碼產生 (Curl, JS, Python 等) 與深淺色主題切換。
3. **`/openapi.json`** (OpenAPI 3.0.3 Spec):
   - 根據所有註冊之靜態與動態路由，自動彙總產生規範的 OpenAPI 3.0.3 JSON 規格文件。

---

## 2. API 文件控制與開關配置 (DocOptions)

您可以透過 `server.set_doc_options(...)` 或鏈式方法彈性管理文件功能：

### 2.1 單獨開啟 / 關閉 Swagger UI 或 Scalar UI

若您僅需使用其中一種文件介面，可進行單獨設定：

```cpp
httplib23::Server server;

// 僅啟用 Swagger UI，關閉 Scalar UI
server.enable_swagger(true)
      .enable_scalar(false);

// 僅啟用 Scalar UI，關閉 Swagger UI
server.enable_swagger(false)
      .enable_scalar(true);
```

### 2.2 全域關閉 API 文件 (適用於生產正式環境)

正式上線時，若不希望對外暴露 API 規格與除錯介面，可一鍵停用：

```cpp
httplib23::Server server;

// 停用所有 API 文件生成 (不會註冊 /docs, /scalar 與 /openapi.json)
server.enable_docs(false);
```

### 2.3 自訂文件路由、標題與版本

```cpp
httplib23::Server server;

server.set_doc_options({
    .enabled = true,                     // 是否啟用文件服務
    .enable_swagger = true,              // 是否單獨啟用 Swagger UI
    .enable_scalar = true,               // 是否單獨啟用 Scalar UI
    .openapi_path = "/api/v1/spec.json", // 自訂 OpenAPI Spec JSON 位址
    .swagger_path = "/swagger",          // 自訂 Swagger UI 位址 (預設 /docs)
    .scalar_path = "/reference",         // 自訂 Scalar UI 位址 (預設 /scalar)
    .title = "企業級金流微服務 API 文件",
    .version = "3.2.0"
});
```

---

## 3. OpenAPI 3.0.3 元資料標註 (Fluent API)

透過 `Server::Get`、`Server::Post`、`Server::Put` 等傳回的 `FluentRoute`，可在註冊路由時鏈式注入完整文件元資料：

```cpp
server.Post("/api/v1/orders/{order_id}/items", "新增訂單品項")
    .tag("Orders")                               // 1. 分類標籤 (Tags)
    .summary("向指定訂單新增一筆購物項目")         // 2. 簡短摘要 (Summary)
    .description("驗證訂單存在後，寫入商品資料")     // 3. 詳細說明 (Description)
    .param("order_id", "訂單唯一編號", true, "path", "integer") // 4. Path 參數
    .param("notify", "是否寄送確認通知", false, "query", "boolean") // 4. Query 參數
    .body(                                       // 5. 請求負載 (RequestBody)
        "新增商品資料負載",
        R"({"item_id": 101, "quantity": 2, "price": 49.9})", // 範例 Example
        R"({
            "type": "object",
            "properties": {
                "item_id": { "type": "integer" },
                "quantity": { "type": "integer" },
                "price": { "type": "number" }
            },
            "required": ["item_id", "quantity"]
        })",                                      // JSON Schema 驗證規格
        true                                      // 是否為必填 (required)
    )
    .response(201, "商品新增成功", "application/json") // 6. 回應定義
    .response(400, "無效的商品格式", "application/json")
    .response(404, "找不到指定訂單", "application/json")
    .handle([](const httplib23::Request& req, httplib23::Response& res) {
        auto order_id = req.get_path_param("order_id").value_or("0");
        res.status = 201;
        res.set_json(std::format(R"({{"status":"created", "order_id":{}}})", order_id));
    });
```

---

## 4. 元資料結構體定義 (Metadata Reference)

### 4.1 `ParameterMeta` (參數元資料)
```cpp
struct ParameterMeta {
    std::string name;              // 參數名稱 (如 "id", "search")
    std::string description;       // 參數說明
    bool required = true;          // 是否必填
    std::string in_type = "query"; // 參數位置 ("query", "path", "header")
    std::string data_type = "string"; // 資料型態 ("string", "integer", "boolean", 等)
};
```

### 4.2 `RequestBodyMeta` (請求主體元資料)
```cpp
struct RequestBodyMeta {
    std::string description;                        // 負載說明
    std::string example_json;                       // 預填 Example JSON 字串
    std::string schema_json;                        // OpenAPI Schema JSON 規格
    bool required = true;                           // 是否必填
    std::string content_type = "application/json";  // 請求 Content-Type
};
```

### 4.3 `ResponseMeta` (回應元資料)
```cpp
struct ResponseMeta {
    int32_t status_code = 200;                      // HTTP 狀態碼
    std::string description;                        // 回應說明
    std::string content_type = "application/json";  // 回應 Content-Type
};
```

---

## 5. 自動規格轉換特色 (Generator Features)

1. **動態路徑自動標準化**：
   - 伺服器內部路由無論使用 `:id` 格式或 `{id}` 格式，OpenAPI 產生器皆會自動標準化轉換為 OpenAPI 規範的 `{id}` 格式（例如 `/users/:id` 自動轉換為 `/users/{id}`）。
2. **合法 JSON 格式保證與 XSS 安全防護**：
   - 內建字串跳脫處理（`escape_json`）與 RFC 8259 語法驗證（`validate_json_syntax`）；傳入之 `schema_json` 或 `example_json` 若語法不合法將自動安全回退，確保 `/openapi.json` 永遠為有效 JSON。
   - `SwaggerDocGenerator` 與 `ScalarDocGenerator` 對 `title` 與 `openapi_url` 強制套用 `escape_html` 與 `escape_js_string` 跳脫，防禦 XSS 注入。
3. **零外部依賴 Rendering**：
   - Swagger UI 與 Scalar UI 的 HTML 頁面均由 C++ 內部字串模板即時生成，免安裝 Node.js、npm 或靜態前端建置工具。
