# 快速入門與跨平台建置指南 (Getting Started)

本指南引導您在 **Windows**, **Linux** 與 **macOS** 平台上，使用 **C++23、C++20、C++17、C++14 或 C++11** 編譯並建置 `httplib23` 高效能 HTTP 伺服器與非同步日誌服務。

---

## 1. 系統需求與編譯器支援 (Prerequisites)

| 作業系統 | 支援標準 | 需求編譯器 | 原生多路復用引擎 | 連結庫 |
| :--- | :--- | :--- | :--- | :--- |
| **Windows 10/11** | C++11 ~ C++23 | MSVC (VS 2022+ `/std:c++latest` ~ `/std:c++14`) | **IOCP** (I/O Completion Ports) | `ws2_32.lib` |
| **Linux (Ubuntu/Debian/RHEL)** | C++11 ~ C++23 | GCC 13+ 或 Clang 16+ (`-std=c++23` ~ `-std=c++11`) | **epoll** (預設) 或 **io_uring** (`-DHTTPLIB23_USE_IO_URING=1`) | `pthread` |
| **macOS (Intel/Apple Silicon)** | C++11 ~ C++23 | AppleClang 15+ 或 LLVM Clang (`-std=c++23` ~ `-std=c++11`) | **kqueue** (`EVFILT_READ`) | 原生 C++ 標準庫 |

---

## 2. 專案結構 (Project Layout)

`httplib23` 採用單檔包含 (Single-header) 設計，僅需將 `include/httplib23.hpp` 複製進您的專案中即可開箱即用：

```text
HTTP_Server/
├── .github/
│   └── workflows/
│       └── ci.yml            # 跨平台 GitHub Actions CI (Windows / Linux epoll & io_uring / macOS)
├── include/
│   └── httplib23.hpp        # 核心單一標頭檔 (Server, Client, Logger, Router, OpenAPI 產生器)
├── example/
│   └── multi_port_server.cpp # 多埠並行 HTTP 伺服器範例
├── src/
│   ├── detail/               # 15 個模組化標頭原始碼（Single Source of Truth）
│   └── test_runner.cpp       # 自動化綜合測試套件 (含 4 標準相容性、P0-P2 與併發壓測)
├── scripts/
│   └── amalgamate.py         # 自動合併 src/detail/ → include/httplib23.hpp（支援 --check）
├── fuzz/                     # 3 組 libFuzzer 目標 (HTTP Parser / Radix Router / URL+JSON)
├── cmake/
│   └── httplib23Config.cmake.in
├── CMakeLists.txt            # 匯出 httplib23::httplib23 INTERFACE target (FetchContent/vcpkg)
├── CMakePresets.json         # MSVC Release/Debug 與 Clang ASan/UBSan 預設組態
├── build/                    # 所有編譯產物輸出目錄 (.gitignore 已忽略)
├── benchmark/               # 極限效能基準測試套件 (vs ASP.NET Core & FastAPI)
│   ├── BENCHMARK_REPORT.md  # 基準測試完整分析報告
│   ├── build_all.bat        # 一鍵構建所有受測伺服器
│   └── runner/              # 高效能壓測執行器
├── docs/                    # 完整技術與 API 架構說明文件
├── build_and_test.bat       # Windows MSVC 四標準一鍵編譯與測試矩陣腳本
├── main.cpp                 # 預設 HTTP 伺服器進入點 (支援 --test-mode CI 參數)
├── httplib23.hpp            # 根目錄便利引入 Wrapper
├── README.md                # 專案概觀說明
└── LICENSE                  # MIT 授權條款
```

---

## 3. 最簡伺服器與日誌範例 (`main.cpp`)

```cpp
#include "httplib23.hpp"

int main() {
    // 1. 初始化非同步 Logger
    httplib23::Logger::instance().set_level(httplib23::LogLevel::INFO);
    httplib23::log_info("正在啟動 HTTP 伺服器...");

    httplib23::Server server;

    // 2. 註冊首頁 GET 端點
    server.Get("/", "Home Page")
        .handle([](const httplib23::Request&, httplib23::Response& res) {
            res.set_content("<h1>Welcome to httplib23!</h1>", "text/html; charset=utf-8");
        });

    // 3. 註冊 API GET 端點 (Fluent API 標註)
    server.Get("/api/v1/ping", "Health Ping")
        .tag("System")
        .summary("健康檢查端點")
        .response(200, "返回 pong", "text/plain")
        .handle([](const httplib23::Request&, httplib23::Response& res) {
            res.set_content("pong", "text/plain");
        });

    httplib23::log_info("伺服器監聽於 http://127.0.0.1:8080");
    httplib23::log_info(" - Swagger UI: http://127.0.0.1:8080/docs");
    httplib23::log_info(" - Scalar UI : http://127.0.0.1:8080/scalar");

    if (server.listen("127.0.0.1", 8080)) {
        std::cin.get(); // 按 Enter 停止
        server.stop();
    }

    return 0;
}
```

---

## 4. 跨平台編譯指令 (Cross-Platform Compilation)

### 🪟 1. Windows (MSVC)

開啟 **Developer Command Prompt for VS**：

- **C++23 編譯 (推薦)**:
  ```cmd
  cl.exe /std:c++latest /W4 /WX /EHsc /utf-8 /Iinclude main.cpp ws2_32.lib /Fe:server.exe
  ```
- **C++20 編譯**:
  ```cmd
  cl.exe /std:c++20 /W4 /WX /EHsc /utf-8 /Iinclude main.cpp ws2_32.lib /Fe:server.exe
  ```
- **C++17 編譯**:
  ```cmd
  cl.exe /std:c++17 /W4 /WX /EHsc /utf-8 /Iinclude main.cpp ws2_32.lib /Fe:server.exe
  ```
- **C++14 / C++11 編譯**:
  ```cmd
  cl.exe /std:c++14 /W4 /WX /EHsc /utf-8 /Iinclude main.cpp ws2_32.lib /Fe:server.exe
  ```

---

### 🐧 2. Linux (Ubuntu / Debian / RHEL GCC 或 Clang)

- **預設 epoll 引擎**:
  ```bash
  g++ -std=c++23 -O2 -pthread main.cpp -Iinclude -o server
  ./server
  ```
- **高效能 io_uring Proactor 引擎 (需 Linux Kernel 5.1+ / 建議 5.19+ 啟用 PBufRing)**:
  ```bash
  g++ -std=c++23 -O2 -pthread -DHTTPLIB23_USE_IO_URING=1 main.cpp -Iinclude -o server_uring
  ./server_uring
  ```
- **啟用選配 TLS (OpenSSL) 與 gzip/zstd 壓縮**:
  ```bash
  g++ -std=c++23 -O2 -pthread -DHTTPLIB23_ENABLE_TLS=1 -DHTTPLIB23_ENABLE_ZLIB=1 -DHTTPLIB23_ENABLE_ZSTD=1 main.cpp -Iinclude -lssl -lcrypto -lz -lzstd -o server_tls
  ```
  Windows MSVC 原生 Schannel TLS：
  ```cmd
  cl.exe /std:c++latest /W4 /WX /EHsc /utf-8 /DHTTPLIB23_ENABLE_TLS=1 /Iinclude main.cpp ws2_32.lib secur32.lib crypt32.lib advapi32.lib /Fe:server_tls.exe
  ```
- **向下相容 C++17 / C++11 模式**:
  ```bash
  g++ -std=c++17 -O2 -pthread main.cpp -Iinclude -o server_cpp17
  g++ -std=c++11 -O2 -pthread main.cpp -Iinclude -o server_cpp11
  ```

---

### 🍎 3. macOS (AppleClang / kqueue)

```bash
clang++ -std=c++23 -O2 main.cpp -Iinclude -o server
./server
```

---

### 🧩 4. CMake 整合 (`FetchContent` / `CMakePresets.json`)

```bash
# 使用預設組態建置並執行 CTest
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
```

或在外部專案的 `CMakeLists.txt` 中引入匯出的 `httplib23::httplib23` `INTERFACE` target：

```cmake
include(FetchContent)
FetchContent_Declare(
    httplib23
    GIT_REPOSITORY https://github.com/willy050209/HTTP_Server.git
    GIT_TAG master
)
FetchContent_MakeAvailable(httplib23)
target_link_libraries(your_app PRIVATE httplib23::httplib23)
```

---

### 🛡️ 5. 單檔打包檢查、Sanitizers 與 libFuzzer

```bash
# 修改 src/detail/*.hpp 後重新打包並驗證同步狀態
python scripts/amalgamate.py
python scripts/amalgamate.py --check

# Linux Clang ASan + UBSan / TSan
clang++ -std=c++23 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -pthread src/test_runner.cpp -Iinclude -o build/test_asan
clang++ -std=c++23 -O1 -g -fno-omit-frame-pointer -fsanitize=thread -pthread src/test_runner.cpp -Iinclude -o build/test_tsan

# libFuzzer 目標 (fuzz_http_parser / fuzz_router / fuzz_url_decoder)
clang++ -std=c++23 -O1 -g -fsanitize=fuzzer,address,undefined fuzz/fuzz_http_parser.cpp -Iinclude -o build/fuzz_http_parser
./build/fuzz_http_parser -runs=20000
```

---

## 5. 執行自動化測試矩陣 (Automated Test Suite)

### Windows 一鍵多標準測試
直接執行批次檔，自動以 MSVC 循序編譯並測試 C++23、C++20、C++17、C++14 四種標準：
```cmd
build_and_test.bat
```

### Linux / macOS 測試
```bash
# epoll 測試
g++ -std=c++23 -O2 -pthread src/test_runner.cpp -Iinclude -o test_runner
./test_runner

# io_uring 測試 (Linux)
g++ -std=c++23 -O2 -pthread -DHTTPLIB23_USE_IO_URING=1 src/test_runner.cpp -Iinclude -o test_runner_uring
./test_runner_uring
```

測試涵蓋項目（共 12 個測試套件）：
1. **Utility Pure Functions**: URL Encode/Decode、字串修剪、JSON 跳脫與語法驗證。
2. **Asynchronous Logger**: 雙緩衝批次輸出、`thread_local` 時間戳快取、層級門檻過濾、`flush()` 與自訂 Sink 回調。
3. **Router Matching**: 壓縮 Radix Tree 精確路由匹配、零配置視圖與動態路徑佔位符 (`{id}`, `:id`)。
4. **Client URL Parsing & Exceptions**: URL 前綴處理、Port 萃取、IPv6 方括號位址與異常處理。
5. **OpenAPI 3.0.3 Generator**: Spec 產生、`RequestBodyMeta` 格式驗證、JSON 語法驗證與 XSS 跳脫檢查。
6. **High-Concurrency Integration**: 伺服器與客戶端整合、Handler 例外自動捕捉 (500)、300 次高併發壓力測試。
7. **Doc Configuration**: Swagger UI、Scalar UI 獨立開啟與關閉驗證。
8. **P0 Stability**: 2.5 MB 大負載完整傳輸、HTTP/1.1 Pipelining（連續 10 筆）與高頻連斷壓測。
9. **Security & Production Resilience**: CL+TE Request Smuggling (`400`)、重複/非法 `Content-Length` (`400`)、`414`/`431`/`413` 邊界限制、`max_connections` `503` 背壓與優雅排空 `stop(timeout)`。
10. **HTTP/1.1 Semantics & `TransmitFile`**: 增量 Chunked 解碼、`Expect: 100-continue`、`HEAD` 自動略過 Body、`Range` 206/416 與檔案零拷貝傳輸。
11. **Client Pool, Timeouts, Retry & IPv6 Dual-Stack**: Keep-Alive 連線池重用、Chunked 回應解碼、冪等重試策略與 `::1` 雙棧連線測試。
12. **SSE, WebSocket (RFC 6455) & Middlewares**: SHA-1 交握向量、SSE 串流、WebSocket Text/Binary/Ping-Pong/Close、CORS、Token Bucket Rate Limiter (`429`) 與 Static Files（防路徑穿越 `403`）。
