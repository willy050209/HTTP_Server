# 跨平台系統架構與高併發設計 (Cross-Platform Architecture & Concurrency Design)

`httplib23` 採用現代 C++ 標準語法與 **零外部相依 (Zero Dependencies)** 原則，支援跨 **C++23、C++20、C++17、C++14 與 C++11** 全面向下相容。底層針對 Windows、Linux 與 macOS 平台提供基於 OS 內核最高效能的多路復用 (I/O Multiplexing) 架構。

---

## 1. 全局系統架構圖 (Cross-Platform System Architecture Diagram)

```mermaid
flowchart TD
    subgraph Client Layer
        C1[HTTP Client 1]
        C2[HTTP Client 2]
        CN[HTTP Client N]
    end

    subgraph OS Kernel Multiplexer Engines
        IOCP["Windows IOCP (AcceptEx Pool / Skip-On-Success / TransmitFile)"]
        EPOLL["Linux epoll (Per-Core SO_REUSEPORT / EPOLLOUT / eventfd / sendfile)"]
        IO_URING["Linux io_uring Proactor (Multishot Accept / PBufRing / GETEVENTS)"]
        KQUEUE["macOS kqueue (Per-Core / EVFILT_WRITE / EVFILT_USER / sendfile)"]
    end

    subgraph Compatibility Layer - httplib23::compat
        CompatTypes["compat::string_view / compat::span / compat::expected / compat::optional"]
        CompatTools["compat::source_location / compat::from_chars / compat::format / compat::println"]
        Standards["C++23 Native / C++20 Polyfill / C++17 Polyfill / C++14-11 Polyfill"]
    end

    subgraph httplib23 Engine
        NetworkCtx["NetworkContext RAII (WSAStartup / SIGPIPE Ignore)"]
        Listener["Dual-Stack TCP Listener (IPv4 / IPv6 getaddrinfo)"]
        SessionMgr["ConnectionSession & SessionPool (rx_buffer shrink, Watchdog, Drain)"]
        ThreadPoolEngine["ThreadPool Engine (Bounded Queue 10,000 tasks)"]
        RadixRouter["Zero-Alloc Compressed Radix Tree Router ({id} / :id)"]
        DocGenerator["OpenAPI 3.0.3 Spec + Swagger UI + Scalar UI (XSS Escaped)"]
    end

    subgraph Logging Subsystem
        LogProducers["Worker Threads (Producer, Per-Sec TS Cache)"]
        LogQueue["Double-Buffered Buffers (swap batch fwrite)"]
        LogConsumer["Background Consumer Thread"]
        LogSinks["Default Console / Custom User Sink Callback"]
    end

    C1 & C2 & CN -->|TCP Connection| Listener
    Listener -->|Register Sockets| IOCP & EPOLL & IO_URING & KQUEUE
    IOCP & EPOLL & IO_URING & KQUEUE -->|Dispatched Events| ThreadPoolEngine
    ThreadPoolEngine --> SessionMgr
    SessionMgr --> RadixRouter
    RadixRouter --> DocGenerator

    ThreadPoolEngine -->|Zero-Overhead Check & Push| LogProducers
    LogProducers --> LogQueue
    LogQueue --> LogConsumer
    LogConsumer --> LogSinks
```

---

## 2. 跨平台多路復用抽象層 (Platform Abstraction & IOMultiplexer)

`httplib23` 透過條件編譯與介面抽象化達成跨平台相容，底層不引入任何第三方網路函式庫：

### 2.1 平台 Socket 抽象層 (Platform Abstraction Layer)
- **統一型態別名**：`socket_t` (`SOCKET` on Windows, `int` on POSIX)。
- **統一無效通訊埠**：`invalid_socket` (`INVALID_SOCKET` on Windows, `-1` on POSIX)。
- **統一錯誤代碼取得**：`get_last_socket_error()` (`WSAGetLastError()` on Windows, `errno` on POSIX)。
- **統一非阻塞模式設定**：`set_nonblocking(socket_t s)` (`ioctlsocket(s, FIONBIO, &mode)` on Windows, `fcntl(s, F_SETFL, flags | O_NONBLOCK)` on POSIX)。
- **統一關閉函式**：`close_socket(socket_t s)` (`closesocket` on Windows, `close` on POSIX)。

### 2.2 平台多路復用引擎實作 (Platform Engines)
- **🪟 Windows (IOCP)**:
  - 呼叫 `CreateIoCompletionPort` 建立 completion port，並搭配 32 槽位非同步 `AcceptEx` 連線池與 `SO_UPDATE_ACCEPT_CONTEXT` 消除阻塞式 accept 執行緒。
  - 透過 `OverlappedHeader`（避免 `CONTAINING_RECORD` UBSan UB）、`IoContext::owner` 擁有權參考、`CancelIoEx` 與 `m_pending_io` 排空機制保障高併發生命週期安全。
  - 啟用 `FILE_SKIP_COMPLETION_PORT_ON_SUCCESS` 搭配迭代式 `WSARecv` / 序列化 `write_queue`（支援部分寫入續傳），並支援 `WSABUF[2]` Scatter-Gather 與 `LPFN_TRANSMITFILE` 零拷貝靜態檔案傳輸。
  - 導入 `SessionPool`（上限 1,024）降低高併發短連線下的配置與鎖競爭。
- **🐧 Linux (epoll - 預設引擎)**:
  - 封裝 `EpollMultiplexer`，採用水平觸發 `EPOLLIN`、按需註冊之 **`EPOLLOUT` 非同步寫入佇列**與 **`eventfd` 跨執行緒喚醒**。
- **🐧 Linux (io_uring - 原生零相依 Proactor 引擎)**:
  - 封裝 `IoUringProactor`（`src/detail/io_uring_proactor.hpp`），完全無須 `liburing`，直接透過原生系統呼叫 `__NR_io_uring_setup`、`__NR_io_uring_enter` 與 `__NR_io_uring_register`。
  - 支援 **`IORING_ACCEPT_MULTISHOT`**（舊核心自動退回單次 accept）、**Tier 1 `IORING_REGISTER_PBUF_RING` Provided Buffer Ring**（自動退回 `IORING_OP_PROVIDE_BUFFERS` 與每連線緩衝區）、非同步 `IORING_OP_SEND` / `IORING_OP_WRITEV`、`sendfile()` `POLLOUT` 續傳、`eventfd` 喚醒與 **`IORING_ENTER_GETEVENTS` 核心阻塞等待**（零 sleep 輪詢）。
  - 以 `conn_id` 標記 `user_data` 防止 UAF 與 FD 重用競爭；若核心不支援或受限，自動無縫回退至 `EpollMultiplexer`。
- **🍎 macOS (kqueue)**:
  - 封裝 `KqueueMultiplexer`，支援 `EVFILT_READ`、按需 `EVFILT_WRITE` 與 `EVFILT_USER` 跨執行緒喚醒，以及原生 `sendfile()` 零拷貝靜態檔。
- **POSIX Shared-Nothing 多 Reactor 與共通強化（Linux & macOS）**:
  - 透過 `Server::set_reactor_threads(n)` 啟動 N 個無共享 `PosixReactor` 執行緒；當 `port > 0` 且支援 `SO_REUSEPORT` 時各自綁定獨立監聽 Socket（`port == 0` 或不支援時自動退回單一 Acceptor round-robin 派發）。
  - 每個 Reactor 獨佔管理自身的 `sessions` 雜湊表、跨執行緒寫入佇列（供 SSE / WebSocket 工作執行緒安全派發）與每核閒置逾時 Watchdog，徹底消除全域 `m_session_mutex` 爭搶。
  - 非阻塞 `WriteChunk` 佇列透過 `writev()` 部分寫入續傳與 `sendfile()` 零拷貝傳輸，並保護 `close_after` 回應完整送出後才執行 `shutdown` / `close`。
- **可選式 TLS 與壓縮擴充（預設關閉、維持零外部相依）**:
  - **`-DHTTPLIB23_ENABLE_TLS=1`**：`src/detail/tls.hpp` 實作雙後端（Windows 原生 Schannel / POSIX OpenSSL），記憶體 BIO / 緩衝區模式統一相容 IOCP、epoll、kqueue 與 io_uring Proactor，涵蓋 HTTPS Keep-Alive、SSE 與 `wss://`。
  - **`-DHTTPLIB23_ENABLE_ZLIB=1` / `-DHTTPLIB23_ENABLE_ZSTD=1`**：`src/detail/compression.hpp` 實作 RFC 7231 `Accept-Encoding` q-value 協商回應壓縮（`Server::UseAfter` / `enable_compression`）。

---

## 3. 跨 C++ 標準向下相容架構 (Multi-Standard Compatibility: C++11~C++23)

為了讓舊版企業專案與最新 C++ 標準專案皆能無痛接入，`httplib23` 於 `namespace httplib23::compat` 中實作了零開銷抽象相容層：

| C++ 標準 | 特性相容方案 |
| :--- | :--- |
| **C++23 (`/std:c++latest` / `-std=c++23`)** | 原生採用 `std::expected`、`std::print`、`std::string_view`、`std::span` 等最新特性。 |
| **C++20 (`/std:c++20` / `-std=c++20`)** | 原生採用 `std::format`、`std::source_location`、Concepts，錯誤處理採用 `compat::expected`。 |
| **C++17 (`/std:c++17` / `-std=c++17`)** | 原生採用 `std::string_view`、`std::optional`，日誌自動切換為編譯器內建 `__builtin_FILE()` / `__builtin_LINE()`。 |
| **C++14 / C++11 (`/std:c++14` / `-std=c++11`)** | 啟用零拷貝 `compat::string_view`、`compat::optional`、`compat::from_chars` 及 stream 格式化器，維持 100% 相同高效能核心。 |

所有標準下統一導出別名：
```cpp
using string_view = compat::string_view;
template<typename T, typename E = std::string>
using expected = compat::expected<T, E>;
template<typename T>
using optional = compat::optional<T>;
using source_location = compat::source_location;
```

---

## 4. TCP 封包黏包/拆包、Pipelining 與 RFC 7230 支援

- **ConnectionSession 狀態機**:
  - 每個 Socket 維護獨立累積緩衝區 `rx_buffer` (Cumulative Buffer)。
  - 解析 HTTP 請求行、標頭與 `Content-Length`，直到補滿完整 Request 後自 `rx_buffer` 提離並丟入 `ThreadPool` 處理。
- **HTTP Pipelining 迴圈**:
  - 採用 `while` 迴圈檢查 `rx_buffer`，若單一 TCP 封包包含多筆連續請求（Pipelined Requests），可在一批次中連續解析並派發，解決傳統 HTTP 連線滯留問題。
- **HTTP/1.1 完整語意支援**:
  - **RFC 7230 Chunked Transfer Encoding**：Client 與 Server 端皆採增量式 `ChunkedDecoder` / `encode_chunk` 處理。
  - **`Expect: 100-continue`**：驗證標頭合法後立即回送 `100 Continue`。
  - **`HEAD` 自動略過 Body**：可透明共用 `GET` 路由處理器並於傳輸層自動省略 Body。
  - **`Range` 斷點續傳與零拷貝**：支援 `206 Partial Content` / `416 Range Not Satisfiable`，Windows 端透過 `LPFN_TRANSMITFILE` 零拷貝傳送檔案區段。
- **協定層安全防禦與生產韌性**:
  - **Request Smuggling 防護**：同時出現 `Content-Length` 與 `Transfer-Encoding`，或衝突／非法 `Content-Length` 時立即拒絕並回傳 `400`。
  - **邊界限制 (`ServerLimits`)**：URI 長度超限 (`414`)、標頭數量超限 (`431`)、標頭／主體大小超限 (`413`)。
  - **高水位緩衝區縮容**：大請求完成後若 `rx_buffer` 為空且容量超過 `rx_buffer_shrink_threshold`，自動釋放回 4 KB。
  - **背壓與優雅排空 (Graceful Drain)**：超出 `max_connections` 立即回傳 `503 Service Unavailable`；`stop(drain_timeout)` 先停止接收新連線並等待進行中請求完成後再回收資源。
- **Slowloris 慢速攻擊防禦 (Watchdog)**:
  - 每個 Session 維護以 `std::atomic<int64_t>` 記錄的 `last_active_ms` 毫秒時間戳。
  - 背景 Watchdog 執行緒每隔 2 秒巡檢所有連線，一旦連線閒置超過 15 秒 (`CONNECTION_TIMEOUT`) 即強制中斷連線。

---

## 5. 極限效能與記憶體模型分析 (Benchmark Insights)

在標準硬體與 50 併發滿載環境下，`httplib23` 展現了原生 C++ 的極致效能：

| 指標 | httplib23 (C++23 IOCP) | ASP.NET Core (.NET 10) | FastAPI (Python 3.12) |
| :--- | :---: | :---: | :---: |
| **Plaintext 吞吐量** | **111,448+ RPS** | 80,972 RPS | 2,741 RPS |
| **JSON Serialization** | **105,658+ RPS** | 76,845 RPS | 2,882 RPS |
| **p50 延遲 (中位數)** | **0.39 ms** | 0.48 ms | 16.62 ms |
| **p99 延遲 (尾端延遲)** | **0.89 ms** | 3.66 ms | 27.53 ms |
| **滿載記憶體 (RSS)** | **10.5 MB** | 80.8 MB (7.7x) | 63.7 MB (6.1x) |

### 關鍵效能優勢
1. **零 GC 停頓 (Zero GC Pauses)**：全生命週期採用 RAII 棧分配與固定 8KB 連線緩衝區，p99 尾端延遲穩定在 1ms 以內。
2. **Scatter-Gather I/O**：Windows 使用 `WSABUF[2]` / `TransmitFile`，POSIX 使用續傳式 `writev`，Header 與 Body 免拼接一次送出。
3. **Keep-Alive 高速路徑**：連線重用無須重複建立 TCP 三方交握與銷毀 Session。

### v2 擴展基準測試 (`benchmark/runner/bench_extended.cpp`, Windows MSVC IOCP)

| 測試維度 | 吞吐量 | p50 延遲 | p99 延遲 |
| :--- | :---: | :---: | :---: |
| **1,000 併發 Keep-Alive** | **70,104 RPS** | 0.106 ms | 0.180 ms |
| **64 KB Payload 傳輸** | **495.7 MB/s** | — | — |
| **1 MB Payload 傳輸** | **358.4 MB/s** | — | — |
| **HTTP/1.1 Pipelining (x16)** | **80,281 RPS** | — | — |

---

## 6. 非同步日誌引擎 (Asynchronous Logging Subsystem)

- **雙緩衝批次非同步模型 (Double Buffering)**:
  - Producer 執行緒寫入前端緩衝區後立即返回，Consumer 背景執行緒透過 `swap` 一次性交換整批緩衝區並批次 `fwrite` 輸出，大幅降低鎖競爭與 `fflush` 次數。
  - **每秒時間戳快取**：採用 `thread_local` 快取同秒內的日期時間格式化字串，避免每筆日誌重複呼叫 `localtime_s` / `strftime`。
  - **顯式刷新**：提供 `Logger::instance().flush()` 確保關鍵日誌即時落盤。
  - **極早期門檻過濾**: 提供 `DEBUG`, `INFO`, `WARN`, `ERROR`, `OFF`。當層級低於門檻或設為 `OFF` 時極早期 `return`，完全無字串格式化開銷。
- **無巨集 `source_location`**:
  - 透過 `log_location_fmt` 結構在呼叫端編譯期自動捕獲檔名與行號。
- **自訂 Sink**:
  - 支援 `set_sink` 註冊自訂 Callback Lambda，可將日誌非同步寫入檔案、syslog 或收集系統 (ELK/Loki)。

---

## 7. CI/CD、Fuzzing 與跨平台品質驗證

透過 GitHub Actions [`.github/workflows/ci.yml`](file:///D:/P/CPP/HTTP_Server/.github/workflows/ci.yml) 自動化構建矩陣：
- **Amalgamation Sync**: `python scripts/amalgamate.py --check` 確保 `src/detail/*.hpp` 與 `include/httplib23.hpp` 嚴格一致。
- **Windows**: MSVC 四標準矩陣 (C++23/20/17/14，`/W4 /WX`) + CMake/Ninja CTest。
- **Linux**: GCC/Clang 四標準矩陣（`epoll` & `io_uring`）+ Clang `ASan + UBSan + TSan` + 3 組 libFuzzer 目標。
- **macOS**: AppleClang（`kqueue` 引擎）。

### v2 核心架構升級重點
- **Windows IOCP 生命週期與效能**：`OverlappedHeader`（避免 `CONTAINING_RECORD` UBSan UB）、`IoContext::owner` 參考計數防護、`CancelIoEx`、序列化 `write_queue`（支援部分寫入續傳）、32 槽位 `AcceptEx` 池、`FILE_SKIP_COMPLETION_PORT_ON_SUCCESS` 迭代式完成迴圈、`LPFN_TRANSMITFILE` 零拷貝傳輸、`SessionPool` 物件回收池。
- **路由與日誌熱路徑**：路徑壓縮 Radix Tree（`match_views` 零堆積配置）、`is_transparent` `HeaderMap`、雙緩衝批次非同步 `Logger` 與 `thread_local` 每秒時間戳快取。
- **Linux 追蹤 Issues**：`#3` (`writev`/`EPOLLOUT`)、`#7` (Multi-Reactor)、`#6` (`io_uring` Proactor)、`#4` (`sendfile` & Linux 基準壓測)。
