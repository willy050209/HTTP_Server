# httplib23

[![Cross-Platform Build & Test](https://github.com/willy050209/HTTP_Server/actions/workflows/ci.yml/badge.svg)](https://github.com/willy050209/HTTP_Server/actions/workflows/ci.yml)
[![C++ Standards](https://img.shields.io/badge/C%2B%2B-23%20%7C%2020%20%7C%2017%20%7C%2014%20%7C%2011-blue.svg)](https://en.cppreference.com/)
[![Performance](https://img.shields.io/badge/Benchmark-108%2C000%2B%20RPS-brightgreen.svg)](benchmark/BENCHMARK_REPORT.md)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey.svg)]()
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

一個基於 **C++23** 建立並全面向下相容 **C++20 / C++17 / C++14 / C++11** 的高效能、跨平台 (Windows / Linux / macOS)、零外部相依性 (Zero Dependencies)、單檔包含 (Single-header `httplib23.hpp`) 的現代化 HTTP Server & Client 函式庫。

底層非同步 I/O 引擎根據 OS 自動採用原生最高效能架構：
- 🪟 **Windows**: **IOCP** (I/O Completion Ports)
- 🐧 **Linux**: **epoll** (Level-Triggered 穩定多路復用) 或 **io_uring** (現代 Linux 零外部依賴非同步 I/O)
- 🍎 **macOS**: **kqueue** (Event Multiplexer)

內建 **Producer-Consumer 非同步 Logger**、**OpenAPI 3.0.3** JSON 規格產生與 **Swagger UI** / **Scalar UI** 雙互動式網頁文件服務。

---

## 核心特徵 (Features)

- ⚡ **單檔包含 (Single-header)**: 僅需引入 `httplib23.hpp` 即可使用，完全零第三方依賴。
- 🚀 **跨平台極限效能 I/O Multiplexer Engine (108,000+ RPS)**:
  - **Windows (IOCP)**: `CreateIoCompletionPort` + `WSARecv` / `WSASend`。
  - **Linux (epoll & io_uring)**: 預設採用 Level-Triggered `epoll`；亦支援零外部庫原生系統呼叫 `io_uring`（`-DHTTPLIB23_USE_IO_URING=1`），自動無縫 fallback。
  - **macOS (kqueue)**: `kqueue` + `EVFILT_READ` 事件驅動。
  - **Scatter-Gather I/O**: Windows 下 `WSABUF[2]`，POSIX 下 `writev` 零拷貝標頭與 Payload。
  - **RFC 7230 分塊傳輸 (Chunked Encoding)** 與 HTTP/1.1 Keep-Alive 高速路徑。
  - **極致記憶體控制**: 滿載 RSS 僅 10.5 MB（僅為 ASP.NET Core 的 13%、FastAPI 的 16%）。
- 🧬 **C++11 ~ C++23 全標準向下相容 (`httplib23::compat`)**:
  - 提供 `string_view`、`span`、`expected`、`optional`、`source_location` 等零成本相容抽象。
  - Windows CI 矩陣全自動驗證 C++23、C++20、C++17、C++14/11 四標準 100% 通過。
- 📝 **Producer-Consumer 非同步 Logger Engine**:
  - **高效非阻塞**: 工作執行緒（Producer）僅需將格式化 Log 入列，由獨立背景 Consumer 執行緒批次輸出。
  - **零開銷過濾 (Log Level & OFF)**: 提供 `DEBUG`, `INFO`, `WARN`, `ERROR`, `OFF`，過濾時早期 Return 零開銷。
  - **零巨集 & `source_location`**: 自動取得調用檔名與行號。
  - **自訂 Sink**: 支援傳入 Lambda Callback 自訂輸出至 Console、檔案或日誌中心 (Loki/ELK)。
- 📜 **自動化與可自訂 API 文件 (Swagger UI & Scalar UI)**:
  - **`/docs`**: 預設嵌入 **Swagger UI** 互動式線上測試與文件網頁 (路徑可自訂)。
  - **`/scalar`**: 預設嵌入 **Scalar UI** (`@scalar/api-reference`) 現代化網頁介面 (路徑可自訂)。
  - **`/openapi.json`**: 自動將註冊之 Routes 轉換為規範的 OpenAPI 3.0.3 Spec JSON (包含 `RequestBodyMeta`、Query/Path 參數與 Responses)。
  - **靈活單獨開關**: 支援全域 (`enable_docs`) 或單獨開啟/關閉 Swagger UI (`enable_swagger`) 與 Scalar UI (`enable_scalar`)。
- 🌐 **全功能 HTTP Server & Client**:
  - **Server**: 支援動態路徑參數 (`/users/{id}`)、Query String 解析、Middleware 擴充與全域例外防護 (自動 500 回應)。
  - **Client**: 支援智慧 URL 解析、`inet_pton` 直接快取解析、25 次漸進式退避重試 (Backoff Retry) 與 `expected<Response, std::string>` 型別安全錯誤處理。
- 🤖 **GitHub Actions CI/CD 集成**: 自動驗證 Windows (MSVC 4 標準), Linux (GCC/Clang epoll & io_uring), macOS (AppleClang) 三平台建置與全測試套件。

---

## 快速開始 (Quick Start)

### HTTP Server、Async Logger 與 OpenAPI 範例

```cpp
#include "httplib23.hpp"

int main(int argc, char* argv[]) {
    // 1. 配置非同步 Logger (支援 DEBUG/INFO/WARN/ERROR/OFF 與自訂 Sink)
    httplib23::Logger::instance().set_level(httplib23::LogLevel::INFO);
    httplib23::log_info("伺服器正在準備啟動...");

    httplib23::Server server;

    // 2. 配置 API 文件選項 (支援單獨開啟/關閉 Swagger UI 或 Scalar UI)
    server.set_doc_options({
        .enabled = true,
        .enable_swagger = true,       // 啟用 Swagger UI
        .enable_scalar = true,        // 啟用 Scalar UI
        .openapi_path = "/openapi.json",
        .swagger_path = "/docs",      // Swagger UI 存取路徑
        .scalar_path = "/scalar",     // Scalar UI 存取路徑
        .title = "My Cross-Platform API",
        .version = "1.0.0"
    });

    // 3. 定義 GET API 並加入 OpenAPI 文件元資料 (Fluent API)
    server.Get("/api/v1/users/{id}", "取得用戶詳情")
        .tag("User")
        .summary("依據 User ID 獲取用戶資料")
        .param("id", "使用者唯一 ID", true, "path", "integer")
        .response(200, "成功取得用戶資訊", "application/json")
        .handle([](const httplib23::Request& req, httplib23::Response& res) {
            auto id = req.get_path_param("id").value_or("0");
            httplib23::log_info("Handling request for user ID: {}", id);
            res.set_json(std::format(R"({{"id":{}, "name":"Alice", "role":"Admin"}})", id));
        });

    // 4. 定義 POST API 並加入 RequestBody 元資料
    server.Post("/api/v1/users", "建立新用戶")
        .tag("User")
        .summary("新增使用者資料")
        .body(
            "建立用戶 JSON 負載",
            R"({"name": "Bob", "email": "bob@example.com"})",
            R"({"type": "object", "properties": {"name": {"type": "string"}, "email": {"type": "string"}}})",
            true
        )
        .response(201, "用戶建立成功", "application/json")
        .handle([](const httplib23::Request& req, httplib23::Response& res) {
            res.status = 201;
            res.set_json(R"({"status":"created"})");
        });

    httplib23::log_info("伺服器啟動於 http://127.0.0.1:8080");
    httplib23::log_info(" - Swagger UI 文件: http://127.0.0.1:8080/docs");
    httplib23::log_info(" - Scalar UI 文件 : http://127.0.0.1:8080/scalar");

    if (server.listen("127.0.0.1", 8080)) {
        std::cin.get();
        server.stop();
    }
    return 0;
}
```

---

## 跨平台編譯與建置 (Cross-Platform Compilation)

### 🪟 Windows (MSVC)
```cmd
cl.exe /std:c++latest /W4 /WX /EHsc /utf-8 /Iinclude main.cpp ws2_32.lib /Fe:server.exe
build_and_test.bat
```

### 🐧 Linux (GCC / Clang)
```bash
# 1. epoll 引擎 (預設)
g++ -std=c++23 -O2 -pthread main.cpp -Iinclude -o server
./server --test-mode

# 2. io_uring 引擎 (Linux 原生系統呼叫零相依)
g++ -std=c++23 -O2 -pthread -DHTTPLIB23_USE_IO_URING=1 main.cpp -Iinclude -o server_uring
./server_uring --test-mode
```

### 🍎 macOS (AppleClang)
```bash
clang++ -std=c++23 -O2 main.cpp -Iinclude -o server
./server --test-mode
```

---

## 詳細文檔目錄 (Documentation)

請參考 [`docs/`](docs/) 目錄查看完整的說明文件：

- 📘 [快速入門與跨平台建置指南 (含 C++11~23 多標準指引)](docs/getting_started.md)
- 📙 [Server API 介面與 Async Logger 說明](docs/server_api.md)
- 📗 [Client API 介面與高韌性退避重試說明](docs/client_api.md)
- 📙 [OpenAPI 3.0.3, Swagger UI & Scalar UI 整合說明](docs/openapi_scalar.md)
- 🔬 [跨平台系統架構 (IOCP / epoll / io_uring / kqueue)](docs/architecture.md)
- 📊 [極限效能基準測試報告 (vs ASP.NET Core & FastAPI)](benchmark/BENCHMARK_REPORT.md)

---

## 授權 (License)

本專案採用 [MIT License](LICENSE) 授權。
