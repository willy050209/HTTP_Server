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
- 🧱 **模組化開發＋單檔打包 (`src/detail/*.hpp` + `scripts/amalgamate.py`)**: 原始碼拆分為 18 個獨立模組（含 `io_uring_proactor.hpp`、`compression.hpp`、`tls.hpp`），一鍵打包發行單一標頭 `include/httplib23.hpp`（CI 透過 `--check` 驗證一致性）。
- 🛡️ **P0 穩定性與記憶體安全**: Windows IOCP 透過 `OverlappedHeader`（UBSan 零違規）、`IoContext::owner` 生命週期防護、`CancelIoEx` 與每連線序列化 `write_queue`（支援部分寫入續傳），徹底消除 UAF 與管線覆寫。
- ⚡ **P1 系統級效能優化**:
  - **零配置壓縮 Radix Tree 路由**（`match_views` + 靜態優先回溯）與 C++20 `is_transparent` `HeaderMap`。
  - **Windows IOCP `AcceptEx` 連線池**（32 槽位）、`FILE_SKIP_COMPLETION_PORT_ON_SUCCESS` 迭代式完成迴圈與 **`SessionPool` 物件池**。
  - **Double-Buffered Batch Async Logger**: O(1) 雙緩衝交換、`thread_local` 每秒時間戳快取、整批 `fwrite` 輸出與 `Logger::flush()`。
- 🔒 **安全性與生產韌性**:
  - 拒絕 CL+TE 並存與衝突/非法 `Content-Length`（`400`，防範 Request Smuggling）。
  - 可配置 `ServerLimits`（`max_uri_length` → `414`、`max_header_count` → `431`、`rx_buffer` 高水位縮容至 4 KB）。
  - `max_connections` 背壓防護（`503 Service Unavailable`）與優雅排空 `stop(drain_timeout)`。
  - Swagger/Scalar UI HTML/JS XSS 跳脫與 OpenAPI RFC 8259 JSON 語法驗證回退。
- 🌐 **P2 完整 HTTP/1.1 與即時串流**:
  - RFC 7230 `Transfer-Encoding: chunked` 增量解碼/編碼、`Expect: 100-continue`、`HEAD` 自動略過主體（共用 `GET` 路由）、HTTP `Range`（`206`/`416`）與 **Windows `TransmitFile` 零拷貝靜態檔傳輸**。
  - **IPv6 與雙棧 (`::` + `IPV6_V6ONLY=0`)**。
  - **Client Keep-Alive 連線池**、可配置 connect/read/write 逾時、Chunked 解碼與智慧冪等指數退避重試。
  - **SSE (`Server::Sse` + `SseWriter`)** 與 **WebSocket RFC 6455 (`Server::Ws`)**（純 C++ SHA-1/Base64、Ping/Pong、Close 交握）。
  - 內建生產中介層工廠：`make_cors_middleware`、`make_rate_limiter_middleware`（Token Bucket `429`）、`make_static_files_middleware`（防路徑穿越）。
- 📦 **P3 工程生態系**: `CMakeLists.txt`（匯出 `httplib23::httplib23` `INTERFACE` target，支援 FetchContent / vcpkg）、`CMakePresets.json`、3 組 **libFuzzer** 模糊測試目標（`fuzz/`）、CI Sanitizer/4 標準矩陣與擴展基準壓測 `benchmark/runner/bench_extended.cpp`。

### v2.1 跨平台擴展基準測試實測（`bench_extended.cpp`）

| 平台 / 引擎 | 併發 Keep-Alive | p50 / p99 延遲 | 1 MB `sendfile` / 負載 | Pipelining (16×4) |
| :--- | :---: | :---: | :---: | :---: |
| **Windows IOCP** (1,000 conns) | **70,104 RPS** | 0.106 / 0.180 ms | 495.7 MB/s (64 KB) | 80,281 RPS |
| **WSL2 x86_64 `epoll SO_REUSEPORT` (4 reactors)** | **168,723 RPS** | **0.037 / 0.166 ms** | **6,937.7 MB/s** (tmpfs) | **385,236 RPS** |
| **WSL2 x86_64 `io_uring` Proactor (1 reactor)** | 75,432 RPS | 0.099 / 0.239 ms | 5,674.9 MB/s (mem) | 98,109 RPS |
| **Pi 5 ARM64 `epoll SO_REUSEPORT` (4 reactors)** | **181,726 RPS** | **0.023 / 0.218 ms** | **4,429.9 MB/s** | **294,547 RPS** |
| **Pi 5 ARM64 `io_uring` Proactor (1 reactor)** | 108,386 RPS | 0.070 / **0.089 ms** | 1,876.9 MB/s (mem) | 166,958 RPS |

### 已完成之 v2.1 Linux 引擎與選配功能（Issues #2–#7）
- ✅ `#3` POSIX 非阻塞 `writev` 部分寫入續傳與 `EPOLLOUT` / `EVFILT_WRITE` 寫入佇列（含 `close_after` 防截斷）
- ✅ `#7` POSIX Shared-Nothing Per-Core Multi-Reactor（`SO_REUSEPORT` + `port == 0` round-robin 回退）
- ✅ `#6` Linux `io_uring` 真 Proactor 升級（multishot accept、`IORING_REGISTER_PBUF_RING`、`IORING_ENTER_GETEVENTS`）
- ✅ `#4` POSIX 零拷貝 `sendfile()`、Linux ASan/UBSan/TSan 驗證與 WSL2 / Raspberry Pi 5 基準測試報告
- ✅ `#5` 選配 gzip/zstd 壓縮中介層（`-DHTTPLIB23_ENABLE_ZLIB` / `-DHTTPLIB23_ENABLE_ZSTD`）
- ✅ `#2` 選配雙後端 TLS 傳輸層（`-DHTTPLIB23_ENABLE_TLS`，Windows Schannel / POSIX OpenSSL，HTTPS/SSE/`wss://`）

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

### 🪟 Windows (MSVC / CMake)
```cmd
:: 四標準矩陣編譯與測試（輸出至 build/）
build_and_test.bat

:: CMake + Ninja（支援 FetchContent 與 vcpkg）
cmake -S . -B build/cmake-msvc -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/cmake-msvc
ctest --test-dir build/cmake-msvc --output-on-failure

:: 重新產生發行用單一標頭
python scripts/amalgamate.py
python scripts/amalgamate.py --check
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
