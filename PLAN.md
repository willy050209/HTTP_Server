# C++23 Modern Light-weight High-Concurrency Single-Header HTTP Library (`httplib23.hpp`)

## 專案目標 (Project Objective)
建立一個基於 C++23 並全面向下相容 C++20 / C++17 / C++14 / C++11 的輕量化、極限高併發、零外部相依性 (Zero-dependency)、單檔包含 (Single-header `httplib23.hpp`) 的現代化 HTTP Server & Client 函式庫。同時整合自動化 OpenAPI 3.0.3 Spec 產生、Swagger UI 與 Scalar API Documentation 雙互動式網頁介面。

---

## 真實系統架構設計 (Real Architecture Overview)
1. **單檔結構 (Single-header design)**: 全部位於 `httplib23.hpp` 標頭檔中，採用 `namespace httplib23` 隔離。
2. **跨平台原生高效能多路復用引擎 (I/O Multiplexer Engine)**:
   - **Windows**: 原生 IOCP (I/O Completion Ports) 搭配固定 8KB 緩衝區與雙緩衝 `WSABUF[2]` Scatter-Gather I/O。
   - **Linux**: 預設採用 Level-Triggered `epoll`；亦支援零外部相依原生系統呼叫之 `io_uring` 引擎 (`-DHTTPLIB23_USE_IO_URING=1`)，具備自動無縫回退至 epoll。
   - **macOS**: 原生 `kqueue` (`EVFILT_READ`) 搭配 POSIX `writev` 集中散佈 I/O。
3. **跨標準向下相容層 (`httplib23::compat`)**:
   - 支援 C++23、C++20、C++17、C++14、C++11。
   - 提供 `compat::string_view`、`compat::span`、`compat::expected`、`compat::optional`、`compat::source_location`、`compat::from_chars` 及 stream/template 格式化支援。
4. **現代 Fluent API 與 Path Router**:
   - 支援 `svr.Get(...)`, `svr.Post(...)`, `svr.Put(...)`, `svr.Delete(...)`, `svr.Patch(...)`, `svr.Options(...)`, `svr.Head(...)`。
   - Fluent API 鏈式宣告 API 元資料（`tag`, `summary`, `description`, `param`, `body`, `response`, `handle`）。
   - 動態路徑參數解析（相容 `{id}` 與 `:id` 語法）。
   - 全域例外保護（Route Handler 拋出例外時自動回應 500 Internal Server Error）。
5. **雙文件系統與 OpenAPI 3.0.3 產生器 (Swagger UI & Scalar UI)**:
   - 自動將所有註冊之 Routes 轉換為合規之 OpenAPI 3.0.3 JSON 規格（含 `RequestBodyMeta`、Parameters 與 Responses）。
   - `/openapi.json`：OpenAPI 3.0.3 Spec JSON 端點。
   - `/docs`：Swagger UI v5 互動式測試介面。
   - `/scalar`：Scalar API Reference 現代化網頁介面。
   - 支援全域停用 (`enable_docs`) 或單獨開關 (`enable_swagger`, `enable_scalar`) 與路徑自訂。
6. **非同步日誌子系統 (Producer-Consumer Logger Engine)**:
   - 雙核佇列模型：Worker Thread 零開銷寫入佇列，背景獨立 Consumer 執行緒批次輸出。
   - 支援 `DEBUG`, `INFO`, `WARN`, `ERROR`, `OFF` 門檻過濾，設為 OFF 或未達門檻時極早期 return 零開銷。
   - 零巨集編譯期擷取檔名與行號（`std::source_location` / `__builtin_FILE`）。
   - 支援自訂 Sink 回調（串接檔案或 ELK/Loki）。
7. **高韌性 HTTP Client**:
   - 支援 `Get`, `Post`, `Put`, `Delete` 及底層 `send_request`。
   - 智慧 URL 解析（支援完整 URL、Host:Port 萃取、子路徑截斷）。
   - 快速 `inet_pton` IP 快取解析與 `getaddrinfo` 雙軌域名解析。
   - 25 次漸進式退避重試（Backoff Retry，2ms ~ 50ms），抵禦短暫網路抖動。
   - 回傳型別為 `expected<Response, std::string>`，零例外型別安全。

---

## 任務拆分與進度追蹤 (Task Breakdown & Progress Tracking)

### [x] Phase 1: 專案基礎與基礎元件開發 (Infrastructure & Base Components)
- [x] 1.1 初始化 Git 儲存庫與 MSVC 編譯測試腳本 (`build_and_test.bat`)
- [x] 1.2 建立核心數據結構與 Util 模組（StatusCode, HeaderMap, MIME types, URI Parser, Query String Parser）
- [x] 1.3 實作 Request / Response 封裝物件 (含 CRLF 注入過濾)

### [x] Phase 2: IOCP 網路引擎與 Socket 抽象層 (IOCP & Socket Core Engine)
- [x] 2.1 WinSock2 初始化與原生 Socket/IOCP 封裝 (`IoCompletionPort`, Socket Wrapper)
- [x] 2.2 實作 Thread Pool Worker 事件驅動循環 (GetQueuedCompletionStatus)
- [x] 2.3 實作 HTTP/1.1 串流解析器與 Session 狀態機

### [x] Phase 3: Server 端與 Router / Fluent API 實作 (HTTP Server & Modern Router)
- [x] 3.1 實作核心 Radix/Path Router，支援精確匹配與動態路徑參數 (`/users/{id}`)
- [x] 3.2 實作 Fluent Route Metadata API (`tag`, `summary`, `param`, `response`, `description`, `handle`)
- [x] 3.3 實作 Middleware 鏈式處理解析 (CORS, Request Logger, Error Handler)
- [x] 3.4 實作 Server 主循環、Keep-Alive 超時管理與優雅關閉 (Graceful Shutdown)

### [x] Phase 4: 自動化 API 文件生成 (OpenAPI 3.0 & Scalar UI Integration)
- [x] 4.1 實作 Route Metadata -> OpenAPI 3.0 JSON 轉換器
- [x] 4.2 內建路由 `/openapi.json` 與 `/docs` (Scalar UI) HTML Rendering 服務

### [x] Phase 5: HTTP Client 實作 (HTTP Client Engine)
- [x] 5.1 實作 `httplib23::Client` Socket 建立與連線處理
- [x] 5.2 實作 HTTP Request 送出與 Response 接收/解析器 (回傳 `expected<Response, std::string>`)

### [x] Phase 6: 自動化測試與品質驗證 (Comprehensive Testing & Quality Assurance)
- [x] 6.1 單元測試 (Unit Tests) 與 500 次併發壓測
- [x] 6.2 MSVC 最高警告等級編譯無警告 (`/W4 /WX`) 與 CRT 記憶體洩漏檢測

### [x] Phase 7: 跨平台多路復用擴展 (Linux epoll & macOS kqueue)
- [x] 7.1 實作 Linux `EpollMultiplexer` (Level-Triggered `EPOLLIN`)
- [x] 7.2 實作 macOS `KqueueMultiplexer` (`EVFILT_READ` + `kevent`)
- [x] 7.3 建置 GitHub Actions 跨平台 CI 構建矩陣 (`ci.yml`)

### [x] Phase 8: 非同步日誌系統實作 (Producer-Consumer Async Logger)
- [x] 8.1 實作 `httplib23::Logger` 雙核執行緒模型與執行緒安全佇列
- [x] 8.2 支援 `DEBUG`, `INFO`, `WARN`, `ERROR`, `OFF` 門檻過濾與自訂 Sink 回調
- [x] 8.3 結合 `std::source_location` 實現零巨集編譯期檔名與行號捕獲

### [x] Phase 9: 雙 API 文件系統升級 (Swagger UI & Scalar UI)
- [x] 9.1 支援 Swagger UI (`/docs`) 與 Scalar UI (`/scalar`) 雙互動介面
- [x] 9.2 提供 `DocOptions`、`enable_swagger` 與 `enable_scalar` 獨立控制

### [x] Phase 10: Linux 原生系統呼叫零相依 `io_uring` 引擎實作
- [x] 10.1 封裝 `IoUringMultiplexer`，直接呼叫 `__NR_io_uring_setup` 與 `__NR_io_uring_enter`
- [x] 10.2 支援 `-DHTTPLIB23_USE_IO_URING=1` 編譯旗標與自動 epoll fallback 機制

### [x] Phase 11: 極限效能優化與基準測試 (108,000+ RPS Performance Suite)
- [x] 11.1 實作 Keep-Alive 快路徑、零配置嵌入緩衝區與 Scatter-Gather I/O
- [x] 11.2 支援 RFC 7230 Chunked Transfer Encoding 解析
- [x] 11.3 建立多框架基準測試套件 (`benchmark/`)，達成 108,000+ RPS 與 10.5 MB RSS 極限效能

### [x] Phase 12: 跨 C++ 標準向下相容架構 (Multi-Standard C++11~23)
- [x] 12.1 實作 `httplib23::compat` 相容層 (polyfills: string_view, span, expected, optional, source_location)
- [x] 12.2 建立 MSVC 四標準測試矩陣腳本 (`build_and_test.bat`)

### [x] Phase 13: OpenAPI 3.0.3 RequestBody 規格增強
- [x] 13.1 新增 `RequestBodyMeta` 結構與 `FluentRoute::body(...)` 鏈式方法
- [x] 13.2 支援 JSON Schema、範例 Example 產生與合法 JSON 括號配對健全檢查

### [x] Phase 14: 歷史 Log 審計、真實架構校準與 API 文件全面更新
- [x] 14.1 審計歷史 30+ 筆 Git Commit 與 2,900+ 行原始碼真實架構
- [x] 14.2 全面更新 `docs/architecture.md`、`docs/server_api.md`、`docs/client_api.md`、`docs/getting_started.md`、`README.md` 與 `PLAN.md`
- [x] 14.3 通過 C++23、C++20、C++17、C++14/11 全標準自動化測試驗證

### [x] Phase 15: v2.1 Linux I/O 引擎、壓縮中介層、雙後端 TLS 與跨平台實測（Issues #2–#7）
- [x] 15.1 Issue #3：POSIX 非阻塞 `writev` 寫入佇列、`EPOLLOUT`/`EVFILT_WRITE`、`eventfd`/`EVFILT_USER` 與 `close_after` 防截斷
- [x] 15.2 Issue #7：Shared-Nothing 每核心 `PosixReactor` 與 `SO_REUSEPORT`（含 `port == 0` round-robin 回退）
- [x] 15.3 Issue #6：零相依 Linux `IoUringProactor`（multishot accept、Tier 1 `IORING_REGISTER_PBUF_RING`、`IORING_ENTER_GETEVENTS`）
- [x] 15.4 Issue #5：可選式 gzip/zstd 壓縮中介層（`Server::UseAfter`、`enable_compression`、RFC 7231 q-value 協商）
- [x] 15.5 Issue #2：可選式雙後端 TLS 傳輸層（Windows Schannel / POSIX OpenSSL，HTTPS/Keep-Alive/SSE/`wss://`）
- [x] 15.6 Issue #4：POSIX 零拷貝 `sendfile()`、WSL2/Pi 5 基準測試、Sanitizers、libFuzzer、CMake/CI 擴充與文件更新

### [x] Phase 15: v2 路線圖（P0–P3 Windows／跨平台實作與生態系建設）
- [x] 15.1 建立 Linux 專屬與選配功能 GitHub Issues（`#2`–`#7`），建立新分支與 PR `#8`
- [x] 15.2 模組化拆分 `src/detail/*.hpp`（15 個模組）＋ `scripts/amalgamate.py --check`
- [x] 15.3 **P0 穩定性**：`OverlappedHeader`（UBSan 零違規）、`IoContext::owner`、`CancelIoEx`、序列化 `write_queue` 與部分寫入續傳
- [x] 15.4 **P1 效能**：零配置壓縮 Radix Tree 路由、透明 `HeaderMap`、`AcceptEx` 連線池、`FILE_SKIP_COMPLETION_PORT_ON_SUCCESS`、`SessionPool`、Double-Buffered Batch Async Logger
- [x] 15.5 **安全性與生產韌性**：CL+TE 防護、`ServerLimits`（414/431/413）、`rx_buffer` 高水位縮容、`503` 背壓、優雅排空 `stop(timeout)`、Swagger/Scalar XSS 跳脫、OpenAPI RFC 8259 JSON 驗證
- [x] 15.6 **P2 HTTP/1.1 與串流**：Chunked 編解碼、`Expect: 100-continue`、`HEAD` 自動略過 Body、`Range` 206/416、`TransmitFile` 零拷貝、IPv6 雙棧、Client Keep-Alive 連線池/逾時/智慧重試、SSE、WebSocket RFC 6455、CORS/RateLimiter/StaticFiles 中介層
- [x] 15.7 **P3 工程生態**：`CMakeLists.txt`、`CMakePresets.json`、3 組 libFuzzer 目標（各 50,000 runs 零崩潰）、CI Sanitizer 矩陣與 `benchmark/runner/bench_extended.cpp`

---

## 測試規劃與結果 (Test Results)
1. **編譯測試**: 使用 MSVC 最高警告等級 `/W4 /WX` 在 C++23、C++20、C++17、C++14/11 四標準下編譯無警告無錯誤。(100% 通過)
2. **功能性測試**: 路由匹配、動態路徑變數、OpenAPI 3.0.3 Spec 產生、RequestBody 格式、Swagger/Scalar UI 頁面產生、非同步 Logger。(100% 通過)
3. **高併發測試**: 30 執行緒 x 10 請求高併發整合壓測 100% 成功回應。(100% 通過)
4. **極限基準測試**: 吞吐量突破 115,000 RPS，p99 延遲 < 0.9ms，滿載記憶體恆定 10.5 MB。(100% 通過)
