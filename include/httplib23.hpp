// filepath: include/httplib23.hpp
// AUTO-GENERATED FILE — DO NOT EDIT DIRECTLY.
// Edit modular sources under src/detail/ and regenerate with:
//   python scripts/amalgamate.py
/**
 * @file httplib23.hpp
 * @brief Single-header distribution of httplib23 (auto-generated from src/detail/ modules).
 *        Modern C++23 high-concurrency HTTP/1.1 Server & Client with C++14/17/20 compatibility.
 *        httplib23 單一標頭發行版（由 src/detail/ 模組自動合併生成）。
 *        支援 C++14/17/20/23 全標準相容之高併發 HTTP/1.1 伺服器與客戶端。
 */
#ifndef HTTPLIB23_HPP
#define HTTPLIB23_HPP

// >>> BEGIN MODULE: src/detail/platform.hpp
// filepath: src/detail/platform.hpp
/**
 * @file platform.hpp
 * @brief Platform detection and low-level WinSock2/POSIX socket abstraction layer.
 *        平台偵測與底層 WinSock2/POSIX Socket 抽象層。
 */

// ============================================================================
// Platform Detection & Socket Abstraction Layer
// ============================================================================

#if defined(_WIN32) || defined(_WIN64)
    #define HTTPLIB23_PLATFORM_WINDOWS
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #ifndef _WINSOCK_DEPRECATED_NO_WARNINGS
        #define _WINSOCK_DEPRECATED_NO_WARNINGS
    #endif

    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <mswsock.h>
    #include <cstddef>
#if defined(_MSC_VER)
    #pragma warning(disable: 4324)
#endif

    #pragma comment(lib, "ws2_32.lib")

    using socket_t = SOCKET;
    using ssize_t = std::ptrdiff_t;
    static constexpr socket_t invalid_socket = INVALID_SOCKET;
    static constexpr int socket_error_val = SOCKET_ERROR;

    inline void close_socket(socket_t s) noexcept {
        if (s != invalid_socket) {
            ::closesocket(s);
        }
    }

    inline int get_last_socket_error() noexcept {
        return ::WSAGetLastError();
    }

    inline bool set_nonblocking(socket_t s) noexcept {
        u_long mode = 1;
        return ::ioctlsocket(s, FIONBIO, &mode) == 0;
    }
#else
    #define HTTPLIB23_PLATFORM_POSIX

    #include <sys/socket.h>
    #include <sys/types.h>
    #include <sys/uio.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <netdb.h>
    #include <errno.h>
    #include <signal.h>

    #if defined(__APPLE__) || defined(__MACH__)
        #define HTTPLIB23_PLATFORM_MACOS
        #include <sys/event.h>
        #include <sys/time.h>
    #elif defined(__linux__)
        #define HTTPLIB23_PLATFORM_LINUX
        #include <sys/epoll.h>
        #include <sys/eventfd.h>
        #include <sys/sendfile.h>
        #include <poll.h>
        #if __has_include(<linux/io_uring.h>)
            #include <linux/io_uring.h>
            #include <sys/syscall.h>
            #include <sys/mman.h>
            #define HTTPLIB23_HAS_IO_URING 1
        #else
            #define HTTPLIB23_HAS_IO_URING 0
        #endif
    #endif

    using socket_t = int;
    static constexpr socket_t invalid_socket = -1;
    static constexpr int socket_error_val = -1;

    inline void close_socket(socket_t s) noexcept {
        if (s != invalid_socket) {
            ::close(s);
        }
    }

    inline int get_last_socket_error() noexcept {
        return errno;
    }

    inline bool set_nonblocking(socket_t s) noexcept {
        const int flags = ::fcntl(s, F_GETFL, 0);
        if (flags == -1) return false;
        return ::fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
    }
#endif

#ifdef DELETE
#undef DELETE
#endif
#ifdef ERROR
#undef ERROR
#endif
// <<< END MODULE: src/detail/platform.hpp

// >>> BEGIN MODULE: src/detail/compat.hpp
// filepath: src/detail/compat.hpp
/**
 * @file compat.hpp
 * @brief C++11/14/17/20/23 compatibility layer, network RAII context, and security constants.
 *        C++11/14/17/20/23 向下相容層、網路 RAII 生命週期管理器與安全限制常數。
 */


// ============================================================================
// Standard Version Detection & Backward Compatibility Layer (C++23/20/17/11)
// ============================================================================

#if defined(_MSVC_LANG)
    #define HTTPLIB23_CPLUSPLUS _MSVC_LANG
#else
    #define HTTPLIB23_CPLUSPLUS __cplusplus
#endif

#if HTTPLIB23_CPLUSPLUS >= 202302L
    #define HTTPLIB23_CPP23 1
#endif
#if HTTPLIB23_CPLUSPLUS >= 202002L
    #define HTTPLIB23_CPP20 1
#endif
#if HTTPLIB23_CPLUSPLUS >= 201703L
    #define HTTPLIB23_CPP17 1
#endif
#if HTTPLIB23_CPLUSPLUS >= 201402L
    #define HTTPLIB23_CPP14 1
#endif
#if HTTPLIB23_CPLUSPLUS >= 201103L
    #define HTTPLIB23_CPP11 1
#endif

#if defined(HTTPLIB23_CPP17)
    #define HTTPLIB23_NODISCARD [[nodiscard]]
#else
    #define HTTPLIB23_NODISCARD
#endif

#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <sstream>
#include <chrono>
#include <algorithm>
#include <deque>
#include <fstream>
#include <limits>
#include <queue>
#include <type_traits>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <stdexcept>

#if defined(HTTPLIB23_CPP17)
    #if __has_include(<string_view>)
        #include <string_view>
    #endif
    #if __has_include(<optional>)
        #include <optional>
    #endif
    #if __has_include(<charconv>)
        #include <charconv>
    #endif
#endif

#if defined(HTTPLIB23_CPP20)
    #if __has_include(<format>)
        #include <format>
    #endif
    #if __has_include(<source_location>)
        #include <source_location>
    #endif
#endif

#if defined(HTTPLIB23_CPP23)
    #if __has_include(<expected>)
        #include <expected>
    #endif
    #if __has_include(<print>)
        #include <print>
        #define HTTPLIB23_HAS_PRINT 1
    #else
        #define HTTPLIB23_HAS_PRINT 0
    #endif
#else
    #define HTTPLIB23_HAS_PRINT 0
#endif

// Additional compatibility macros & utilities (C++11/14/17/20/23)
// 額外向下相容巨集與工具（C++11/14/17/20/23）
#if defined(HTTPLIB23_CPP14)
    #define COMPAT_CONSTEXPR_14 constexpr
#else
    #define COMPAT_CONSTEXPR_14 inline
#endif

#if defined(HTTPLIB23_CPP17)
    #define COMPAT_CONSTEXPR_17 constexpr
    #define COMPAT_INLINE_VAR inline
#else
    #define COMPAT_CONSTEXPR_17 inline
    #define COMPAT_INLINE_VAR
#endif

#if defined(HTTPLIB23_CPP20)
    #define COMPAT_CONSTEXPR_20 constexpr
#else
    #define COMPAT_CONSTEXPR_20 inline
#endif

#if defined(_MSC_VER)
    #define COMPAT_ALWAYS_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
    #define COMPAT_ALWAYS_INLINE inline __attribute__((always_inline))
#else
    #define COMPAT_ALWAYS_INLINE inline
#endif

#define COMPAT_NODISCARD HTTPLIB23_NODISCARD

#if defined(HTTPLIB23_CPP20) && __has_include(<span>)
    #include <span>
#endif


namespace httplib23 {
namespace compat {

// 1. string_view
#if defined(HTTPLIB23_CPP17)
using string_view = std::string_view;
#else
class string_view {
private:
    const char* m_data = "";
    size_t m_size = 0;

public:
    static constexpr size_t npos = static_cast<size_t>(-1);

    constexpr string_view() noexcept : m_data(""), m_size(0) {}
    constexpr string_view(const char* s, size_t count) noexcept : m_data(s), m_size(count) {}
    string_view(const char* s) noexcept : m_data(s ? s : ""), m_size(s ? std::strlen(s) : 0) {}
    string_view(const std::string& s) noexcept : m_data(s.data()), m_size(s.size()) {}

    constexpr const char* data() const noexcept { return m_data; }
    constexpr size_t size() const noexcept { return m_size; }
    constexpr size_t length() const noexcept { return m_size; }
    constexpr bool empty() const noexcept { return m_size == 0; }
    constexpr const char& operator[](size_t pos) const noexcept { return m_data[pos]; }
    constexpr const char* begin() const noexcept { return m_data; }
    constexpr const char* end() const noexcept { return m_data + m_size; }

    string_view substr(size_t pos = 0, size_t count = npos) const noexcept {
        if (pos > m_size) return string_view("", 0);
        size_t rcount = (count == npos || pos + count > m_size) ? (m_size - pos) : count;
        return string_view(m_data + pos, rcount);
    }

    size_t find(char c, size_t pos = 0) const noexcept {
        if (pos >= m_size) return npos;
        const char* p = static_cast<const char*>(std::memchr(m_data + pos, c, m_size - pos));
        return p ? static_cast<size_t>(p - m_data) : npos;
    }

    size_t find(string_view s, size_t pos = 0) const noexcept {
        if (s.empty()) return pos <= m_size ? pos : npos;
        if (pos + s.size() > m_size) return npos;
        for (size_t i = pos; i + s.size() <= m_size; ++i) {
            if (std::memcmp(m_data + i, s.data(), s.size()) == 0) return i;
        }
        return npos;
    }

    size_t find(const char* s, size_t pos = 0) const noexcept {
        return find(string_view(s), pos);
    }

    size_t find_first_not_of(const char* chars, size_t pos = 0) const noexcept {
        if (pos >= m_size || !chars) return npos;
        size_t chars_len = std::strlen(chars);
        for (size_t i = pos; i < m_size; ++i) {
            bool match = false;
            for (size_t j = 0; j < chars_len; ++j) {
                if (m_data[i] == chars[j]) { match = true; break; }
            }
            if (!match) return i;
        }
        return npos;
    }

    size_t find_last_not_of(const char* chars, size_t pos = npos) const noexcept {
        if (m_size == 0 || !chars) return npos;
        size_t chars_len = std::strlen(chars);
        size_t start = (pos >= m_size) ? (m_size - 1) : pos;
        for (size_t i = start + 1; i > 0; --i) {
            size_t idx = i - 1;
            bool match = false;
            for (size_t j = 0; j < chars_len; ++j) {
                if (m_data[idx] == chars[j]) { match = true; break; }
            }
            if (!match) return idx;
        }
        return npos;
    }

    size_t find_last_of(char c, size_t pos = npos) const noexcept {
        if (m_size == 0) return npos;
        size_t start = (pos >= m_size) ? (m_size - 1) : pos;
        for (size_t i = start + 1; i > 0; --i) {
            if (m_data[i - 1] == c) return i - 1;
        }
        return npos;
    }

    size_t find_last_of(const char* chars, size_t pos = npos) const noexcept {
        if (m_size == 0 || !chars) return npos;
        size_t chars_len = std::strlen(chars);
        size_t start = (pos >= m_size) ? (m_size - 1) : pos;
        for (size_t i = start + 1; i > 0; --i) {
            size_t idx = i - 1;
            for (size_t j = 0; j < chars_len; ++j) {
                if (m_data[idx] == chars[j]) return idx;
            }
        }
        return npos;
    }

    bool starts_with(string_view s) const noexcept {
        return m_size >= s.size() && std::memcmp(m_data, s.data(), s.size()) == 0;
    }
    bool starts_with(char c) const noexcept {
        return !empty() && m_data[0] == c;
    }
    bool ends_with(string_view s) const noexcept {
        return m_size >= s.size() && std::memcmp(m_data + m_size - s.size(), s.data(), s.size()) == 0;
    }
    bool ends_with(char c) const noexcept {
        return !empty() && m_data[m_size - 1] == c;
    }

    bool operator==(string_view other) const noexcept {
        return m_size == other.m_size && (m_size == 0 || std::memcmp(m_data, other.m_data, m_size) == 0);
    }
    bool operator==(const char* other) const noexcept {
        return *this == string_view(other);
    }
    bool operator==(const std::string& other) const noexcept {
        return *this == string_view(other);
    }
    bool operator!=(string_view other) const noexcept { return !(*this == other); }
    bool operator!=(const char* other) const noexcept { return !(*this == other); }
    bool operator!=(const std::string& other) const noexcept { return !(*this == other); }

    explicit operator std::string() const {
        return std::string(m_data, m_size);
    }
};

inline std::ostream& operator<<(std::ostream& os, string_view sv) {
    return os.write(sv.data(), static_cast<std::streamsize>(sv.size()));
}
#endif

// 2. optional
#if defined(HTTPLIB23_CPP17)
template<typename T>
using optional = std::optional<T>;
inline constexpr auto nullopt = std::nullopt;
using nullopt_t = std::nullopt_t;
#else
struct nullopt_t { explicit constexpr nullopt_t(int) {} };
static constexpr nullopt_t nullopt{0};

template<typename T>
class optional {
    bool m_has_value = false;
    alignas(T) char m_storage[sizeof(T)];
public:
    optional() noexcept : m_has_value(false) {}
    optional(nullopt_t) noexcept : m_has_value(false) {}
    optional(const T& val) : m_has_value(true) { new (m_storage) T(val); }
    optional(T&& val) : m_has_value(true) { new (m_storage) T(std::move(val)); }
    optional(const optional& other) : m_has_value(other.m_has_value) {
        if (m_has_value) new (m_storage) T(*other);
    }
    optional(optional&& other) noexcept : m_has_value(other.m_has_value) {
        if (m_has_value) new (m_storage) T(std::move(*other));
    }
    ~optional() { reset(); }

    optional& operator=(const optional& other) {
        if (this != &other) {
            reset();
            if (other.m_has_value) {
                new (m_storage) T(*other);
                m_has_value = true;
            }
        }
        return *this;
    }
    optional& operator=(optional&& other) noexcept {
        if (this != &other) {
            reset();
            if (other.m_has_value) {
                new (m_storage) T(std::move(*other));
                m_has_value = true;
            }
        }
        return *this;
    }

    optional& operator=(const T& val) {
        reset();
        new (m_storage) T(val);
        m_has_value = true;
        return *this;
    }

    optional& operator=(T&& val) {
        reset();
        new (m_storage) T(std::move(val));
        m_has_value = true;
        return *this;
    }

    void reset() noexcept {
        if (m_has_value) {
            reinterpret_cast<T*>(m_storage)->~T();
            m_has_value = false;
        }
    }

    bool has_value() const noexcept { return m_has_value; }
    explicit operator bool() const noexcept { return m_has_value; }

    T& value() {
        if (!m_has_value) throw std::logic_error("bad optional access");
        return *reinterpret_cast<T*>(m_storage);
    }
    const T& value() const {
        if (!m_has_value) throw std::logic_error("bad optional access");
        return *reinterpret_cast<const T*>(m_storage);
    }

    T& operator*() noexcept { return *reinterpret_cast<T*>(m_storage); }
    const T& operator*() const noexcept { return *reinterpret_cast<const T*>(m_storage); }
    T* operator->() noexcept { return reinterpret_cast<T*>(m_storage); }
    const T* operator->() const noexcept { return reinterpret_cast<const T*>(m_storage); }
};
#endif

// 3. expected & unexpected
#if defined(HTTPLIB23_CPP23) && defined(__cpp_lib_expected)
template<typename T, typename E = std::string>
using expected = std::expected<T, E>;
template<typename E>
using unexpected = std::unexpected<E>;
#else
template<typename E>
class unexpected {
    E m_error;
public:
    explicit unexpected(const E& e) : m_error(e) {}
    explicit unexpected(E&& e) : m_error(std::move(e)) {}
    const E& error() const noexcept { return m_error; }
    E& error() noexcept { return m_error; }
};

template<typename T, typename E = std::string>
class expected {
    bool m_has_value;
    union {
        T m_val;
        E m_err;
    };
public:
    expected(const T& val) : m_has_value(true), m_val(val) {}
    expected(T&& val) : m_has_value(true), m_val(std::move(val)) {}
    expected(const unexpected<E>& unex) : m_has_value(false), m_err(unex.error()) {}
    expected(unexpected<E>&& unex) : m_has_value(false), m_err(std::move(unex.error())) {}

    expected(const expected& other) : m_has_value(other.m_has_value) {
        if (m_has_value) new (&m_val) T(other.m_val);
        else new (&m_err) E(other.m_err);
    }
    expected(expected&& other) noexcept : m_has_value(other.m_has_value) {
        if (m_has_value) new (&m_val) T(std::move(other.m_val));
        else new (&m_err) E(std::move(other.m_err));
    }
    ~expected() {
        if (m_has_value) m_val.~T();
        else m_err.~E();
    }

    bool has_value() const noexcept { return m_has_value; }
    explicit operator bool() const noexcept { return m_has_value; }

    T& value() {
        if (!m_has_value) throw std::logic_error("bad expected access");
        return m_val;
    }
    const T& value() const {
        if (!m_has_value) throw std::logic_error("bad expected access");
        return m_val;
    }

    T& operator*() noexcept { return m_val; }
    const T& operator*() const noexcept { return m_val; }
    T* operator->() noexcept { return &m_val; }
    const T* operator->() const noexcept { return &m_val; }

    const E& error() const noexcept { return m_err; }
    E& error() noexcept { return m_err; }
};
#endif

// 4. source_location
#if defined(HTTPLIB23_CPP20) && defined(__cpp_lib_source_location)
using source_location = std::source_location;
#else
struct source_location {
    const char* m_file = "unknown";
    const char* m_func = "unknown";
    uint32_t m_line = 0;

    constexpr source_location() noexcept = default;
    constexpr source_location(const char* file, const char* func, uint32_t line) noexcept
        : m_file(file), m_func(func), m_line(line) {}

#if defined(_MSC_VER) && (_MSC_VER >= 1926)
    static constexpr source_location current(const char* file = __builtin_FILE(), const char* func = __builtin_FUNCTION(), uint32_t line = __builtin_LINE()) noexcept {
        return source_location(file, func, line);
    }
#elif defined(__has_builtin)
    #if __has_builtin(__builtin_FILE) && __has_builtin(__builtin_LINE)
        static constexpr source_location current(const char* file = __builtin_FILE(), const char* func = __builtin_FUNCTION(), uint32_t line = __builtin_LINE()) noexcept {
            return source_location(file, func, line);
        }
    #else
        static constexpr source_location current(const char* file = __FILE__, const char* func = "", uint32_t line = __LINE__) noexcept {
            return source_location(file, func, line);
        }
    #endif
#else
    static constexpr source_location current(const char* file = __FILE__, const char* func = "", uint32_t line = __LINE__) noexcept {
        return source_location(file, func, line);
    }
#endif

    constexpr const char* file_name() const noexcept { return m_file; }
    constexpr const char* function_name() const noexcept { return m_func; }
    constexpr uint32_t line() const noexcept { return m_line; }
};
#endif

// 5. from_chars
struct from_chars_result {
    const char* ptr = nullptr;
    std::errc ec = std::errc{};
};

template<typename T>
inline from_chars_result from_chars(const char* first, const char* last, T& value, int base = 10) noexcept {
#if defined(HTTPLIB23_CPP17) && __has_include(<charconv>)
    auto res = std::from_chars(first, last, value, base);
    return { res.ptr, res.ec };
#else
    if (!first || first >= last) return { first, std::errc::invalid_argument };
    T result = 0;
    const char* p = first;
    while (p < last) {
        char c = *p;
        int digit = -1;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'z') digit = c - 'a' + 10;
        else if (c >= 'A' && c <= 'Z') digit = c - 'A' + 10;
        if (digit < 0 || digit >= base) break;
        result = static_cast<T>(result * base + digit);
        ++p;
    }
    if (p == first) return { first, std::errc::invalid_argument };
    value = result;
    return { p, std::errc{} };
#endif
}

// 6. format
namespace detail_fmt {
    inline std::string format_step(string_view fmt) {
        return std::string(fmt.data(), fmt.size());
    }

    template<typename T, typename... Args>
    inline std::string format_step(string_view fmt, const T& val, const Args&... args) {
        size_t pos = fmt.find("{}");
        if (pos == string_view::npos) {
            return std::string(fmt.data(), fmt.size());
        }
        std::ostringstream ss;
        ss << std::string(fmt.substr(0, pos)) << val;
        string_view remaining = fmt.substr(pos + 2);
        return ss.str() + format_step(remaining, args...);
    }
}

template<typename... Args>
inline std::string format(string_view fmt, const Args&... args) {
    return detail_fmt::format_step(fmt, args...);
}

} // namespace compat

using string_view = compat::string_view;
template<typename T, typename E = std::string>
using expected = compat::expected<T, E>;
template<typename E>
using unexpected = compat::unexpected<E>;
template<typename T>
using optional = compat::optional<T>;
using nullopt_t = compat::nullopt_t;
using compat::nullopt;
using source_location = compat::source_location;

// ============================================================================
// NetworkContext (RAII Network Lifecycle Manager)
// ============================================================================

struct NetworkContext {
    NetworkContext() noexcept {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#elif defined(HTTPLIB23_PLATFORM_POSIX)
        ::signal(SIGPIPE, SIG_IGN);
#endif
    }
    ~NetworkContext() noexcept {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        WSACleanup();
#endif
    }
};

// ============================================================================
// Security Limits & Constants
// ============================================================================

static constexpr std::size_t MAX_HEADER_SIZE = 64 * 1024;             // 64 KB Max Header Size
static constexpr std::size_t MAX_BODY_SIZE = 10 * 1024 * 1024;        // 10 MB Max Body Size
static constexpr std::size_t MAX_HEADER_COUNT = 100;                  // Max HTTP Header Count
static constexpr std::size_t MAX_URI_LENGTH = 8192;                   // 8 KB Max Request URI Length
static constexpr std::size_t RX_BUFFER_SHRINK_THRESHOLD = 64 * 1024;  // 64 KB High-Watermark Shrink
static constexpr std::size_t MAX_CONNECTIONS_DEFAULT = 10000;         // Default Max Active Connections
static constexpr std::size_t MAX_QUEUE_SIZE = 10000;                  // Max Bounded Queue Size
static constexpr std::chrono::seconds CONNECTION_TIMEOUT{15};         // 15s Slowloris Timeout

/// <summary>
/// Configurable security and resource limits enforced by httplib23::Server.
/// httplib23::Server 執行之可配置安全性與資源限制參數。
/// </summary>
struct ServerLimits {
    std::size_t max_header_size{MAX_HEADER_SIZE};
    std::size_t max_body_size{MAX_BODY_SIZE};
    std::size_t max_header_count{MAX_HEADER_COUNT};
    std::size_t max_uri_length{MAX_URI_LENGTH};
    std::size_t rx_buffer_shrink_threshold{RX_BUFFER_SHRINK_THRESHOLD};
    std::size_t max_connections{MAX_CONNECTIONS_DEFAULT};
};

namespace compat {

#if defined(HTTPLIB23_CPP20) && defined(__cpp_lib_span)
template <typename T, std::size_t Extent = std::dynamic_extent>
using span = std::span<T, Extent>;
#else
template <typename T>
class span {
private:
    T* m_data = nullptr;
    std::size_t m_size = 0;

public:
    constexpr span() noexcept = default;
    constexpr span(T* ptr, std::size_t count) noexcept : m_data(ptr), m_size(count) {}
    template <std::size_t N>
    constexpr span(T (&arr)[N]) noexcept : m_data(arr), m_size(N) {}

    COMPAT_NODISCARD constexpr auto data() const noexcept -> T* { return m_data; }
    COMPAT_NODISCARD constexpr auto size() const noexcept -> std::size_t { return m_size; }
    COMPAT_NODISCARD constexpr auto empty() const noexcept -> bool { return m_size == 0; }
    COMPAT_NODISCARD constexpr auto operator[](std::size_t idx) const noexcept -> T& { return m_data[idx]; }
    COMPAT_NODISCARD constexpr auto begin() const noexcept -> T* { return m_data; }
    COMPAT_NODISCARD constexpr auto end() const noexcept -> T* { return m_data + m_size; }

    COMPAT_NODISCARD COMPAT_CONSTEXPR_14 auto subspan(std::size_t offset, std::size_t count = static_cast<std::size_t>(-1)) const noexcept -> span<T> {
        if (offset >= m_size) return span<T>();
        const std::size_t rem = m_size - offset;
        const std::size_t len = (count == static_cast<std::size_t>(-1) || count > rem) ? rem : count;
        return span<T>(m_data + offset, len);
    }
};
#endif

#if defined(HTTPLIB23_CPP17)
using std::clamp;
#else
template <typename T>
COMPAT_NODISCARD constexpr auto clamp(const T& v, const T& lo, const T& hi) -> const T& {
    return (v < lo) ? lo : (hi < v) ? hi : v;
}
#endif

} // namespace compat
} // namespace httplib23
// <<< END MODULE: src/detail/compat.hpp

// >>> BEGIN MODULE: src/detail/types.hpp
// filepath: src/detail/types.hpp
/**
 * @file types.hpp
 * @brief Core HTTP enums, status code messages, methods, and case-insensitive header maps.
 *        核心 HTTP 列舉型別、狀態碼文字對照、請求動詞與不分大小寫 Header Map。
 */


namespace httplib23 {

// ============================================================================
// 1. Core HTTP Enums & Types
// ============================================================================

/// <summary>
/// 定義 HTTP 協定狀態碼。
/// </summary>
enum class StatusCode : std::int32_t {
    Continue = 100,
    SwitchingProtocols = 101,
    OK = 200,
    Created = 201,
    Accepted = 202,
    NoContent = 204,
    PartialContent = 206,
    MovedPermanently = 301,
    Found = 302,
    SeeOther = 303,
    NotModified = 304,
    BadRequest = 400,
    Unauthorized = 401,
    Forbidden = 403,
    NotFound = 404,
    MethodNotAllowed = 405,
    Conflict = 409,
    PayloadTooLarge = 413,
    URITooLong = 414,
    RangeNotSatisfiable = 416,
    TooManyRequests = 429,
    RequestHeaderFieldsTooLarge = 431,
    InternalServerError = 500,
    NotImplemented = 501,
    BadGateway = 502,
    ServiceUnavailable = 503
};

/// <summary>
/// 根據 HTTP 狀態碼獲得標準文字描述。
/// </summary>
COMPAT_NODISCARD COMPAT_CONSTEXPR_14 auto get_status_message(const std::int32_t code) noexcept -> string_view {
    switch (code) {
        case 100: return "Continue";
        case 101: return "Switching Protocols";
        case 200: return "OK";
        case 201: return "Created";
        case 202: return "Accepted";
        case 204: return "No Content";
        case 206: return "Partial Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 303: return "See Other";
        case 304: return "Not Modified";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 414: return "URI Too Long";
        case 416: return "Range Not Satisfiable";
        case 429: return "Too Many Requests";
        case 431: return "Request Header Fields Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        default:  return "Unknown Status";
    }
}

HTTPLIB23_NODISCARD inline constexpr string_view get_status_message(const StatusCode status) noexcept {
    return get_status_message(static_cast<int32_t>(status));
}

/// <summary>
/// 定義 HTTP 請求動詞。
/// </summary>
enum class Method : uint8_t {
    GET,
    POST,
    PUT,
    DELETE,
    PATCH,
    OPTIONS,
    HEAD,
    UNKNOWN
};

HTTPLIB23_NODISCARD inline constexpr string_view method_to_string(const Method method) noexcept {
    switch (method) {
        case Method::GET:     return "GET";
        case Method::POST:    return "POST";
        case Method::PUT:     return "PUT";
        case Method::DELETE:  return "DELETE";
        case Method::PATCH:   return "PATCH";
        case Method::OPTIONS: return "OPTIONS";
        case Method::HEAD:    return "HEAD";
        default:              return "GET";
    }
}

HTTPLIB23_NODISCARD inline Method string_to_method(const string_view method_str) noexcept {
    if (method_str == "GET") return Method::GET;
    if (method_str == "POST") return Method::POST;
    if (method_str == "PUT") return Method::PUT;
    if (method_str == "DELETE") return Method::DELETE;
    if (method_str == "PATCH") return Method::PATCH;
    if (method_str == "OPTIONS") return Method::OPTIONS;
    if (method_str == "HEAD") return Method::HEAD;
    return Method::UNKNOWN;
}

/// <summary>
/// Case-insensitive transparent comparator for HTTP headers (zero-alloc string_view lookup on C++20+).
/// 不分大小寫之透明 HTTP Header 比較器（C++20+ 支援 string_view 零配置查詢）。
/// </summary>
struct CaseInsensitiveCompare {
    using is_transparent = void;

    COMPAT_NODISCARD auto operator()(const string_view a, const string_view b) const noexcept -> bool {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (std::tolower(static_cast<std::uint8_t>(a[i])) != std::tolower(static_cast<std::uint8_t>(b[i]))) {
                return false;
            }
        }
        return true;
    }
};

/// <summary>
/// Case-insensitive transparent hasher for HTTP headers (FNV-1a based).
/// 不分大小寫之透明 HTTP Header 雜湊計算器（基於 FNV-1a）。
/// </summary>
struct CaseInsensitiveHash {
    using is_transparent = void;

    COMPAT_NODISCARD auto operator()(const string_view str) const noexcept -> std::size_t {
        std::size_t h = static_cast<std::size_t>(1469598103934665603ULL);
        for (std::size_t i = 0; i < str.size(); ++i) {
            h ^= static_cast<std::size_t>(std::tolower(static_cast<std::uint8_t>(str[i])));
            h *= static_cast<std::size_t>(1099511628211ULL);
        }
        return h;
    }
};

using HeaderMap = std::unordered_map<std::string, std::string, CaseInsensitiveHash, CaseInsensitiveCompare>;

/// <summary>
/// Resolves a standard MIME content type from a file path or extension.
/// 依據檔案路徑或副檔名解析標準 MIME Content-Type。
/// </summary>
COMPAT_NODISCARD inline auto get_mime_type(const string_view path_or_ext) noexcept -> string_view {
    const std::size_t dot = path_or_ext.find_last_of('.');
    const string_view ext = (dot != string_view::npos) ? path_or_ext.substr(dot) : path_or_ext;
    if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".js" || ext == ".mjs") return "application/javascript; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".xml") return "application/xml; charset=utf-8";
    if (ext == ".txt" || ext == ".log" || ext == ".md") return "text/plain; charset=utf-8";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".gif") return "image/gif";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".webp") return "image/webp";
    if (ext == ".woff2") return "font/woff2";
    if (ext == ".woff") return "font/woff";
    if (ext == ".pdf") return "application/pdf";
    if (ext == ".wasm") return "application/wasm";
    if (ext == ".csv") return "text/csv; charset=utf-8";
    return "application/octet-stream";
}

} // namespace httplib23
// <<< END MODULE: src/detail/types.hpp

// >>> BEGIN MODULE: src/detail/utils.hpp
// filepath: src/detail/utils.hpp
/**
 * @file utils.hpp
 * @brief Pure string, URL, query string, and JSON escaping utility functions.
 *        純函數式字串處理、URL 編解碼、Query String 解析與 JSON 跳脫工具函式。
 */


namespace httplib23 {

// ============================================================================
// 2. Utility Pure Functions
// ============================================================================

namespace detail {

HTTPLIB23_NODISCARD inline bool starts_with(const string_view s, const string_view prefix) noexcept {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}
HTTPLIB23_NODISCARD inline bool starts_with(const string_view s, char c) noexcept {
    return !s.empty() && s[0] == c;
}
HTTPLIB23_NODISCARD inline bool ends_with(const string_view s, const string_view suffix) noexcept {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}
HTTPLIB23_NODISCARD inline bool ends_with(const string_view s, char c) noexcept {
    return !s.empty() && s[s.size() - 1] == c;
}

HTTPLIB23_NODISCARD inline bool contains_crlf(const string_view str) noexcept {
    return str.find('\r') != string_view::npos || str.find('\n') != string_view::npos;
}

HTTPLIB23_NODISCARD inline string_view trim(const string_view str) noexcept {
    const size_t first = str.find_first_not_of(" \t\r\n");
    if (first == string_view::npos) return "";
    const size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

HTTPLIB23_NODISCARD inline std::string url_encode(const string_view str) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex;
    for (size_t i = 0; i < str.size(); ++i) {
        char c = str[i];
        const auto uc = static_cast<uint8_t>(c);
        if (std::isalnum(uc) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << c;
        } else {
            escaped << '%' << std::uppercase << static_cast<int32_t>(uc);
        }
    }
    return escaped.str();
}

HTTPLIB23_NODISCARD inline std::string url_decode(const string_view str) {
    std::string result;
    result.reserve(str.size());
    for (size_t i = 0; i < str.size(); ++i) {
        if (str[i] == '%') {
            if (i + 2 < str.size()) {
                const string_view hex_sv = str.substr(i + 1, 2);
                int32_t value = 0;
                const auto res = compat::from_chars(hex_sv.data(), hex_sv.data() + 2, value, 16);
                if (res.ec == std::errc{}) {
                    result += static_cast<char>(value);
                    i += 2;
                } else {
                    result += str[i];
                }
            } else {
                result += str[i];
            }
        } else if (str[i] == '+') {
            result += ' ';
        } else {
            result += str[i];
        }
    }
    return result;
}

HTTPLIB23_NODISCARD inline std::map<std::string, std::string> parse_query_string(const string_view query_str) {
    std::map<std::string, std::string> params;
    size_t start = 0;
    while (start < query_str.size()) {
        const size_t end = query_str.find('&', start);
        const string_view pair = query_str.substr(start, (end == string_view::npos ? query_str.size() : end) - start);
        const size_t eq = pair.find('=');
        if (eq != string_view::npos) {
            std::string key = url_decode(pair.substr(0, eq));
            std::string val = url_decode(pair.substr(eq + 1));
            params[std::move(key)] = std::move(val);
        } else if (!pair.empty()) {
            std::string key = url_decode(pair);
            params[std::move(key)] = "";
        }
        if (end == string_view::npos) break;
        start = end + 1;
    }
    return params;
}

HTTPLIB23_NODISCARD inline std::string format_hex_u4(uint8_t c) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
    return std::string(buf);
}

HTTPLIB23_NODISCARD inline std::string escape_json(const string_view str) {
    std::string out;
    out.reserve(str.size() + 16);
    for (size_t i = 0; i < str.size(); ++i) {
        char c = str[i];
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<uint8_t>(c) < 0x20) {
                    out += format_hex_u4(static_cast<uint8_t>(c));
                } else {
                    out += c;
                }
                break;
        }
    }
    return out;
}

/// <summary>
/// Escapes HTML special characters to prevent XSS in generated documentation pages.
/// 跳脫 HTML 特殊字元以防止生成之文件頁面發生 XSS 攻擊。
/// </summary>
COMPAT_NODISCARD inline auto escape_html(const string_view str) -> std::string {
    std::string out;
    out.reserve(str.size() + 16);
    for (std::size_t i = 0; i < str.size(); ++i) {
        const char c = str[i];
        switch (c) {
            case '&':  out += "&amp;"; break;
            case '<':  out += "&lt;"; break;
            case '>':  out += "&gt;"; break;
            case '"':  out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

/// <summary>
/// Escapes a string for safe embedding inside a JavaScript quoted string literal.
/// 跳脫字串以安全嵌入 JavaScript 引號字串常值中。
/// </summary>
COMPAT_NODISCARD inline auto escape_js_string(const string_view str) -> std::string {
    std::string out;
    out.reserve(str.size() + 16);
    for (std::size_t i = 0; i < str.size(); ++i) {
        const char c = str[i];
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '"':  out += "\\\""; break;
            case '\'': out += "\\'"; break;
            case '<':  out += "\\u003c"; break;
            case '>':  out += "\\u003e"; break;
            case '&':  out += "\\u0026"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<std::uint8_t>(c) < 0x20) {
                    out += format_hex_u4(static_cast<std::uint8_t>(c));
                } else {
                    out.push_back(c);
                }
                break;
        }
    }
    return out;
}

/// <summary>
/// Lightweight RFC 8259 JSON syntax validator with bounded recursion depth.
/// 具遞迴深度上限之輕量級 RFC 8259 JSON 語法驗證器。
/// </summary>
class JsonSyntaxValidator {
private:
    static constexpr std::size_t MAX_DEPTH = 64;
    string_view m_s{};
    std::size_t m_pos{0};

    auto skip_ws() noexcept -> void {
        while (m_pos < m_s.size()) {
            const char c = m_s[m_pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++m_pos;
            } else {
                break;
            }
        }
    }

    COMPAT_NODISCARD auto parse_string() noexcept -> bool {
        if (m_pos >= m_s.size() || m_s[m_pos] != '"') return false;
        ++m_pos;
        while (m_pos < m_s.size()) {
            const unsigned char c = static_cast<unsigned char>(m_s[m_pos]);
            if (c == '"') {
                ++m_pos;
                return true;
            }
            if (c < 0x20) return false;
            if (c == '\\') {
                ++m_pos;
                if (m_pos >= m_s.size()) return false;
                const char e = m_s[m_pos];
                if (e == '"' || e == '\\' || e == '/' || e == 'b' || e == 'f' || e == 'n' || e == 'r' || e == 't') {
                    ++m_pos;
                } else if (e == 'u') {
                    ++m_pos;
                    if (m_pos + 4 > m_s.size()) return false;
                    for (std::size_t k = 0; k < 4; ++k) {
                        const unsigned char h = static_cast<unsigned char>(m_s[m_pos + k]);
                        if (!std::isxdigit(h)) return false;
                    }
                    m_pos += 4;
                } else {
                    return false;
                }
            } else {
                ++m_pos;
            }
        }
        return false;
    }

    COMPAT_NODISCARD auto parse_number() noexcept -> bool {
        if (m_pos < m_s.size() && m_s[m_pos] == '-') ++m_pos;
        if (m_pos >= m_s.size()) return false;
        if (m_s[m_pos] == '0') {
            ++m_pos;
        } else if (m_s[m_pos] >= '1' && m_s[m_pos] <= '9') {
            while (m_pos < m_s.size() && m_s[m_pos] >= '0' && m_s[m_pos] <= '9') ++m_pos;
        } else {
            return false;
        }
        if (m_pos < m_s.size() && m_s[m_pos] == '.') {
            ++m_pos;
            if (m_pos >= m_s.size() || m_s[m_pos] < '0' || m_s[m_pos] > '9') return false;
            while (m_pos < m_s.size() && m_s[m_pos] >= '0' && m_s[m_pos] <= '9') ++m_pos;
        }
        if (m_pos < m_s.size() && (m_s[m_pos] == 'e' || m_s[m_pos] == 'E')) {
            ++m_pos;
            if (m_pos < m_s.size() && (m_s[m_pos] == '+' || m_s[m_pos] == '-')) ++m_pos;
            if (m_pos >= m_s.size() || m_s[m_pos] < '0' || m_s[m_pos] > '9') return false;
            while (m_pos < m_s.size() && m_s[m_pos] >= '0' && m_s[m_pos] <= '9') ++m_pos;
        }
        return true;
    }

    COMPAT_NODISCARD auto parse_literal(const string_view lit) noexcept -> bool {
        if (m_pos + lit.size() > m_s.size()) return false;
        if (m_s.substr(m_pos, lit.size()) != lit) return false;
        m_pos += lit.size();
        return true;
    }

    COMPAT_NODISCARD auto parse_value(const std::size_t depth) noexcept -> bool {
        if (depth > MAX_DEPTH) return false;
        skip_ws();
        if (m_pos >= m_s.size()) return false;
        const char c = m_s[m_pos];
        if (c == '{') return parse_object(depth + 1);
        if (c == '[') return parse_array(depth + 1);
        if (c == '"') return parse_string();
        if (c == 't') return parse_literal("true");
        if (c == 'f') return parse_literal("false");
        if (c == 'n') return parse_literal("null");
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number();
        return false;
    }

    COMPAT_NODISCARD auto parse_object(const std::size_t depth) noexcept -> bool {
        ++m_pos; // '{'
        skip_ws();
        if (m_pos < m_s.size() && m_s[m_pos] == '}') {
            ++m_pos;
            return true;
        }
        while (true) {
            skip_ws();
            if (!parse_string()) return false;
            skip_ws();
            if (m_pos >= m_s.size() || m_s[m_pos] != ':') return false;
            ++m_pos;
            if (!parse_value(depth)) return false;
            skip_ws();
            if (m_pos >= m_s.size()) return false;
            if (m_s[m_pos] == '}') {
                ++m_pos;
                return true;
            }
            if (m_s[m_pos] != ',') return false;
            ++m_pos;
        }
    }

    COMPAT_NODISCARD auto parse_array(const std::size_t depth) noexcept -> bool {
        ++m_pos; // '['
        skip_ws();
        if (m_pos < m_s.size() && m_s[m_pos] == ']') {
            ++m_pos;
            return true;
        }
        while (true) {
            if (!parse_value(depth)) return false;
            skip_ws();
            if (m_pos >= m_s.size()) return false;
            if (m_s[m_pos] == ']') {
                ++m_pos;
                return true;
            }
            if (m_s[m_pos] != ',') return false;
            ++m_pos;
        }
    }

public:
    explicit JsonSyntaxValidator(const string_view s) noexcept : m_s(s) {}

    COMPAT_NODISCARD auto validate() noexcept -> bool {
        if (!parse_value(0)) return false;
        skip_ws();
        return m_pos == m_s.size();
    }
};

/// <summary>
/// Validates whether the input view is syntactically valid RFC 8259 JSON.
/// 驗證輸入視圖是否符合 RFC 8259 JSON 語法規範。
/// </summary>
COMPAT_NODISCARD inline auto validate_json_syntax(const string_view json_sv) noexcept -> bool {
    JsonSyntaxValidator validator(json_sv);
    return validator.validate();
}

/// <summary>
/// Result of validating HTTP/1.1 request line and headers for framing and smuggling attacks.
/// HTTP/1.1 請求列與標頭框架/夾帶攻擊驗證結果。
/// </summary>
struct HeaderInspectResult {
    std::int32_t error_status{0}; // 0 = OK, otherwise 400 / 413 / 414 / 431
    string_view error_message{};
    std::size_t content_length{0};
    bool has_content_length{false};
    bool has_transfer_encoding{false};
    bool is_chunked{false};
    bool keep_alive{true};
    bool expect_continue{false};
    std::size_t header_count{0};
};

/// <summary>
/// Validates request line URI length, header count, Content-Length conflicts, and CL+TE smuggling.
/// 驗證請求列 URI 長度、標頭數量上限、重複衝突之 Content-Length 與 CL+TE 請求夾帶攻擊。
/// </summary>
COMPAT_NODISCARD inline auto inspect_request_headers(
    const string_view header_sv,
    const ServerLimits& limits
) noexcept -> HeaderInspectResult {
    HeaderInspectResult out{};

    const std::size_t req_line_end = header_sv.find("\r\n");
    const string_view req_line = (req_line_end == string_view::npos) ? header_sv : header_sv.substr(0, req_line_end);

    const std::size_t sp1 = req_line.find(' ');
    if (sp1 == string_view::npos) {
        out.error_status = 400;
        out.error_message = "Malformed Request Line";
        return out;
    }
    const std::size_t sp2 = req_line.find(' ', sp1 + 1);
    if (sp2 == string_view::npos) {
        out.error_status = 400;
        out.error_message = "Malformed Request Line";
        return out;
    }
    const string_view target = req_line.substr(sp1 + 1, sp2 - sp1 - 1);
    if (target.size() > limits.max_uri_length) {
        out.error_status = 414;
        out.error_message = "URI Too Long";
        return out;
    }

    if (req_line_end == string_view::npos) return out;
    std::size_t pos = req_line_end + 2;
    while (pos < header_sv.size()) {
        std::size_t line_end = header_sv.find("\r\n", pos);
        if (line_end == string_view::npos) line_end = header_sv.size();
        const string_view line = header_sv.substr(pos, line_end - pos);
        pos = (line_end == header_sv.size()) ? header_sv.size() : (line_end + 2);
        if (line.empty()) continue;

        ++out.header_count;
        if (out.header_count > limits.max_header_count) {
            out.error_status = 431;
            out.error_message = "Request Header Fields Too Large";
            return out;
        }

        const std::size_t colon = line.find(':');
        if (colon == string_view::npos) {
            out.error_status = 400;
            out.error_message = "Malformed Header Line";
            return out;
        }
        const string_view key = trim(line.substr(0, colon));
        const string_view val = trim(line.substr(colon + 1));

        if (CaseInsensitiveCompare{}(key, "Content-Length")) {
            if (val.empty()) {
                out.error_status = 400;
                out.error_message = "Invalid Content-Length";
                return out;
            }
            for (std::size_t k = 0; k < val.size(); ++k) {
                if (val[k] < '0' || val[k] > '9') {
                    out.error_status = 400;
                    out.error_message = "Invalid Content-Length";
                    return out;
                }
            }
            std::size_t parsed_len = 0;
            const auto res = compat::from_chars(val.data(), val.data() + val.size(), parsed_len);
            if (res.ec != std::errc{} || res.ptr != val.data() + val.size()) {
                out.error_status = 400;
                out.error_message = "Invalid Content-Length";
                return out;
            }
            if (out.has_content_length && out.content_length != parsed_len) {
                out.error_status = 400;
                out.error_message = "Conflicting Content-Length Headers";
                return out;
            }
            out.has_content_length = true;
            out.content_length = parsed_len;
        } else if (CaseInsensitiveCompare{}(key, "Transfer-Encoding")) {
            out.has_transfer_encoding = true;
            if (val.find("chunked") != string_view::npos || val.find("CHUNKED") != string_view::npos) {
                out.is_chunked = true;
            }
        } else if (CaseInsensitiveCompare{}(key, "Connection")) {
            if (CaseInsensitiveCompare{}(val, "close")) {
                out.keep_alive = false;
            } else if (CaseInsensitiveCompare{}(val, "keep-alive")) {
                out.keep_alive = true;
            }
        } else if (CaseInsensitiveCompare{}(key, "Expect")) {
            if (CaseInsensitiveCompare{}(val, "100-continue")) {
                out.expect_continue = true;
            }
        }
    }

    // Reject requests specifying both Content-Length and Transfer-Encoding (RFC 7230 smuggling guard).
    // 同時出現 Content-Length 與 Transfer-Encoding 時立即拒絕（防範 HTTP 請求夾帶攻擊）。
    if (out.has_content_length && out.has_transfer_encoding) {
        out.error_status = 400;
        out.error_message = "Ambiguous Content-Length and Transfer-Encoding";
        return out;
    }

    if (out.content_length > limits.max_body_size) {
        out.error_status = 413;
        out.error_message = "Payload Too Large";
        return out;
    }

    return out;
}

/// <summary>
/// Incremental RFC 7230 Transfer-Encoding: chunked body decoder.
/// 增量式 RFC 7230 Transfer-Encoding: chunked 主體解碼器。
/// </summary>
class ChunkedDecoder {
public:
    enum class Result : std::uint8_t {
        NeedMore,
        Done,
        Error,
        PayloadTooLarge
    };

private:
    enum class State : std::uint8_t {
        SizeLine,
        ChunkData,
        ChunkDataCR,
        ChunkDataLF,
        TrailerLine,
        Finished
    };

    State m_state{State::SizeLine};
    std::string m_line{};
    std::size_t m_chunk_remaining{0};
    std::string m_body{};

    static auto parse_hex_size(const string_view sv, std::size_t& out) noexcept -> bool {
        // Strip optional chunk extensions (;ext=val).
        const std::size_t semi = sv.find(';');
        const string_view num_sv = trim(semi == string_view::npos ? sv : sv.substr(0, semi));
        if (num_sv.empty()) return false;
        std::size_t value = 0;
        for (std::size_t i = 0; i < num_sv.size(); ++i) {
            const char c = num_sv[i];
            std::size_t digit = 0;
            if (c >= '0' && c <= '9') digit = static_cast<std::size_t>(c - '0');
            else if (c >= 'a' && c <= 'f') digit = static_cast<std::size_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') digit = static_cast<std::size_t>(c - 'A' + 10);
            else return false;
            if (value > (std::numeric_limits<std::size_t>::max() >> 4)) return false;
            value = (value << 4) | digit;
        }
        out = value;
        return true;
    }

public:
    auto reset() noexcept -> void {
        m_state = State::SizeLine;
        m_line.clear();
        m_chunk_remaining = 0;
        m_body.clear();
    }

    COMPAT_NODISCARD auto decoded_body() noexcept -> std::string& { return m_body; }
    COMPAT_NODISCARD auto decoded_body() const noexcept -> const std::string& { return m_body; }

    COMPAT_NODISCARD auto feed(
        const string_view input,
        const std::size_t max_body_size,
        std::size_t& out_consumed
    ) -> Result {
        out_consumed = 0;
        std::size_t i = 0;

        while (i < input.size()) {
            switch (m_state) {
                case State::SizeLine: {
                    const char c = input[i++];
                    if (c == '\n') {
                        if (!m_line.empty() && m_line.back() == '\r') m_line.pop_back();
                        std::size_t chunk_sz = 0;
                        if (!parse_hex_size(m_line, chunk_sz)) {
                            out_consumed = i;
                            return Result::Error;
                        }
                        m_line.clear();
                        if (chunk_sz == 0) {
                            m_state = State::TrailerLine;
                        } else {
                            if (chunk_sz > max_body_size || m_body.size() > max_body_size - chunk_sz) {
                                out_consumed = i;
                                return Result::PayloadTooLarge;
                            }
                            m_chunk_remaining = chunk_sz;
                            m_state = State::ChunkData;
                        }
                    } else {
                        if (m_line.size() >= 1024) {
                            out_consumed = i;
                            return Result::Error;
                        }
                        m_line.push_back(c);
                    }
                    break;
                }
                case State::ChunkData: {
                    const std::size_t avail = input.size() - i;
                    const std::size_t take = (avail < m_chunk_remaining) ? avail : m_chunk_remaining;
                    m_body.append(input.data() + i, take);
                    i += take;
                    m_chunk_remaining -= take;
                    if (m_chunk_remaining == 0) {
                        m_state = State::ChunkDataCR;
                    }
                    break;
                }
                case State::ChunkDataCR: {
                    const char c = input[i++];
                    if (c == '\r') {
                        m_state = State::ChunkDataLF;
                    } else if (c == '\n') {
                        m_state = State::SizeLine;
                    } else {
                        out_consumed = i;
                        return Result::Error;
                    }
                    break;
                }
                case State::ChunkDataLF: {
                    const char c = input[i++];
                    if (c != '\n') {
                        out_consumed = i;
                        return Result::Error;
                    }
                    m_state = State::SizeLine;
                    break;
                }
                case State::TrailerLine: {
                    const char c = input[i++];
                    if (c == '\n') {
                        if (!m_line.empty() && m_line.back() == '\r') m_line.pop_back();
                        if (m_line.empty()) {
                            m_state = State::Finished;
                            out_consumed = i;
                            return Result::Done;
                        }
                        m_line.clear();
                    } else {
                        if (m_line.size() >= 4096) {
                            out_consumed = i;
                            return Result::Error;
                        }
                        m_line.push_back(c);
                    }
                    break;
                }
                case State::Finished:
                    out_consumed = i;
                    return Result::Done;
            }
        }

        out_consumed = i;
        return (m_state == State::Finished) ? Result::Done : Result::NeedMore;
    }
};

/// <summary>
/// Encodes a single data slice as an RFC 7230 HTTP chunk.
/// 將資料切片編碼為單一 RFC 7230 HTTP Chunk。
/// </summary>
COMPAT_NODISCARD inline auto encode_chunk(const string_view data) -> std::string {
    char len_buf[32]{};
    const int n = std::snprintf(len_buf, sizeof(len_buf), "%zx\r\n", data.size());
    std::string out;
    if (n > 0) {
        out.reserve(static_cast<std::size_t>(n) + data.size() + 2);
        out.append(len_buf, static_cast<std::size_t>(n));
    }
    out.append(data.data(), data.size());
    out.append("\r\n", 2);
    return out;
}

/// <summary>
/// Parsed single byte range from an HTTP Range header (RFC 7233).
/// 由 HTTP Range 標頭解析之單一位元組範圍（RFC 7233）。
/// </summary>
struct ByteRange {
    enum class Status : std::uint8_t { Ok, Invalid, Unsatisfiable };
    Status status{Status::Invalid};
    std::uint64_t start{0};
    std::uint64_t end{0}; // inclusive
};

COMPAT_NODISCARD inline auto parse_byte_range(
    const string_view range_hdr,
    const std::uint64_t total_size
) noexcept -> ByteRange {
    ByteRange br{};
    const string_view trimmed = trim(range_hdr);
    if (!starts_with(trimmed, "bytes=")) return br;
    const string_view spec = trimmed.substr(6);
    if (spec.find(',') != string_view::npos) return br; // Single-range only.
    const std::size_t dash = spec.find('-');
    if (dash == string_view::npos) return br;

    const string_view start_sv = trim(spec.substr(0, dash));
    const string_view end_sv = trim(spec.substr(dash + 1));

    if (total_size == 0) {
        br.status = ByteRange::Status::Unsatisfiable;
        return br;
    }

    auto parse_u64 = [](const string_view s, std::uint64_t& out) noexcept -> bool {
        if (s.empty()) return false;
        for (std::size_t i = 0; i < s.size(); ++i) {
            if (s[i] < '0' || s[i] > '9') return false;
        }
        const auto res = compat::from_chars(s.data(), s.data() + s.size(), out);
        return res.ec == std::errc{} && res.ptr == s.data() + s.size();
    };

    if (start_sv.empty() && end_sv.empty()) return br;

    if (start_sv.empty()) {
        // Suffix range: bytes=-N
        std::uint64_t suffix = 0;
        if (!parse_u64(end_sv, suffix) || suffix == 0) {
            br.status = ByteRange::Status::Unsatisfiable;
            return br;
        }
        br.start = (suffix >= total_size) ? 0 : (total_size - suffix);
        br.end = total_size - 1;
        br.status = ByteRange::Status::Ok;
        return br;
    }

    std::uint64_t start = 0;
    if (!parse_u64(start_sv, start)) return br;
    if (start >= total_size) {
        br.status = ByteRange::Status::Unsatisfiable;
        return br;
    }

    std::uint64_t end = total_size - 1;
    if (!end_sv.empty()) {
        if (!parse_u64(end_sv, end)) return br;
        if (end < start) {
            br.status = ByteRange::Status::Unsatisfiable;
            return br;
        }
        if (end >= total_size) end = total_size - 1;
    }

    br.start = start;
    br.end = end;
    br.status = ByteRange::Status::Ok;
    return br;
}

/// <summary>
/// Pure zero-dependency RFC 3174 SHA-1 digest used for RFC 6455 WebSocket handshake.
/// 零相依純 C++ RFC 3174 SHA-1 雜湊實作（供 RFC 6455 WebSocket 交握使用）。
/// </summary>
COMPAT_NODISCARD inline auto sha1_digest(const string_view input) -> std::string {
    auto rotl32 = [](const std::uint32_t v, const std::uint32_t bits) noexcept -> std::uint32_t {
        return (v << bits) | (v >> (32u - bits));
    };

    std::uint32_t h0 = 0x67452301u;
    std::uint32_t h1 = 0xEFCDAB89u;
    std::uint32_t h2 = 0x98BADCFEu;
    std::uint32_t h3 = 0x10325476u;
    std::uint32_t h4 = 0xC3D2E1F0u;

    std::vector<std::uint8_t> msg(input.size());
    if (!input.empty()) {
        std::memcpy(msg.data(), input.data(), input.size());
    }
    const std::uint64_t bit_len = static_cast<std::uint64_t>(msg.size()) * 8ULL;
    msg.push_back(0x80u);
    while ((msg.size() % 64u) != 56u) {
        msg.push_back(0x00u);
    }
    for (std::int32_t shift = 56; shift >= 0; shift -= 8) {
        msg.push_back(static_cast<std::uint8_t>((bit_len >> shift) & 0xFFu));
    }

    for (std::size_t off = 0; off < msg.size(); off += 64u) {
        std::uint32_t w[80]{};
        for (std::size_t i = 0; i < 16u; ++i) {
            w[i] = (static_cast<std::uint32_t>(msg[off + i * 4u]) << 24u) |
                   (static_cast<std::uint32_t>(msg[off + i * 4u + 1u]) << 16u) |
                   (static_cast<std::uint32_t>(msg[off + i * 4u + 2u]) << 8u) |
                   static_cast<std::uint32_t>(msg[off + i * 4u + 3u]);
        }
        for (std::size_t i = 16u; i < 80u; ++i) {
            w[i] = rotl32(w[i - 3u] ^ w[i - 8u] ^ w[i - 14u] ^ w[i - 16u], 1u);
        }

        std::uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (std::size_t i = 0; i < 80u; ++i) {
            std::uint32_t f = 0;
            std::uint32_t k = 0;
            if (i < 20u) {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999u;
            } else if (i < 40u) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1u;
            } else if (i < 60u) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCu;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6u;
            }
            const std::uint32_t temp = rotl32(a, 5u) + f + e + k + w[i];
            e = d;
            d = c;
            c = rotl32(b, 30u);
            b = a;
            a = temp;
        }

        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
    }

    const std::uint32_t hs[5]{h0, h1, h2, h3, h4};
    std::string digest(20u, '\0');
    for (std::size_t i = 0; i < 5u; ++i) {
        digest[i * 4u]      = static_cast<char>((hs[i] >> 24u) & 0xFFu);
        digest[i * 4u + 1u] = static_cast<char>((hs[i] >> 16u) & 0xFFu);
        digest[i * 4u + 2u] = static_cast<char>((hs[i] >> 8u) & 0xFFu);
        digest[i * 4u + 3u] = static_cast<char>(hs[i] & 0xFFu);
    }
    return digest;
}

/// <summary>
/// Encodes raw bytes to Base64 (RFC 4648).
/// 將原始位元組編碼為 Base64（RFC 4648）。
/// </summary>
COMPAT_NODISCARD inline auto base64_encode(const string_view input) -> std::string {
    static constexpr char TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((input.size() + 2u) / 3u) * 4u);

    std::size_t i = 0;
    while (i + 2u < input.size()) {
        const std::uint32_t triple =
            (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i])) << 16u) |
            (static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i + 1u])) << 8u) |
            static_cast<std::uint32_t>(static_cast<std::uint8_t>(input[i + 2u]));
        out.push_back(TABLE[(triple >> 18u) & 0x3Fu]);
        out.push_back(TABLE[(triple >> 12u) & 0x3Fu]);
        out.push_back(TABLE[(triple >> 6u) & 0x3Fu]);
        out.push_back(TABLE[triple & 0x3Fu]);
        i += 3u;
    }

    if (i < input.size()) {
        const std::uint32_t b0 = static_cast<std::uint8_t>(input[i]);
        const std::uint32_t b1 = (i + 1u < input.size()) ? static_cast<std::uint8_t>(input[i + 1u]) : 0u;
        const std::uint32_t triple = (b0 << 16u) | (b1 << 8u);
        out.push_back(TABLE[(triple >> 18u) & 0x3Fu]);
        out.push_back(TABLE[(triple >> 12u) & 0x3Fu]);
        out.push_back((i + 1u < input.size()) ? TABLE[(triple >> 6u) & 0x3Fu] : '=');
        out.push_back('=');
    }
    return out;
}

/// <summary>
/// Computes the RFC 6455 Sec-WebSocket-Accept header value from Sec-WebSocket-Key.
/// 由 Sec-WebSocket-Key 計算 RFC 6455 Sec-WebSocket-Accept 回應標頭值。
/// </summary>
COMPAT_NODISCARD inline auto compute_websocket_accept(const string_view client_key) -> std::string {
    std::string combined(trim(client_key));
    combined += "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    return base64_encode(sha1_digest(combined));
}

} // namespace detail

} // namespace httplib23
// <<< END MODULE: src/detail/utils.hpp

// >>> BEGIN MODULE: src/detail/logger.hpp
// filepath: src/detail/logger.hpp
/**
 * @file logger.hpp
 * @brief Asynchronous producer-consumer logging engine with source_location capture.
 *        非同步生產者-消費者日誌引擎，支援零巨集 source_location 追蹤。
 */


namespace httplib23 {

// ============================================================================
// 2.1 Asynchronous Logging Engine (Producer-Consumer Pattern)
// ============================================================================

enum class LogLevel : uint8_t {
    DEBUG = 0,
    INFO  = 1,
    WARN  = 2,
    ERROR = 3,
    OFF   = 4
};

HTTPLIB23_NODISCARD inline constexpr string_view level_to_string(const LogLevel level) noexcept {
    switch (level) {
        case LogLevel::DEBUG: return "DEBUG";
        case LogLevel::INFO:  return "INFO";
        case LogLevel::WARN:  return "WARN";
        case LogLevel::ERROR: return "ERROR";
        case LogLevel::OFF:   return "OFF";
        default:              return "LOG";
    }
}

class Logger {
public:
    using LogCallback = std::function<void(LogLevel level, string_view msg)>;

private:
    struct LogEntry {
        LogLevel level{LogLevel::INFO};
        std::string message{};
    };

    std::atomic<LogLevel> m_level{LogLevel::INFO};
    LogCallback m_custom_sink{nullptr};
    // Double-buffered log queues: producers append to m_front_buffer while consumer swaps & drains m_back_buffer.
    // 雙緩衝日誌佇列：生產者寫入 m_front_buffer，背景執行緒 O(1) 交換至 m_back_buffer 整批輸出。
    std::vector<LogEntry> m_front_buffer{};
    std::vector<LogEntry> m_back_buffer{};
    std::mutex m_mutex{};
    std::condition_variable m_cv{};
    std::condition_variable m_flush_cv{};
    std::uint64_t m_submitted_seq{0};
    std::uint64_t m_flushed_seq{0};
    std::thread m_bg_thread{};
    std::atomic<bool> m_running{true};

    COMPAT_NODISCARD static auto extract_filename(const string_view path) noexcept -> string_view {
        const std::size_t pos = path.find_last_of("/\\");
        if (pos != string_view::npos) return path.substr(pos + 1);
        return path;
    }

    // Lock-free thread-local per-second timestamp cache.
    // 零鎖競爭之執行緒區域每秒時間戳快取。
    COMPAT_NODISCARD static auto get_current_timestamp() noexcept -> string_view {
        thread_local std::time_t cached_sec = -1;
        thread_local char cached_buf[32]{};
        thread_local std::size_t cached_len = 0;

        const auto now = std::chrono::system_clock::now();
        const std::time_t tt = std::chrono::system_clock::to_time_t(now);
        if (tt != cached_sec) {
            std::tm tm_buf{};
#if defined(_WIN32) || defined(_WIN64)
            localtime_s(&tm_buf, &tt);
#else
            localtime_r(&tt, &tm_buf);
#endif
            cached_len = std::strftime(cached_buf, sizeof(cached_buf), "%Y-%m-%d %H:%M:%S", &tm_buf);
            cached_sec = tt;
        }
        return string_view(cached_buf, cached_len);
    }

public:
    static auto instance() noexcept -> Logger& {
        static Logger log;
        return log;
    }

    auto set_level(const LogLevel level) noexcept -> void {
        m_level.store(level, std::memory_order_relaxed);
    }

    COMPAT_NODISCARD auto get_level() const noexcept -> LogLevel {
        return m_level.load(std::memory_order_relaxed);
    }

    COMPAT_NODISCARD auto is_enabled(const LogLevel level) const noexcept -> bool {
        return level >= m_level.load(std::memory_order_relaxed);
    }

    auto set_sink(LogCallback callback) -> void {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_custom_sink = std::move(callback);
    }

    auto log(const LogLevel level,
             const source_location& loc,
             const string_view msg) -> void {
        if (!is_enabled(level)) return;

        const string_view timestamp = get_current_timestamp();
        std::string final_log = compat::format("[{}] [{}] [{}:{}] {}\n",
            timestamp,
            level_to_string(level),
            extract_filename(loc.file_name()),
            loc.line(),
            msg
        );

        push_to_queue(level, std::move(final_log));
    }

    auto push_to_queue(const LogLevel level, std::string final_log) -> void {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_front_buffer.push_back(LogEntry{level, std::move(final_log)});
            ++m_submitted_seq;
        }
        m_cv.notify_one();
    }

    /// <summary>
    /// Blocks until all log entries enqueued before this call have been written out.
    /// 阻塞等待直到本次呼叫前所有已入隊之日誌項目皆完成輸出。
    /// </summary>
    auto flush() -> void {
        std::unique_lock<std::mutex> lock(m_mutex);
        const std::uint64_t target = m_submitted_seq;
        m_cv.notify_one();
        m_flush_cv.wait(lock, [this, target]() {
            return m_flushed_seq >= target || !m_running.load(std::memory_order_relaxed);
        });
    }

private:
    Logger() {
        m_front_buffer.reserve(256);
        m_back_buffer.reserve(256);
        m_bg_thread = std::thread([this]() {
            std::string batch_out;
            batch_out.reserve(16u * 1024u);

            while (true) {
                LogCallback current_sink = nullptr;
                std::uint64_t batch_seq = 0;
                {
                    std::unique_lock<std::mutex> lock(m_mutex);
                    m_cv.wait(lock, [this]() {
                        return !m_running.load(std::memory_order_relaxed) || !m_front_buffer.empty();
                    });
                    if (!m_running.load(std::memory_order_relaxed) && m_front_buffer.empty()) break;

                    // O(1) double-buffer swap.
                    m_front_buffer.swap(m_back_buffer);
                    batch_seq = m_submitted_seq;
                    current_sink = m_custom_sink;
                }

                if (current_sink) {
                    for (const auto& entry : m_back_buffer) {
                        current_sink(entry.level, entry.message);
                    }
                } else {
                    batch_out.clear();
                    for (const auto& entry : m_back_buffer) {
                        batch_out.append(entry.message.data(), entry.message.size());
                    }
                    if (!batch_out.empty()) {
                        std::fwrite(batch_out.data(), 1, batch_out.size(), stdout);
                        std::fflush(stdout);
                    }
                }
                m_back_buffer.clear();

                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    if (batch_seq > m_flushed_seq) {
                        m_flushed_seq = batch_seq;
                    }
                }
                m_flush_cv.notify_all();
            }
        });
    }

    ~Logger() {
        m_running.store(false, std::memory_order_relaxed);
        m_cv.notify_all();
        m_flush_cv.notify_all();
        if (m_bg_thread.joinable()) {
            m_bg_thread.join();
        }
    }
};

#if defined(HTTPLIB23_CPP20) && defined(__cpp_lib_format) && defined(__cpp_lib_source_location)
template <typename... Args>
struct log_location_fmt {
    std::format_string<Args...> fmt;
    std::source_location loc;

    template <typename S>
        requires std::convertible_to<const S&, std::string_view>
    consteval log_location_fmt(const S& s, std::source_location l = std::source_location::current())
        : fmt(s), loc(l) {}
};

template <typename... Args>
inline void log_debug(
    log_location_fmt<std::type_identity_t<Args>...> fmt_loc,
    Args&&... args) {
    if (!Logger::instance().is_enabled(LogLevel::DEBUG)) return;
    std::string formatted_msg = std::format(fmt_loc.fmt, std::forward<Args>(args)...);
    Logger::instance().log(LogLevel::DEBUG, fmt_loc.loc, formatted_msg);
}

template <typename... Args>
inline void log_info(
    log_location_fmt<std::type_identity_t<Args>...> fmt_loc,
    Args&&... args) {
    if (!Logger::instance().is_enabled(LogLevel::INFO)) return;
    std::string formatted_msg = std::format(fmt_loc.fmt, std::forward<Args>(args)...);
    Logger::instance().log(LogLevel::INFO, fmt_loc.loc, formatted_msg);
}

template <typename... Args>
inline void log_warn(
    log_location_fmt<std::type_identity_t<Args>...> fmt_loc,
    Args&&... args) {
    if (!Logger::instance().is_enabled(LogLevel::WARN)) return;
    std::string formatted_msg = std::format(fmt_loc.fmt, std::forward<Args>(args)...);
    Logger::instance().log(LogLevel::WARN, fmt_loc.loc, formatted_msg);
}

template <typename... Args>
inline void log_error(
    log_location_fmt<std::type_identity_t<Args>...> fmt_loc,
    Args&&... args) {
    if (!Logger::instance().is_enabled(LogLevel::ERROR)) return;
    std::string formatted_msg = std::format(fmt_loc.fmt, std::forward<Args>(args)...);
    Logger::instance().log(LogLevel::ERROR, fmt_loc.loc, formatted_msg);
}
#else
struct log_location_fmt {
    string_view fmt;
    source_location loc;

    log_location_fmt(const char* s, source_location l = source_location::current())
        : fmt(s), loc(l) {}
    log_location_fmt(const std::string& s, source_location l = source_location::current())
        : fmt(s), loc(l) {}
    log_location_fmt(string_view s, source_location l = source_location::current())
        : fmt(s), loc(l) {}
};

template <typename... Args>
inline void log_debug(log_location_fmt fmt_loc, Args&&... args) {
    if (!Logger::instance().is_enabled(LogLevel::DEBUG)) return;
    std::string formatted_msg = compat::format(fmt_loc.fmt, std::forward<Args>(args)...);
    Logger::instance().log(LogLevel::DEBUG, fmt_loc.loc, formatted_msg);
}

template <typename... Args>
inline void log_info(log_location_fmt fmt_loc, Args&&... args) {
    if (!Logger::instance().is_enabled(LogLevel::INFO)) return;
    std::string formatted_msg = compat::format(fmt_loc.fmt, std::forward<Args>(args)...);
    Logger::instance().log(LogLevel::INFO, fmt_loc.loc, formatted_msg);
}

template <typename... Args>
inline void log_warn(log_location_fmt fmt_loc, Args&&... args) {
    if (!Logger::instance().is_enabled(LogLevel::WARN)) return;
    std::string formatted_msg = compat::format(fmt_loc.fmt, std::forward<Args>(args)...);
    Logger::instance().log(LogLevel::WARN, fmt_loc.loc, formatted_msg);
}

template <typename... Args>
inline void log_error(log_location_fmt fmt_loc, Args&&... args) {
    if (!Logger::instance().is_enabled(LogLevel::ERROR)) return;
    std::string formatted_msg = compat::format(fmt_loc.fmt, std::forward<Args>(args)...);
    Logger::instance().log(LogLevel::ERROR, fmt_loc.loc, formatted_msg);
}
#endif

} // namespace httplib23
// <<< END MODULE: src/detail/logger.hpp

// >>> BEGIN MODULE: src/detail/http_message.hpp
// filepath: src/detail/http_message.hpp
/**
 * @file http_message.hpp
 * @brief HTTP Request, Response, and HandlerFunc data structures.
 *        HTTP Request、Response 與 HandlerFunc 核心資料結構。
 */


namespace httplib23 {

// ============================================================================
// 3. Request & Response Objects
// ============================================================================

struct Request {
    Method method = Method::GET;
    std::string path;
    std::string raw_target;
    HeaderMap headers;
    std::string body;
    std::map<std::string, std::string> query_params;
    std::unordered_map<std::string, std::string> path_params;
    std::string remote_ip{};

    /// <summary>
    /// Finds a header value by key using transparent zero-allocation lookup on C++20+.
    /// 依據鍵值查詢標頭值（C++20+ 採用透明零配置查詢）。
    /// </summary>
    COMPAT_NODISCARD auto get_header_view(const string_view key) const noexcept -> optional<string_view> {
#if defined(HTTPLIB23_CPP20) && defined(__cpp_lib_generic_unordered_lookup)
        const auto it = headers.find(key);
#else
        const auto it = headers.find(std::string(key));
#endif
        if (it != headers.end()) return string_view(it->second);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_header(const string_view key) const noexcept -> optional<std::string> {
        const auto view = get_header_view(key);
        if (view.has_value()) return std::string(*view);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_param_view(const string_view key) const noexcept -> optional<string_view> {
        const auto it = query_params.find(std::string(key));
        if (it != query_params.end()) return string_view(it->second);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_param(const string_view key) const noexcept -> optional<std::string> {
        const auto it = query_params.find(std::string(key));
        if (it != query_params.end()) return it->second;
        return nullopt;
    }

    COMPAT_NODISCARD auto get_path_param_view(const string_view key) const noexcept -> optional<string_view> {
        const auto it = path_params.find(std::string(key));
        if (it != path_params.end()) return string_view(it->second);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_path_param(const string_view key) const noexcept -> optional<std::string> {
        const auto it = path_params.find(std::string(key));
        if (it != path_params.end()) return it->second;
        return nullopt;
    }
};

struct FileResponseSpec {
    std::string path{};
    std::uint64_t offset{0};
    std::uint64_t length{0};
    std::uint64_t total_size{0};
    bool active{false};
};

struct Response {
    int32_t status = 200;
    HeaderMap headers;
    std::string body;
    bool chunked{false};
    FileResponseSpec file{};

    void set_content(const string_view content, const string_view content_type = "text/plain") {
        if (detail::contains_crlf(content_type)) {
            throw std::invalid_argument("CRLF injection detected in Content-Type");
        }
        file.active = false;
        body = std::string(content);
        headers["Content-Type"] = std::string(content_type);
    }

    /// <summary>
    /// Configures the response to transmit a file range using OS zero-copy (Windows TransmitFile).
    /// 設定回應以作業系統零拷貝（Windows TransmitFile）傳輸指定檔案區段。
    /// </summary>
    auto set_file(
        std::string file_path,
        const string_view content_type,
        const std::uint64_t offset,
        const std::uint64_t length,
        const std::uint64_t total_size
    ) -> void {
        if (detail::contains_crlf(content_type)) {
            throw std::invalid_argument("CRLF injection detected in Content-Type");
        }
        body.clear();
        file.path = std::move(file_path);
        file.offset = offset;
        file.length = length;
        file.total_size = total_size;
        file.active = true;
        chunked = false;
        headers["Content-Type"] = std::string(content_type);
        headers["Accept-Ranges"] = "bytes";
    }

    auto set_chunked(const bool enable = true) noexcept -> void {
        chunked = enable;
    }

    void set_json(std::string json_content) {
        set_content(std::move(json_content), "application/json; charset=utf-8");
    }

    void set_header(std::string key, std::string value) {
        if (detail::contains_crlf(key) || detail::contains_crlf(value)) {
            throw std::invalid_argument("CRLF injection detected in Header key or value");
        }
        headers[std::move(key)] = std::move(value);
    }

    COMPAT_NODISCARD auto get_header_view(const string_view key) const noexcept -> optional<string_view> {
#if defined(HTTPLIB23_CPP20) && defined(__cpp_lib_generic_unordered_lookup)
        const auto it = headers.find(key);
#else
        const auto it = headers.find(std::string(key));
#endif
        if (it != headers.end()) return string_view(it->second);
        return nullopt;
    }

    COMPAT_NODISCARD auto get_header(const string_view key) const noexcept -> optional<std::string> {
        const auto view = get_header_view(key);
        if (view.has_value()) return std::string(*view);
        return nullopt;
    }

    void set_redirect(const string_view location, const int32_t redirect_status = 302) {
        if (detail::contains_crlf(location)) {
            throw std::invalid_argument("CRLF injection detected in Redirect Location");
        }
        status = redirect_status;
        headers["Location"] = std::string(location);
    }

    bool keep_alive = true;

    HTTPLIB23_NODISCARD std::string serialize_headers() const {
        std::string res;
        res.reserve(256 + headers.size() * 64);
        res += "HTTP/1.1 " + std::to_string(status) + " " + std::string(get_status_message(status)) + "\r\n";

        bool has_content_length = false;
        bool has_transfer_encoding = false;
        bool has_server = false;
        bool has_connection = false;

        for (const auto& kv : headers) {
            const auto& k = kv.first;
            const auto& v = kv.second;
            if (CaseInsensitiveCompare{}(k, "Content-Length")) has_content_length = true;
            if (CaseInsensitiveCompare{}(k, "Transfer-Encoding")) has_transfer_encoding = true;
            if (CaseInsensitiveCompare{}(k, "Server")) has_server = true;
            if (CaseInsensitiveCompare{}(k, "Connection")) has_connection = true;
            res += k + ": " + v + "\r\n";
        }

        if (chunked) {
            if (!has_transfer_encoding) {
                res += "Transfer-Encoding: chunked\r\n";
            }
        } else if (!has_content_length) {
            const std::uint64_t len = file.active ? file.length : static_cast<std::uint64_t>(body.size());
            res += "Content-Length: " + std::to_string(len) + "\r\n";
        }
        if (!has_server) {
            res += "Server: httplib23/1.0 (High Performance Engine)\r\n";
        }
        if (!has_connection) {
            if (keep_alive) {
                res += "Connection: keep-alive\r\n";
            } else {
                res += "Connection: close\r\n";
            }
        }
        res += "\r\n";
        return res;
    }
};

using HandlerFunc = std::function<void(const Request&, Response&)>;

} // namespace httplib23
// <<< END MODULE: src/detail/http_message.hpp

// >>> BEGIN MODULE: src/detail/openapi.hpp
// filepath: src/detail/openapi.hpp
/**
 * @file openapi.hpp
 * @brief Route metadata, FluentRoute API, OpenAPI 3.0.3 generator, Swagger UI and Scalar UI.
 *        路由元資料、FluentRoute 鏈式 API、OpenAPI 3.0.3 產生器、Swagger UI 與 Scalar UI。
 */


namespace httplib23 {

// ============================================================================
// 4. OpenAPI & Swagger UI / Scalar UI Documentation Generator
// ============================================================================

struct ParameterMeta {
    std::string name;
    std::string description;
    bool required = true;
    std::string in_type = "query"; // "query", "path", "header"
    std::string data_type = "string";
};

struct ResponseMeta {
    int32_t status_code = 200;
    std::string description;
    std::string content_type = "application/json";
};

struct RequestBodyMeta {
    std::string description;
    std::string example_json;
    std::string schema_json;
    bool required = true;
    std::string content_type = "application/json";

    RequestBodyMeta() = default;
    RequestBodyMeta(std::string desc, std::string example = "", std::string schema = "", bool req = true, std::string c_type = "application/json")
        : description(std::move(desc)), example_json(std::move(example)), schema_json(std::move(schema)), required(req), content_type(std::move(c_type)) {}
};

struct RouteMeta {
    Method method = Method::GET;
    std::string pattern;
    std::string summary;
    std::string description;
    std::vector<std::string> tags;
    std::vector<ParameterMeta> parameters;
    optional<RequestBodyMeta> request_body;
    std::vector<ResponseMeta> responses;
};

struct RouteEntry {
    RouteMeta meta;
    HandlerFunc handler;
};

class FluentRoute {
private:
    RouteMeta& m_meta;
    HandlerFunc& m_handler;

public:
    FluentRoute(RouteMeta& meta, HandlerFunc& handler) noexcept : m_meta(meta), m_handler(handler) {}

    FluentRoute& tag(std::string tag_name) {
        m_meta.tags.push_back(std::move(tag_name));
        return *this;
    }

    FluentRoute& summary(std::string sum) {
        m_meta.summary = std::move(sum);
        return *this;
    }

    FluentRoute& description(std::string desc) {
        m_meta.description = std::move(desc);
        return *this;
    }

    FluentRoute& param(std::string name, std::string description = "", bool required = true, std::string in_type = "query", std::string data_type = "string") {
        ParameterMeta p;
        p.name = std::move(name);
        p.description = std::move(description);
        p.required = required;
        p.in_type = std::move(in_type);
        p.data_type = std::move(data_type);
        m_meta.parameters.push_back(std::move(p));
        return *this;
    }

    FluentRoute& body(std::string description, std::string example_json = "", std::string schema_json = "", bool required = true) {
        RequestBodyMeta rb;
        rb.description = std::move(description);
        rb.example_json = std::move(example_json);
        rb.schema_json = std::move(schema_json);
        rb.required = required;
        m_meta.request_body = std::move(rb);
        return *this;
    }

    FluentRoute& body(RequestBodyMeta rb) {
        m_meta.request_body = std::move(rb);
        return *this;
    }

    FluentRoute& response(int32_t status_code, std::string description, std::string content_type = "application/json") {
        ResponseMeta r;
        r.status_code = status_code;
        r.description = std::move(description);
        r.content_type = std::move(content_type);
        m_meta.responses.push_back(std::move(r));
        return *this;
    }

    void handle(HandlerFunc fn) {
        m_handler = std::move(fn);
    }
};

class OpenApiGenerator {
public:
    HTTPLIB23_NODISCARD static std::string generate_spec(const std::vector<RouteEntry>& routes, const string_view title = "httplib23 API", const string_view version = "1.0.0") {
        std::string json;
        json.reserve(4096);
        json += compat::format("{\n  \"openapi\": \"3.0.3\",\n  \"info\": {\n    \"title\": \"{}\",\n    \"version\": \"{}\"\n  },\n  \"paths\": {\n", detail::escape_json(title), detail::escape_json(version));

        std::map<std::string, std::vector<const RouteEntry*>> path_map;
        for (const auto& entry : routes) {
            path_map[entry.meta.pattern].push_back(&entry);
        }

        bool first_path = true;
        for (const auto& kv : path_map) {
            const auto& path = kv.first;
            const auto& entry_list = kv.second;
            if (!first_path) json += ",\n";
            first_path = false;

            std::string openapi_path = path;
            size_t pos = 0;
            while ((pos = openapi_path.find(':', pos)) != std::string::npos) {
                size_t end = openapi_path.find('/', pos);
                if (end == std::string::npos) end = openapi_path.size();
                std::string param_name = openapi_path.substr(pos + 1, end - pos - 1);
                openapi_path.replace(pos, end - pos, "{" + param_name + "}");
                pos += param_name.size() + 2;
            }

            json += compat::format("    \"{}\": {\n", detail::escape_json(openapi_path));
            bool first_method = true;
            for (const auto* entry_ptr : entry_list) {
                const auto& meta = entry_ptr->meta;
                if (!first_method) json += ",\n";
                first_method = false;

                const std::string method_lower = [] (string_view s) {
                    std::string res;
                    for (size_t i = 0; i < s.size(); ++i) res += static_cast<char>(std::tolower(static_cast<uint8_t>(s[i])));
                    return res;
                }(method_to_string(meta.method));

                json += compat::format("      \"{}\": {\n", method_lower);
                json += compat::format("        \"summary\": \"{}\",\n", detail::escape_json(meta.summary));
                json += compat::format("        \"description\": \"{}\"", detail::escape_json(meta.description));

                if (!meta.tags.empty()) {
                    json += ",\n        \"tags\": [";
                    for (size_t i = 0; i < meta.tags.size(); ++i) {
                        if (i > 0) json += ", ";
                        json += compat::format("\"{}\"", detail::escape_json(meta.tags[i]));
                    }
                    json += "]";
                }

                if (!meta.parameters.empty()) {
                    json += ",\n        \"parameters\": [\n";
                    for (size_t i = 0; i < meta.parameters.size(); ++i) {
                        const auto& p = meta.parameters[i];
                        if (i > 0) json += ",\n";
                        json += compat::format("          {\n            \"name\": \"{}\",\n            \"in\": \"{}\",\n            \"required\": {},\n            \"description\": \"{}\",\n            \"schema\": { \"type\": \"{}\" }\n          }", detail::escape_json(p.name), detail::escape_json(p.in_type), (p.required ? "true" : "false"), detail::escape_json(p.description), detail::escape_json(p.data_type));
                    }
                    json += "\n        ]";
                }

                if (meta.request_body.has_value()) {
                    const auto& rb = *meta.request_body;
                    json += ",\n        \"requestBody\": {\n";
                    if (!rb.description.empty()) {
                        json += compat::format("          \"description\": \"{}\",\n", detail::escape_json(rb.description));
                    }
                    json += compat::format("          \"required\": {},\n", (rb.required ? "true" : "false"));
                    const std::string content_type = rb.content_type.empty() ? "application/json" : rb.content_type;
                    json += compat::format("          \"content\": {\n            \"{}\": {\n", detail::escape_json(content_type));

                    const bool schema_valid = !rb.schema_json.empty() && detail::validate_json_syntax(rb.schema_json);
                    const std::string schema_val = schema_valid ? rb.schema_json : "{ \"type\": \"object\" }";
                    json += "              \"schema\": " + schema_val;

                    if (!rb.example_json.empty() && detail::validate_json_syntax(rb.example_json)) {
                        json += ",\n              \"example\": " + rb.example_json;
                    }
                    json += "\n            }\n          }\n        }";
                }

                json += ",\n        \"responses\": {\n";
                if (meta.responses.empty()) {
                    json += "          \"200\": { \"description\": \"OK\" }\n";
                } else {
                    for (size_t i = 0; i < meta.responses.size(); ++i) {
                        const auto& r = meta.responses[i];
                        if (i > 0) json += ",\n";
                        json += compat::format("          \"{}\": { \"description\": \"{}\" }", r.status_code, detail::escape_json(r.description));
                    }
                    json += "\n";
                }
                json += "        }\n";
                json += "      }";
            }
            json += "\n    }";
        }
        json += "\n  }\n}";
        return json;
    }
};

class SwaggerDocGenerator {
public:
    COMPAT_NODISCARD static auto generate_html(const string_view openapi_url, const string_view title = "Swagger UI") -> std::string {
        std::string html = "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n  <meta charset=\"UTF-8\">\n  <title>";
        html += detail::escape_html(title);
        html += "</title>\n  <link rel=\"stylesheet\" type=\"text/css\" href=\"https://unpkg.com/swagger-ui-dist@5/swagger-ui.css\" />\n  <style>\n    html { box-sizing: border-box; overflow-y: scroll; }\n    *, *:before, *:after { box-sizing: inherit; }\n    body { margin:0; background: #fafafa; }\n  </style>\n</head>\n<body>\n  <div id=\"swagger-ui\"></div>\n  <script src=\"https://unpkg.com/swagger-ui-dist@5/swagger-ui-bundle.js\" charset=\"UTF-8\"></script>\n  <script src=\"https://unpkg.com/swagger-ui-dist@5/swagger-ui-standalone-preset.js\" charset=\"UTF-8\"></script>\n  <script>\n    window.onload = function() {\n      window.ui = SwaggerUIBundle({\n        url: \"";
        html += detail::escape_js_string(openapi_url);
        html += "\",\n        dom_id: '#swagger-ui',\n        deepLinking: true,\n        presets: [\n          SwaggerUIBundle.presets.apis,\n          SwaggerUIStandalonePreset\n        ],\n        plugins: [\n          SwaggerUIBundle.plugins.DownloadUrl\n        ],\n        layout: \"StandaloneLayout\"\n      });\n    };\n  </script>\n</body>\n</html>";
        return html;
    }
};

class ScalarDocGenerator {
public:
    COMPAT_NODISCARD static auto generate_html(const string_view openapi_url, const string_view title = "Scalar API Reference") -> std::string {
        std::string html = "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n  <meta charset=\"UTF-8\">\n  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n  <title>";
        html += detail::escape_html(title);
        html += "</title>\n</head>\n<body>\n  <script id=\"api-reference\" data-url=\"";
        html += detail::escape_html(openapi_url);
        html += "\"></script>\n  <script src=\"https://cdn.jsdelivr.net/npm/@scalar/api-reference\"></script>\n</body>\n</html>";
        return html;
    }
};

} // namespace httplib23
// <<< END MODULE: src/detail/openapi.hpp

// >>> BEGIN MODULE: src/detail/router.hpp
// filepath: src/detail/router.hpp
/**
 * @file router.hpp
 * @brief Zero-allocation path-compressed Radix Tree HTTP router with dynamic parameter support.
 *        零配置路徑壓縮 Radix Tree HTTP 路由引擎，支援靜態前綴壓縮與動態路徑參數。
 */


namespace httplib23 {

// ============================================================================
// 5. High Performance Zero-Allocation Compressed Radix Tree Router
// ============================================================================

/// <summary>
/// Non-owning view of a captured path parameter name and value (zero heap allocation).
/// 擷取之路徑參數鍵值對唯讀視圖（零堆積配置）。
/// </summary>
struct ParamView {
    string_view name{};
    string_view value{};
};

class Router {
private:
    struct RadixNode {
        std::string prefix{};
        std::string param_name{};
        bool is_param{false};
        std::unordered_map<Method, RouteEntry> handlers{};
        std::vector<std::unique_ptr<RadixNode>> static_children{};
        std::unique_ptr<RadixNode> param_child{};
    };

    struct PatternToken {
        std::string text{};
        bool is_param{false};
    };

    RadixNode m_root{};
    std::vector<RouteEntry> m_routes_flat{};

    /// <summary>
    /// Computes the longest common prefix length between two string views.
    /// 計算兩個 string_view 之最長共同前綴長度。
    /// </summary>
    COMPAT_NODISCARD static auto common_prefix_len(const string_view a, const string_view b) noexcept -> std::size_t {
        const std::size_t n = (a.size() < b.size()) ? a.size() : b.size();
        std::size_t i = 0;
        while (i < n && a[i] == b[i]) {
            ++i;
        }
        return i;
    }

    /// <summary>
    /// Tokenizes a route pattern into alternating literal runs and parameter captures.
    /// 將路由樣式切分為交替之靜態字面區段與動態參數區段。
    /// </summary>
    COMPAT_NODISCARD static auto tokenize_pattern(const string_view pattern) -> std::vector<PatternToken> {
        std::vector<PatternToken> tokens;
        std::size_t i = 0;
        std::string literal;

        while (i < pattern.size()) {
            if (pattern[i] == '{') {
                const std::size_t close = pattern.find('}', i + 1);
                if (close != string_view::npos) {
                    if (!literal.empty()) {
                        tokens.push_back(PatternToken{std::move(literal), false});
                        literal.clear();
                    }
                    tokens.push_back(PatternToken{std::string(pattern.substr(i + 1, close - i - 1)), true});
                    i = close + 1;
                    continue;
                }
            } else if (pattern[i] == ':' && (i == 0 || pattern[i - 1] == '/')) {
                const std::size_t slash = pattern.find('/', i + 1);
                const std::size_t end = (slash == string_view::npos) ? pattern.size() : slash;
                if (!literal.empty()) {
                    tokens.push_back(PatternToken{std::move(literal), false});
                    literal.clear();
                }
                tokens.push_back(PatternToken{std::string(pattern.substr(i + 1, end - i - 1)), true});
                i = end;
                continue;
            }
            literal.push_back(pattern[i]);
            ++i;
        }

        if (!literal.empty()) {
            tokens.push_back(PatternToken{std::move(literal), false});
        }
        return tokens;
    }

    /// <summary>
    /// Inserts a static literal run into the radix tree, splitting existing edges on shared prefix.
    /// 將靜態字面區段插入 Radix Tree，於共同前綴處自動分裂既有節點。
    /// </summary>
    static auto insert_static(RadixNode* parent, const string_view literal) -> RadixNode* {
        string_view remaining = literal;
        RadixNode* current = parent;

        while (!remaining.empty()) {
            RadixNode* match_child = nullptr;
            std::size_t lcp = 0;

            for (auto& child : current->static_children) {
                const std::size_t c = common_prefix_len(child->prefix, remaining);
                if (c > 0) {
                    match_child = child.get();
                    lcp = c;
                    break;
                }
            }

            if (!match_child) {
                auto node = std::make_unique<RadixNode>();
                node->prefix = std::string(remaining);
                RadixNode* ptr = node.get();
                current->static_children.push_back(std::move(node));
                return ptr;
            }

            if (lcp < match_child->prefix.size()) {
                // Split existing compressed edge at lcp while preserving node handle references.
                // 於共同前綴長度 lcp 處分裂既有壓縮邊，並保留既有 RouteEntry 參考有效性。
                auto split_tail = std::make_unique<RadixNode>();
                split_tail->prefix = match_child->prefix.substr(lcp);
                split_tail->handlers = std::move(match_child->handlers);
                split_tail->static_children = std::move(match_child->static_children);
                split_tail->param_child = std::move(match_child->param_child);
                split_tail->param_name = std::move(match_child->param_name);

                match_child->prefix.resize(lcp);
                match_child->handlers.clear();
                match_child->static_children.clear();
                match_child->param_child.reset();
                match_child->param_name.clear();
                match_child->static_children.push_back(std::move(split_tail));
            }

            remaining = remaining.substr(lcp);
            current = match_child;
        }
        return current;
    }

    auto collect_routes_recursive(const RadixNode* node, std::vector<RouteEntry>& routes) const -> void {
        for (const auto& pair : node->handlers) {
            routes.push_back(pair.second);
        }
        for (const auto& child : node->static_children) {
            collect_routes_recursive(child.get(), routes);
        }
        if (node->param_child) {
            collect_routes_recursive(node->param_child.get(), routes);
        }
    }

    COMPAT_NODISCARD static auto match_node(
        const RadixNode* node,
        const string_view remaining,
        const Method method,
        HandlerFunc& out_handler,
        ParamView* out_params,
        const std::size_t max_params,
        std::size_t& out_count,
        const bool allow_get_fallback
    ) noexcept -> bool {
        if (remaining.empty()) {
            const auto it = node->handlers.find(method);
            if (it != node->handlers.end()) {
                out_handler = it->second.handler;
                return true;
            }
            if (allow_get_fallback && method == Method::HEAD) {
                const auto get_it = node->handlers.find(Method::GET);
                if (get_it != node->handlers.end()) {
                    out_handler = get_it->second.handler;
                    return true;
                }
            }
            return false;
        }

        // Priority 1: Static compressed prefix children (exact literal beats wildcard param).
        // 優先權 1：靜態壓縮前綴子節點（精確字面匹配優先於動態參數）。
        for (const auto& child : node->static_children) {
            const string_view pfx(child->prefix);
            if (remaining.size() >= pfx.size() &&
                std::memcmp(remaining.data(), pfx.data(), pfx.size()) == 0) {
                const std::size_t saved_count = out_count;
                if (match_node(child.get(), remaining.substr(pfx.size()), method,
                               out_handler, out_params, max_params, out_count, allow_get_fallback)) {
                    return true;
                }
                out_count = saved_count;
            }
        }

        // Priority 2: Dynamic parameter child capturing until next '/' or end.
        // 優先權 2：動態參數子節點，擷取至下一個 '/' 或結尾。
        if (node->param_child) {
            const std::size_t slash = remaining.find('/');
            const std::size_t seg_len = (slash == string_view::npos) ? remaining.size() : slash;
            if (seg_len > 0) {
                const std::size_t saved_count = out_count;
                if (out_params && out_count < max_params) {
                    out_params[out_count] = ParamView{
                        string_view(node->param_child->param_name),
                        remaining.substr(0, seg_len)
                    };
                    ++out_count;
                }
                if (match_node(node->param_child.get(), remaining.substr(seg_len), method,
                               out_handler, out_params, max_params, out_count, allow_get_fallback)) {
                    return true;
                }
                out_count = saved_count;
            }
        }

        return false;
    }

public:
    /// <summary>
    /// Registers a route handler under the given HTTP method and path pattern.
    /// 註冊指定 HTTP 動詞與路徑樣式之路由處理器。
    /// </summary>
    auto add_route(const Method method, std::string path, std::string summary = "") -> RouteEntry& {
        if (path.empty() || path[0] != '/') {
            throw std::invalid_argument("Route path must start with '/'");
        }

        const auto tokens = tokenize_pattern(path);
        RadixNode* current = &m_root;

        for (const auto& tok : tokens) {
            if (!tok.is_param) {
                current = insert_static(current, tok.text);
            } else {
                if (!current->param_child) {
                    auto pnode = std::make_unique<RadixNode>();
                    pnode->is_param = true;
                    pnode->param_name = tok.text;
                    current->param_child = std::move(pnode);
                } else if (current->param_child->param_name != tok.text) {
                    current->param_child->param_name = tok.text;
                }
                current = current->param_child.get();
            }
        }

        RouteEntry entry;
        entry.meta.method = method;
        entry.meta.pattern = path;
        entry.meta.summary = std::move(summary);

        current->handlers[method] = entry;
        m_routes_flat.push_back(entry);
        return current->handlers[method];
    }

    /// <summary>
    /// Zero-allocation route matching writing captured parameter views into a caller-owned buffer.
    /// 零配置路由匹配，將擷取之路徑參數視圖寫入呼叫端提供的緩衝區。
    /// </summary>
    COMPAT_NODISCARD auto match_views(
        const Method method,
        const string_view path,
        HandlerFunc& out_handler,
        ParamView* out_params,
        const std::size_t max_params,
        std::size_t& out_count,
        const bool allow_get_fallback = false
    ) const noexcept -> bool {
        out_count = 0;
        if (path.empty()) return false;
        return match_node(&m_root, path, method, out_handler, out_params, max_params, out_count, allow_get_fallback);
    }

    /// <summary>
    /// Backwards-compatible route matching populating a std::unordered_map of path parameters.
    /// 向下相容之路由匹配介面，將擷取之路徑參數填入 std::unordered_map。
    /// </summary>
    COMPAT_NODISCARD auto match(
        const Method method,
        const string_view path,
        HandlerFunc& out_handler,
        std::unordered_map<std::string, std::string>& out_params,
        const bool allow_get_fallback = false
    ) const -> bool {
        static constexpr std::size_t MAX_STACK_PARAMS = 16;
        ParamView views[MAX_STACK_PARAMS]{};
        std::size_t count = 0;
        const bool ok = match_views(method, path, out_handler, views, MAX_STACK_PARAMS, count, allow_get_fallback);
        if (ok) {
            for (std::size_t i = 0; i < count; ++i) {
                out_params[std::string(views[i].name)] = std::string(views[i].value);
            }
        }
        return ok;
    }

    /// <summary>
    /// Returns metadata entries for all registered routes (used by OpenAPI generator).
    /// 回傳所有已註冊路由之元資料清單（供 OpenAPI 產生器使用）。
    /// </summary>
    COMPAT_NODISCARD auto get_routes() const -> std::vector<RouteEntry> {
        std::vector<RouteEntry> routes;
        collect_routes_recursive(&m_root, routes);
        return routes;
    }
};

} // namespace httplib23
// <<< END MODULE: src/detail/router.hpp

// >>> BEGIN MODULE: src/detail/compression.hpp
// filepath: src/detail/compression.hpp
/**
 * @file compression.hpp
 * @brief Optional HTTP response compression middleware supporting gzip (zlib) and zstd
 *        gated by -DHTTPLIB23_ENABLE_ZLIB and -DHTTPLIB23_ENABLE_ZSTD (zero deps by default).
 *        可選式 HTTP 回應壓縮中介層，支援 gzip（zlib）與 zstd，
 *        透過 -DHTTPLIB23_ENABLE_ZLIB 與 -DHTTPLIB23_ENABLE_ZSTD 啟用（預設維持零外部相依）。
 */


#if defined(HTTPLIB23_ENABLE_ZLIB)
    #include <zlib.h>
#endif
#if defined(HTTPLIB23_ENABLE_ZSTD)
    #include <zstd.h>
#endif

namespace httplib23 {

/// <summary>
/// Configuration options for HTTP response compression middleware.
/// HTTP 回應壓縮中介層之組態選項。
/// </summary>
struct CompressionOptions {
    std::size_t min_size{1024u};
    std::int32_t gzip_level{6};
    std::int32_t zstd_level{3};
    bool enable_gzip{true};
    bool enable_zstd{true};
    std::vector<std::string> content_type_allowlist{
        "text/",
        "application/json",
        "application/javascript",
        "application/xml",
        "image/svg+xml",
        "application/wasm"
    };
};

namespace detail {

/// <summary>
/// Checks whether a Content-Type header represents a compressible non-streaming media type.
/// 檢查 Content-Type 是否為可壓縮且非串流之媒體類型。
/// </summary>
COMPAT_NODISCARD inline auto is_compressible_content_type(
    const string_view content_type,
    const std::vector<std::string>& allowlist
) noexcept -> bool {
    if (content_type.empty()) return false;
    std::size_t end = content_type.find(';');
    const string_view raw_mime = trim((end == string_view::npos) ? content_type : content_type.substr(0u, end));

    std::string mime;
    mime.reserve(raw_mime.size());
    for (std::size_t i = 0; i < raw_mime.size(); ++i) {
        mime.push_back(static_cast<char>(std::tolower(static_cast<std::uint8_t>(raw_mime[i]))));
    }

    // Explicitly exclude SSE streaming and already-compressed formats.
    // 明確排除 SSE 串流與已壓縮媒體格式。
    if (mime == "text/event-stream" ||
        mime == "image/png" || mime == "image/jpeg" || mime == "image/gif" || mime == "image/webp" ||
        mime == "application/gzip" || mime == "application/zip" || mime == "application/zstd" ||
        mime == "font/woff2" ||
        starts_with(mime, "video/") || starts_with(mime, "audio/")) {
        return false;
    }

    for (const auto& prefix : allowlist) {
        if (starts_with(mime, prefix)) {
            return true;
        }
    }
    return false;
}

/// <summary>
/// Negotiates the preferred Content-Encoding ("zstd", "gzip", or "") from Accept-Encoding
/// honoring RFC 7231 q-values (q=0 excluded, zstd preferred on ties).
/// 依據 RFC 7231 q-value 協商最佳 Content-Encoding（排除 q=0，同分優先選用 zstd）。
/// </summary>
COMPAT_NODISCARD inline auto negotiate_encoding(
    const string_view accept_encoding,
    const bool allow_zstd,
    const bool allow_gzip
) noexcept -> std::string {
    if (accept_encoding.empty() || (!allow_zstd && !allow_gzip)) return "";

    double q_zstd = -1.0;
    double q_gzip = -1.0;
    double q_wild = -1.0;

    std::size_t pos = 0u;
    while (pos < accept_encoding.size()) {
        const std::size_t comma = accept_encoding.find(',', pos);
        const string_view item = trim(accept_encoding.substr(
            pos, (comma == string_view::npos ? accept_encoding.size() : comma) - pos));
        pos = (comma == string_view::npos) ? accept_encoding.size() : (comma + 1u);
        if (item.empty()) continue;

        const std::size_t semi = item.find(';');
        const string_view raw_tok = trim((semi == string_view::npos) ? item : item.substr(0u, semi));
        double q = 1.0;
        if (semi != string_view::npos) {
            const string_view params = item.substr(semi + 1u);
            const std::size_t qpos = params.find("q=");
            if (qpos == string_view::npos) {
                const std::size_t Qpos = params.find("Q=");
                if (Qpos != string_view::npos) {
                    const string_view qval = trim(params.substr(Qpos + 2u));
                    const std::string qstr(qval.data(), qval.size());
                    char* endp = nullptr;
                    const double parsed = std::strtod(qstr.c_str(), &endp);
                    if (endp != qstr.c_str()) q = parsed;
                }
            } else {
                const string_view qval = trim(params.substr(qpos + 2u));
                const std::string qstr(qval.data(), qval.size());
                char* endp = nullptr;
                const double parsed = std::strtod(qstr.c_str(), &endp);
                if (endp != qstr.c_str()) q = parsed;
            }
        }
        if (q < 0.0) q = 0.0;
        if (q > 1.0) q = 1.0;

        if (CaseInsensitiveCompare{}(raw_tok, "zstd")) {
            q_zstd = q;
        } else if (CaseInsensitiveCompare{}(raw_tok, "gzip") || CaseInsensitiveCompare{}(raw_tok, "x-gzip")) {
            q_gzip = q;
        } else if (raw_tok == "*") {
            q_wild = q;
        }
    }

    const double eff_zstd = allow_zstd ? ((q_zstd >= 0.0) ? q_zstd : ((q_wild >= 0.0) ? q_wild : 0.0)) : 0.0;
    const double eff_gzip = allow_gzip ? ((q_gzip >= 0.0) ? q_gzip : ((q_wild >= 0.0) ? q_wild : 0.0)) : 0.0;

    if (eff_zstd <= 0.0 && eff_gzip <= 0.0) return "";
    if (eff_zstd >= eff_gzip) return "zstd";
    return "gzip";
}

/// <summary>
/// Appends a token to the Vary response header without introducing duplicates.
/// 將指定 Token 附加至 Vary 回應標頭並避免重複項目。
/// </summary>
inline auto append_vary_header(Response& res, const string_view token) -> void {
    const auto existing = res.get_header_view("Vary");
    if (!existing.has_value() || existing->empty()) {
        res.set_header("Vary", std::string(token));
        return;
    }
    std::size_t pos = 0u;
    while (pos < existing->size()) {
        const std::size_t comma = existing->find(',', pos);
        const string_view part = trim(existing->substr(
            pos, (comma == string_view::npos ? existing->size() : comma) - pos));
        if (CaseInsensitiveCompare{}(part, token) || part == "*") {
            return;
        }
        pos = (comma == string_view::npos) ? existing->size() : (comma + 1u);
    }
    res.set_header("Vary", std::string(*existing) + ", " + std::string(token));
}

#if defined(HTTPLIB23_ENABLE_ZLIB)
/// <summary>
/// Compresses input bytes using zlib gzip format (RAII z_stream guard).
/// 使用 zlib gzip 格式壓縮資料（含 RAII z_stream 資源防護）。
/// </summary>
COMPAT_NODISCARD inline auto compress_gzip(const string_view input, const std::int32_t level = 6) -> optional<std::string> {
    struct DeflateGuard {
        z_stream zs{};
        bool active{false};
        ~DeflateGuard() noexcept {
            if (active) {
                (void)::deflateEnd(&zs);
            }
        }
    } guard;

    const int lvl = (level < 0 || level > 9) ? Z_DEFAULT_COMPRESSION : static_cast<int>(level);
    if (::deflateInit2(&guard.zs, lvl, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        return nullopt;
    }
    guard.active = true;

    std::string out;
    out.resize(::deflateBound(&guard.zs, static_cast<uLong>(input.size())));
    guard.zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
    guard.zs.avail_in = static_cast<uInt>(input.size());
    guard.zs.next_out = reinterpret_cast<Bytef*>(&out[0]);
    guard.zs.avail_out = static_cast<uInt>(out.size());

    const int rc = ::deflate(&guard.zs, Z_FINISH);
    if (rc != Z_STREAM_END) {
        return nullopt;
    }
    out.resize(static_cast<std::size_t>(guard.zs.total_out));
    return out;
}

/// <summary>
/// Decompresses gzip-encoded bytes using zlib with bounded output safety.
/// 使用 zlib 解壓縮 gzip 資料。
/// </summary>
COMPAT_NODISCARD inline auto decompress_gzip(const string_view input) -> optional<std::string> {
    struct InflateGuard {
        z_stream zs{};
        bool active{false};
        ~InflateGuard() noexcept {
            if (active) {
                (void)::inflateEnd(&zs);
            }
        }
    } guard;

    if (::inflateInit2(&guard.zs, 15 + 32) != Z_OK) {
        return nullopt;
    }
    guard.active = true;

    guard.zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
    guard.zs.avail_in = static_cast<uInt>(input.size());

    std::string out;
    char buf[16384]{};
    int rc = Z_OK;
    do {
        guard.zs.next_out = reinterpret_cast<Bytef*>(buf);
        guard.zs.avail_out = static_cast<uInt>(sizeof(buf));
        rc = ::inflate(&guard.zs, 0);
        if (rc != Z_OK && rc != Z_STREAM_END) {
            return nullopt;
        }
        const std::size_t produced = sizeof(buf) - static_cast<std::size_t>(guard.zs.avail_out);
        if (produced > 0u) {
            out.append(buf, produced);
        }
    } while (rc == Z_OK);

    return out;
}
#endif

#if defined(HTTPLIB23_ENABLE_ZSTD)
/// <summary>
/// Compresses input bytes using libzstd.
/// 使用 libzstd 壓縮資料。
/// </summary>
COMPAT_NODISCARD inline auto compress_zstd(const string_view input, const std::int32_t level = 3) -> optional<std::string> {
    const std::size_t bound = ::ZSTD_compressBound(input.size());
    std::string out;
    out.resize(bound);
    const std::size_t n = ::ZSTD_compress(&out[0], bound, input.data(), input.size(), static_cast<int>(level));
    if (::ZSTD_isError(n)) {
        return nullopt;
    }
    out.resize(n);
    return out;
}

/// <summary>
/// Decompresses zstd-encoded bytes using libzstd frame size header with streaming fallback.
/// 使用 libzstd 解壓縮資料（優先讀取 Frame Size，並支援串流回退）。
/// </summary>
COMPAT_NODISCARD inline auto decompress_zstd(const string_view input) -> optional<std::string> {
    const unsigned long long content_size = ::ZSTD_getFrameContentSize(input.data(), input.size());
    if (content_size != ZSTD_CONTENTSIZE_ERROR && content_size != ZSTD_CONTENTSIZE_UNKNOWN) {
        std::string out;
        out.resize(static_cast<std::size_t>(content_size));
        const std::size_t n = ::ZSTD_decompress(&out[0], out.size(), input.data(), input.size());
        if (::ZSTD_isError(n)) {
            return nullopt;
        }
        out.resize(n);
        return out;
    }

    ZSTD_DStream* dstream = ::ZSTD_createDStream();
    if (!dstream) return nullopt;
    struct DStreamGuard {
        ZSTD_DStream* ds{nullptr};
        ~DStreamGuard() noexcept {
            if (ds) (void)::ZSTD_freeDStream(ds);
        }
    } guard{dstream};

    if (::ZSTD_isError(::ZSTD_initDStream(dstream))) return nullopt;
    ZSTD_inBuffer in_buf{input.data(), input.size(), 0u};
    std::string out;
    char tmp[16384]{};
    while (in_buf.pos < in_buf.size) {
        ZSTD_outBuffer out_buf{tmp, sizeof(tmp), 0u};
        const std::size_t ret = ::ZSTD_decompressStream(dstream, &out_buf, &in_buf);
        if (::ZSTD_isError(ret)) return nullopt;
        if (out_buf.pos > 0u) {
            out.append(tmp, out_buf.pos);
        }
    }
    return out;
}
#endif

} // namespace detail

/// <summary>
/// Creates a response middleware that negotiates and compresses eligible HTTP payloads
/// using zstd or gzip when compiled with -DHTTPLIB23_ENABLE_ZSTD / -DHTTPLIB23_ENABLE_ZLIB.
/// 建立回應壓縮中介層，於啟用編譯旗標時自動依 Accept-Encoding 執行 zstd 或 gzip 壓縮。
/// </summary>
COMPAT_NODISCARD inline auto make_compression_middleware(CompressionOptions opts = CompressionOptions{}) -> std::function<void(const Request&, Response&)> {
    return [opts](const Request& req, Response& res) -> void {
        if (res.file.active || res.chunked || res.body.size() < opts.min_size) return;
        if (res.status < 200 || res.status == 204 || res.status == 304) return;
        if (res.get_header_view("Content-Encoding").has_value()) return;

        const auto ct_opt = res.get_header_view("Content-Type");
        if (!ct_opt.has_value() || !detail::is_compressible_content_type(*ct_opt, opts.content_type_allowlist)) {
            return;
        }

        detail::append_vary_header(res, "Accept-Encoding");

#if defined(HTTPLIB23_ENABLE_ZSTD)
        const bool can_zstd = opts.enable_zstd;
#else
        const bool can_zstd = false;
#endif
#if defined(HTTPLIB23_ENABLE_ZLIB)
        const bool can_gzip = opts.enable_gzip;
#else
        const bool can_gzip = false;
#endif

        const auto accept_opt = req.get_header_view("Accept-Encoding");
        if (!accept_opt.has_value()) return;
        const std::string chosen = detail::negotiate_encoding(*accept_opt, can_zstd, can_gzip);
        if (chosen.empty()) return;

        optional<std::string> compressed = nullopt;
#if defined(HTTPLIB23_ENABLE_ZSTD)
        if (chosen == "zstd") {
            compressed = detail::compress_zstd(res.body, opts.zstd_level);
        }
#endif
#if defined(HTTPLIB23_ENABLE_ZLIB)
        if (chosen == "gzip") {
            compressed = detail::compress_gzip(res.body, opts.gzip_level);
        }
#endif

        if (compressed.has_value() && compressed->size() < res.body.size()) {
            res.body = std::move(*compressed);
            res.set_header("Content-Encoding", chosen);
        }
    };
}

} // namespace httplib23
// <<< END MODULE: src/detail/compression.hpp

// >>> BEGIN MODULE: src/detail/middleware.hpp
// filepath: src/detail/middleware.hpp
/**
 * @file middleware.hpp
 * @brief Built-in production HTTP middleware factories: CORS, Token-Bucket Rate Limiter,
 *        and Static Files with path traversal protection, HEAD, Range, and TransmitFile.
 *        內建生產級 HTTP 中介層工廠：CORS、權杖桶速率限制器與靜態檔案服務（含路徑穿越防護、Range 與 TransmitFile）。
 */


#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    #include <sys/stat.h>
#else
    #include <sys/stat.h>
#endif

namespace httplib23 {

// ============================================================================
// 13. Built-in Middleware Factories (CORS, Rate Limiter, Static Files)
// ============================================================================

struct CorsOptions {
    std::string allow_origin{"*"};
    std::string allow_methods{"GET, POST, PUT, PATCH, DELETE, OPTIONS, HEAD"};
    std::string allow_headers{"Content-Type, Authorization, X-Requested-With"};
    std::string expose_headers{};
    bool allow_credentials{false};
    std::int32_t max_age_seconds{600};
};

/// <summary>
/// Creates a CORS middleware handling response headers and OPTIONS preflight requests.
/// 建立處理 CORS 回應標頭與 OPTIONS 預檢請求之中介層。
/// </summary>
COMPAT_NODISCARD inline auto make_cors_middleware(CorsOptions opts = CorsOptions{}) -> std::function<bool(Request&, Response&)> {
    return [opts](Request& req, Response& res) -> bool {
        const auto origin_opt = req.get_header_view("Origin");
        if (opts.allow_origin == "*" && !opts.allow_credentials) {
            res.set_header("Access-Control-Allow-Origin", "*");
        } else if (origin_opt.has_value() && (opts.allow_origin == "*" || *origin_opt == opts.allow_origin)) {
            res.set_header("Access-Control-Allow-Origin", std::string(*origin_opt));
            res.set_header("Vary", "Origin");
        }
        res.set_header("Access-Control-Allow-Methods", opts.allow_methods);
        res.set_header("Access-Control-Allow-Headers", opts.allow_headers);
        if (!opts.expose_headers.empty()) {
            res.set_header("Access-Control-Expose-Headers", opts.expose_headers);
        }
        if (opts.allow_credentials) {
            res.set_header("Access-Control-Allow-Credentials", "true");
        }
        if (req.method == Method::OPTIONS && req.get_header_view("Access-Control-Request-Method").has_value()) {
            res.set_header("Access-Control-Max-Age", std::to_string(opts.max_age_seconds));
            res.status = 204;
            res.body.clear();
            return false;
        }
        return true;
    };
}

struct RateLimitOptions {
    double requests_per_second{20.0};
    double burst{20.0};
    std::string key_header{}; // If empty, uses req.remote_ip
};

/// <summary>
/// Creates a thread-safe per-client Token Bucket rate limiter middleware (HTTP 429).
/// 建立執行緒安全之權杖桶速率限制器中介層（超限回傳 HTTP 429 與 Retry-After）。
/// </summary>
COMPAT_NODISCARD inline auto make_rate_limiter_middleware(RateLimitOptions opts = RateLimitOptions{}) -> std::function<bool(Request&, Response&)> {
    struct Bucket {
        double tokens{0.0};
        std::chrono::steady_clock::time_point last_refill{};
    };
    struct State {
        std::mutex mutex{};
        std::unordered_map<std::string, Bucket> buckets{};
    };
    auto state = std::make_shared<State>();

    return [opts, state](Request& req, Response& res) -> bool {
        std::string key;
        if (!opts.key_header.empty()) {
            const auto hv = req.get_header_view(opts.key_header);
            if (hv.has_value()) key = std::string(*hv);
        }
        if (key.empty()) {
            key = req.remote_ip.empty() ? std::string("unknown") : req.remote_ip;
        }

        const auto now = std::chrono::steady_clock::now();
        bool allowed = false;
        std::int32_t retry_after = 1;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            auto it = state->buckets.find(key);
            if (it == state->buckets.end()) {
                Bucket b;
                b.tokens = opts.burst;
                b.last_refill = now;
                it = state->buckets.emplace(std::move(key), b).first;
            }
            const double elapsed_sec = std::chrono::duration<double>(now - it->second.last_refill).count();
            if (elapsed_sec > 0.0) {
                it->second.tokens += elapsed_sec * opts.requests_per_second;
                if (it->second.tokens > opts.burst) {
                    it->second.tokens = opts.burst;
                }
                it->second.last_refill = now;
            }
            if (it->second.tokens >= 1.0) {
                it->second.tokens -= 1.0;
                allowed = true;
            } else {
                const double deficit = 1.0 - it->second.tokens;
                const double wait_sec = (opts.requests_per_second > 0.0) ? (deficit / opts.requests_per_second) : 1.0;
                retry_after = static_cast<std::int32_t>(wait_sec) + 1;
            }
        }

        if (!allowed) {
            res.status = 429;
            res.set_header("Retry-After", std::to_string(retry_after));
            res.set_content("429 Too Many Requests", "text/plain");
            return false;
        }
        return true;
    };
}

struct StaticFilesOptions {
    std::string url_prefix{"/static"};
    std::string root_dir{"./public"};
    std::string index_file{"index.html"};
};

namespace detail {

COMPAT_NODISCARD inline auto is_safe_relative_subpath(const string_view rel) noexcept -> bool {
    if (rel.find('\0') != string_view::npos) return false;
    if (rel.find('\\') != string_view::npos) return false;
    if (rel.find("..") != string_view::npos) return false;
    if (rel.find(':') != string_view::npos) return false;
    return true;
}

COMPAT_NODISCARD inline auto stat_regular_file_size(const std::string& path, std::uint64_t& out_size) noexcept -> bool {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    struct _stat64 st{};
    if (_stat64(path.c_str(), &st) != 0) return false;
    if ((st.st_mode & _S_IFREG) == 0) return false;
    out_size = static_cast<std::uint64_t>(st.st_size);
    return true;
#else
    struct stat st{};
    if (::stat(path.c_str(), &st) != 0) return false;
    if (!S_ISREG(st.st_mode)) return false;
    out_size = static_cast<std::uint64_t>(st.st_size);
    return true;
#endif
}

} // namespace detail

/// <summary>
/// Creates a static files middleware supporting path traversal defense, MIME detection,
/// HTTP Range (206/416), HEAD, and zero-copy TransmitFile delivery.
/// 建立靜態檔案服務中介層，支援路徑穿越防護、MIME 偵測、HTTP Range、HEAD 與 TransmitFile 零拷貝。
/// </summary>
COMPAT_NODISCARD inline auto make_static_files_middleware(StaticFilesOptions opts) -> std::function<bool(Request&, Response&)> {
    // Normalize trailing slashes on prefix and root_dir.
    while (opts.url_prefix.size() > 1 && opts.url_prefix.back() == '/') opts.url_prefix.pop_back();
    while (opts.root_dir.size() > 1 && (opts.root_dir.back() == '/' || opts.root_dir.back() == '\\')) opts.root_dir.pop_back();

    return [opts](Request& req, Response& res) -> bool {
        if (req.method != Method::GET && req.method != Method::HEAD) return true;

        const string_view req_path(req.path);
        const string_view prefix(opts.url_prefix);
        if (!detail::starts_with(req_path, prefix)) return true;
        if (req_path.size() > prefix.size() && req_path[prefix.size()] != '/' && prefix != "/") return true;

        string_view raw_sub = (prefix == "/") ? req_path : req_path.substr(prefix.size());
        const std::string decoded_sub = detail::url_decode(raw_sub);
        if (!detail::is_safe_relative_subpath(decoded_sub)) {
            res.status = 403;
            res.set_content("403 Forbidden", "text/plain");
            return false;
        }

        std::string rel = decoded_sub;
        if (rel.empty() || rel == "/") {
            rel = "/" + opts.index_file;
        } else if (rel.back() == '/') {
            rel += opts.index_file;
        }

        const std::string full_path = opts.root_dir + rel;
        std::uint64_t total_size = 0;
        if (!detail::stat_regular_file_size(full_path, total_size)) {
            return true; // Let router return 404 or handle dynamically.
        }

        const string_view mime = get_mime_type(full_path);
        const auto range_opt = req.get_header_view("Range");
        if (range_opt.has_value()) {
            const auto br = detail::parse_byte_range(*range_opt, total_size);
            if (br.status == detail::ByteRange::Status::Unsatisfiable) {
                res.status = 416;
                res.set_header("Content-Range", "bytes */" + std::to_string(total_size));
                res.set_content("416 Range Not Satisfiable", "text/plain");
                return false;
            }
            if (br.status == detail::ByteRange::Status::Ok) {
                const std::uint64_t len = br.end - br.start + 1;
                res.status = 206;
                res.set_header("Content-Range", "bytes " + std::to_string(br.start) + "-" + std::to_string(br.end) + "/" + std::to_string(total_size));
                res.set_file(full_path, mime, br.start, len, total_size);
                return false;
            }
        }

        res.status = 200;
        res.set_file(full_path, mime, 0, total_size, total_size);
        return false;
    };
}

} // namespace httplib23
// <<< END MODULE: src/detail/middleware.hpp

// >>> BEGIN MODULE: src/detail/multiplexer.hpp
// filepath: src/detail/multiplexer.hpp
/**
 * @file multiplexer.hpp
 * @brief Cross-platform I/O multiplexer abstractions (epoll, io_uring, kqueue) with write-readiness
 *        toggling, cross-thread wakeup (eventfd / EVFILT_USER), and DocOptions configuration.
 *        跨平台 I/O 多路復用引擎抽象（epoll、io_uring、kqueue），支援寫入就緒通知、
 *        跨執行緒喚醒機制（eventfd / EVFILT_USER）與 DocOptions 文件設定。
 */


namespace httplib23 {

// ============================================================================
// 6. Cross-Platform I/O Multiplexer Engine Abstraction
// ============================================================================

namespace detail {

/// <summary>
/// Abstract cross-platform readiness-based I/O multiplexer interface.
/// 跨平台就緒通知式 I/O 多路復用引擎抽象介面。
/// </summary>
class IOMultiplexer {
public:
    using EventCallback = std::function<void(socket_t sock, bool is_read, bool is_write, bool is_error)>;

    virtual ~IOMultiplexer() = default;
    COMPAT_NODISCARD virtual auto add_socket(socket_t sock) -> bool = 0;
    virtual auto remove_socket(socket_t sock) -> bool = 0;
    virtual auto set_write_interest(socket_t sock, bool enable) -> bool = 0;
    virtual auto wake() noexcept -> void = 0;
    virtual auto poll_events(std::int32_t timeout_ms, EventCallback callback) -> void = 0;
};

#if defined(HTTPLIB23_PLATFORM_LINUX)
/// <summary>
/// Linux epoll multiplexer using level-triggered EPOLLIN, on-demand EPOLLOUT, and eventfd wakeup.
/// 採用水平觸發 EPOLLIN、按需 EPOLLOUT 與 eventfd 喚醒之 Linux epoll 多路復用器。
/// </summary>
class EpollMultiplexer final : public IOMultiplexer {
private:
    int m_epoll_fd{-1};
    int m_wake_fd{-1};

public:
    EpollMultiplexer() noexcept {
        m_epoll_fd = ::epoll_create1(EPOLL_CLOEXEC);
        if (m_epoll_fd != -1) {
            m_wake_fd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
            if (m_wake_fd != -1) {
                epoll_event ev{};
                ev.events = EPOLLIN;
                ev.data.fd = m_wake_fd;
                if (::epoll_ctl(m_epoll_fd, EPOLL_CTL_ADD, m_wake_fd, &ev) != 0) {
                    ::close(m_wake_fd);
                    m_wake_fd = -1;
                }
            }
        }
    }

    ~EpollMultiplexer() override {
        if (m_wake_fd != -1) {
            ::close(m_wake_fd);
            m_wake_fd = -1;
        }
        if (m_epoll_fd != -1) {
            ::close(m_epoll_fd);
            m_epoll_fd = -1;
        }
    }

    EpollMultiplexer(const EpollMultiplexer&) = delete;
    auto operator=(const EpollMultiplexer&) -> EpollMultiplexer& = delete;

    COMPAT_NODISCARD auto is_valid() const noexcept -> bool {
        return m_epoll_fd != -1;
    }

    COMPAT_NODISCARD auto add_socket(const socket_t sock) -> bool override {
        if (m_epoll_fd == -1 || sock == invalid_socket) return false;
        epoll_event ev{};
        ev.events = EPOLLIN | EPOLLRDHUP;
        ev.data.fd = sock;
        return ::epoll_ctl(m_epoll_fd, EPOLL_CTL_ADD, sock, &ev) == 0;
    }

    auto remove_socket(const socket_t sock) -> bool override {
        if (m_epoll_fd == -1 || sock == invalid_socket) return false;
        return ::epoll_ctl(m_epoll_fd, EPOLL_CTL_DEL, sock, nullptr) == 0;
    }

    auto set_write_interest(const socket_t sock, const bool enable) -> bool override {
        if (m_epoll_fd == -1 || sock == invalid_socket) return false;
        epoll_event ev{};
        ev.events = EPOLLIN | EPOLLRDHUP | (enable ? EPOLLOUT : 0u);
        ev.data.fd = sock;
        return ::epoll_ctl(m_epoll_fd, EPOLL_CTL_MOD, sock, &ev) == 0;
    }

    auto wake() noexcept -> void override {
        if (m_wake_fd == -1) return;
        const std::uint64_t one = 1ULL;
        const ssize_t rc = ::write(m_wake_fd, &one, sizeof(one));
        (void)rc;
    }

    auto poll_events(const std::int32_t timeout_ms, EventCallback callback) -> void override {
        if (m_epoll_fd == -1) return;
        constexpr std::int32_t MAX_EVENTS = 128;
        epoll_event events[MAX_EVENTS]{};
        const int nfds = ::epoll_wait(m_epoll_fd, events, MAX_EVENTS, timeout_ms);
        for (int i = 0; i < nfds; ++i) {
            const socket_t sock = events[i].data.fd;
            if (sock == m_wake_fd) {
                std::uint64_t drained = 0ULL;
                while (::read(m_wake_fd, &drained, sizeof(drained)) > 0) {
                }
                continue;
            }
            const std::uint32_t ev_mask = events[i].events;
            const bool is_read = (ev_mask & EPOLLIN) != 0u;
            const bool is_write = (ev_mask & EPOLLOUT) != 0u;
            const bool is_error = (ev_mask & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) != 0u;
            callback(sock, is_read, is_write, is_error);
        }
    }
};

#if HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)

class IoUringMultiplexer : public IOMultiplexer {
private:
    int m_ring_fd{-1};
    struct io_uring_sqe* m_sqes{nullptr};
    struct io_uring_cqe* m_cqes{nullptr};
    std::uint32_t* m_sq_khead{nullptr};
    std::uint32_t* m_sq_ktail{nullptr};
    std::uint32_t* m_sq_flags{nullptr};
    std::uint32_t* m_sq_array{nullptr};
    std::uint32_t* m_cq_khead{nullptr};
    std::uint32_t* m_cq_ktail{nullptr};
    std::size_t m_sq_size{0};
    std::size_t m_cq_size{0};
    std::size_t m_sqes_size{0};
    void* m_sq_ptr{nullptr};
    void* m_cq_ptr{nullptr};
    std::uint32_t m_sq_mask{0};
    std::uint32_t m_cq_mask{0};
    std::mutex m_mutex{};
    std::unordered_map<socket_t, bool> m_active_sockets{};
    std::unique_ptr<EpollMultiplexer> m_fallback_epoll{};

    static auto io_uring_setup_syscall(const unsigned entries, struct io_uring_params* p) noexcept -> int {
#if defined(__NR_io_uring_setup)
        return static_cast<int>(::syscall(__NR_io_uring_setup, entries, p));
#else
        (void)entries; (void)p; return -1;
#endif
    }

    static auto io_uring_enter_syscall(const int fd, const unsigned to_submit, const unsigned min_complete, const unsigned flags, sigset_t* sig) noexcept -> int {
#if defined(__NR_io_uring_enter)
        return static_cast<int>(::syscall(__NR_io_uring_enter, fd, to_submit, min_complete, flags, sig));
#else
        (void)fd; (void)to_submit; (void)min_complete; (void)flags; (void)sig; return -1;
#endif
    }

    auto submit_poll_add_locked(const socket_t sock, const bool want_write) noexcept -> void {
        if (m_ring_fd < 0) return;
        std::uint32_t tail = *m_sq_ktail;
        const std::uint32_t index = tail & m_sq_mask;
        struct io_uring_sqe* sqe = &m_sqes[index];
        std::memset(sqe, 0, sizeof(*sqe));
        sqe->opcode = IORING_OP_POLL_ADD;
        sqe->fd = sock;
        sqe->poll_events = static_cast<std::uint32_t>(POLLIN | (want_write ? POLLOUT : 0));
        sqe->user_data = static_cast<std::uint64_t>(sock);

        m_sq_array[index] = index;
        ++tail;
        std::atomic_thread_fence(std::memory_order_release);
        *m_sq_ktail = tail;

        (void)io_uring_enter_syscall(m_ring_fd, 1, 0, 0, nullptr);
    }

public:
    IoUringMultiplexer() {
        struct io_uring_params p{};
        constexpr unsigned QUEUE_DEPTH = 128;
        m_ring_fd = io_uring_setup_syscall(QUEUE_DEPTH, &p);
        if (m_ring_fd < 0) {
            m_fallback_epoll = std::make_unique<EpollMultiplexer>();
            return;
        }

        m_sq_mask = p.sq_entries - 1;
        m_cq_mask = p.cq_entries - 1;

        m_sq_size = p.sq_off.array + p.sq_entries * sizeof(__u32);
        m_cq_size = p.cq_off.cqes + p.cq_entries * sizeof(struct io_uring_cqe);

        m_sq_ptr = ::mmap(nullptr, m_sq_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_SQ_RING);
        m_cq_ptr = ::mmap(nullptr, m_cq_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_CQ_RING);

        if (m_sq_ptr == MAP_FAILED || m_cq_ptr == MAP_FAILED) {
            m_fallback_epoll = std::make_unique<EpollMultiplexer>();
            return;
        }

        m_sq_khead = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_sq_ptr) + p.sq_off.head);
        m_sq_ktail = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_sq_ptr) + p.sq_off.tail);
        m_sq_flags = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_sq_ptr) + p.sq_off.flags);
        m_sq_array = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_sq_ptr) + p.sq_off.array);

        m_sqes_size = p.sq_entries * sizeof(struct io_uring_sqe);
        m_sqes = reinterpret_cast<struct io_uring_sqe*>(::mmap(nullptr, m_sqes_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_SQES));

        if (m_sqes == MAP_FAILED) {
            m_fallback_epoll = std::make_unique<EpollMultiplexer>();
            return;
        }

        m_cq_khead = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_cq_ptr) + p.cq_off.head);
        m_cq_ktail = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_cq_ptr) + p.cq_off.tail);
        m_cqes = reinterpret_cast<struct io_uring_cqe*>(static_cast<char*>(m_cq_ptr) + p.cq_off.cqes);
    }

    ~IoUringMultiplexer() override {
        if (m_sq_ptr && m_sq_ptr != MAP_FAILED) ::munmap(m_sq_ptr, m_sq_size);
        if (m_cq_ptr && m_cq_ptr != MAP_FAILED) ::munmap(m_cq_ptr, m_cq_size);
        if (m_sqes && m_sqes != MAP_FAILED) ::munmap(m_sqes, m_sqes_size);
        if (m_ring_fd >= 0) ::close(m_ring_fd);
    }

    COMPAT_NODISCARD auto add_socket(const socket_t sock) -> bool override {
        if (m_fallback_epoll) return m_fallback_epoll->add_socket(sock);
        if (m_ring_fd < 0) return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_active_sockets[sock] = false;
        submit_poll_add_locked(sock, false);
        return true;
    }

    auto remove_socket(const socket_t sock) -> bool override {
        if (m_fallback_epoll) return m_fallback_epoll->remove_socket(sock);
        if (m_ring_fd < 0) return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_active_sockets.erase(sock);
        std::uint32_t tail = *m_sq_ktail;
        const std::uint32_t index = tail & m_sq_mask;
        struct io_uring_sqe* sqe = &m_sqes[index];
        std::memset(sqe, 0, sizeof(*sqe));
        sqe->opcode = IORING_OP_POLL_REMOVE;
        sqe->addr = static_cast<std::uint64_t>(sock);
        sqe->user_data = 0;

        m_sq_array[index] = index;
        ++tail;
        std::atomic_thread_fence(std::memory_order_release);
        *m_sq_ktail = tail;

        (void)io_uring_enter_syscall(m_ring_fd, 1, 0, 0, nullptr);
        return true;
    }

    auto set_write_interest(const socket_t sock, const bool enable) -> bool override {
        if (m_fallback_epoll) return m_fallback_epoll->set_write_interest(sock, enable);
        if (m_ring_fd < 0) return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_active_sockets.find(sock);
        if (it == m_active_sockets.end()) return false;
        it->second = enable;
        if (enable) {
            submit_poll_add_locked(sock, true);
        }
        return true;
    }

    auto wake() noexcept -> void override {
        if (m_fallback_epoll) {
            m_fallback_epoll->wake();
        }
    }

    auto poll_events(const std::int32_t timeout_ms, EventCallback callback) -> void override {
        if (m_fallback_epoll) {
            m_fallback_epoll->poll_events(timeout_ms, std::move(callback));
            return;
        }
        if (m_ring_fd < 0) return;
        (void)io_uring_enter_syscall(m_ring_fd, 0, 0, 0, nullptr);

        struct ReadyEvent {
            socket_t sock{};
            bool is_read{false};
            bool is_write{false};
            bool is_error{false};
        };
        std::vector<ReadyEvent> events_to_dispatch;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            std::uint32_t head = *m_cq_khead;
            while (head != *m_cq_ktail) {
                struct io_uring_cqe* cqe = &m_cqes[head & m_cq_mask];
                if (cqe->user_data != 0 && cqe->res > 0) {
                    const socket_t sock = static_cast<socket_t>(cqe->user_data);
                    if (m_active_sockets.find(sock) != m_active_sockets.end()) {
                        const bool is_read = (cqe->res & POLLIN) != 0;
                        const bool is_write = (cqe->res & POLLOUT) != 0;
                        const bool is_error = (cqe->res & (POLLERR | POLLHUP)) != 0;
                        events_to_dispatch.push_back(ReadyEvent{sock, is_read, is_write, is_error});
                    }
                }
                ++head;
            }
            std::atomic_thread_fence(std::memory_order_release);
            *m_cq_khead = head;
        }

        for (const auto& ev : events_to_dispatch) {
            callback(ev.sock, ev.is_read, ev.is_write, ev.is_error);

            std::lock_guard<std::mutex> lock(m_mutex);
            const auto it = m_active_sockets.find(ev.sock);
            if (it != m_active_sockets.end()) {
                submit_poll_add_locked(ev.sock, it->second);
            }
        }

        if (events_to_dispatch.empty() && timeout_ms > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
};
#endif
#elif defined(HTTPLIB23_PLATFORM_MACOS)
/// <summary>
/// macOS kqueue multiplexer supporting EVFILT_READ, on-demand EVFILT_WRITE, and EVFILT_USER wakeup.
/// 支援 EVFILT_READ、按需 EVFILT_WRITE 與 EVFILT_USER 喚醒之 macOS kqueue 多路復用器。
/// </summary>
class KqueueMultiplexer final : public IOMultiplexer {
private:
    static constexpr uintptr_t WAKE_IDENT = 1u;
    int m_kq_fd{-1};

public:
    KqueueMultiplexer() noexcept {
        m_kq_fd = ::kqueue();
        if (m_kq_fd != -1) {
            struct kevent ev{};
            EV_SET(&ev, WAKE_IDENT, EVFILT_USER, EV_ADD | EV_CLEAR, 0, 0, nullptr);
            (void)::kevent(m_kq_fd, &ev, 1, nullptr, 0, nullptr);
        }
    }

    ~KqueueMultiplexer() override {
        if (m_kq_fd != -1) {
            ::close(m_kq_fd);
            m_kq_fd = -1;
        }
    }

    KqueueMultiplexer(const KqueueMultiplexer&) = delete;
    auto operator=(const KqueueMultiplexer&) -> KqueueMultiplexer& = delete;

    COMPAT_NODISCARD auto is_valid() const noexcept -> bool {
        return m_kq_fd != -1;
    }

    COMPAT_NODISCARD auto add_socket(const socket_t sock) -> bool override {
        if (m_kq_fd == -1 || sock == invalid_socket) return false;
        struct kevent ev{};
        EV_SET(&ev, static_cast<uintptr_t>(sock), EVFILT_READ, EV_ADD | EV_ENABLE, 0, 0, nullptr);
        return ::kevent(m_kq_fd, &ev, 1, nullptr, 0, nullptr) == 0;
    }

    auto remove_socket(const socket_t sock) -> bool override {
        if (m_kq_fd == -1 || sock == invalid_socket) return false;
        struct kevent evs[2]{};
        EV_SET(&evs[0], static_cast<uintptr_t>(sock), EVFILT_READ, EV_DELETE, 0, 0, nullptr);
        EV_SET(&evs[1], static_cast<uintptr_t>(sock), EVFILT_WRITE, EV_DELETE, 0, 0, nullptr);
        (void)::kevent(m_kq_fd, &evs[0], 1, nullptr, 0, nullptr);
        (void)::kevent(m_kq_fd, &evs[1], 1, nullptr, 0, nullptr);
        return true;
    }

    auto set_write_interest(const socket_t sock, const bool enable) -> bool override {
        if (m_kq_fd == -1 || sock == invalid_socket) return false;
        struct kevent ev{};
        if (enable) {
            EV_SET(&ev, static_cast<uintptr_t>(sock), EVFILT_WRITE, EV_ADD | EV_ENABLE, 0, 0, nullptr);
            return ::kevent(m_kq_fd, &ev, 1, nullptr, 0, nullptr) == 0;
        }
        EV_SET(&ev, static_cast<uintptr_t>(sock), EVFILT_WRITE, EV_DELETE, 0, 0, nullptr);
        const int rc = ::kevent(m_kq_fd, &ev, 1, nullptr, 0, nullptr);
        return rc == 0 || errno == ENOENT;
    }

    auto wake() noexcept -> void override {
        if (m_kq_fd == -1) return;
        struct kevent ev{};
        EV_SET(&ev, WAKE_IDENT, EVFILT_USER, 0, NOTE_TRIGGER, 0, nullptr);
        (void)::kevent(m_kq_fd, &ev, 1, nullptr, 0, nullptr);
    }

    auto poll_events(const std::int32_t timeout_ms, EventCallback callback) -> void override {
        if (m_kq_fd == -1) return;
        constexpr std::int32_t MAX_EVENTS = 128;
        struct kevent events[MAX_EVENTS]{};
        struct timespec ts{};
        ts.tv_sec = static_cast<decltype(ts.tv_sec)>(timeout_ms / 1000);
        ts.tv_nsec = static_cast<decltype(ts.tv_nsec)>((timeout_ms % 1000) * 1000000);

        const int nev = ::kevent(m_kq_fd, nullptr, 0, events, MAX_EVENTS, (timeout_ms >= 0 ? &ts : nullptr));
        for (int i = 0; i < nev; ++i) {
            if (events[i].filter == EVFILT_USER) {
                continue;
            }
            const socket_t sock = static_cast<socket_t>(events[i].ident);
            const bool is_read = (events[i].filter == EVFILT_READ);
            const bool is_write = (events[i].filter == EVFILT_WRITE);
            const bool is_error = ((events[i].flags & EV_EOF) != 0) || ((events[i].flags & EV_ERROR) != 0);
            callback(sock, is_read, is_write, is_error);
        }
    }
};
#endif

} // namespace detail

struct DocOptions {
    bool enabled = true;         // 是否開啟全域 API 文件功能
    bool enable_swagger = true;  // 是否單獨啟用 Swagger UI 頁面
    bool enable_scalar = true;   // 是否單獨啟用 Scalar UI 頁面
    std::string openapi_path = "/openapi.json";
    std::string swagger_path = "/docs";
    std::string scalar_path = "/scalar";
    std::string title = "httplib23 API Documentation";
    std::string version = "1.0.0";
};

} // namespace httplib23
// <<< END MODULE: src/detail/multiplexer.hpp

// >>> BEGIN MODULE: src/detail/io_uring_proactor.hpp
// filepath: src/detail/io_uring_proactor.hpp
/**
 * @file io_uring_proactor.hpp
 * @brief Zero-dependency Linux io_uring Proactor engine featuring multishot accept,
 *        provided buffer ring (with legacy IORING_OP_PROVIDE_BUFFERS and per-session fallbacks),
 *        async send/writev, eventfd wakeup, and IORING_ENTER_GETEVENTS blocking wait.
 *        零外部相依之 Linux io_uring Proactor 引擎，支援 multishot accept、Provided Buffer Ring
 *        （含舊核心回退機制）、非同步 send/writev、eventfd 喚醒與 IORING_ENTER_GETEVENTS 阻塞等待。
 */


#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)

namespace httplib23 {
namespace detail {

/// <summary>
/// Per-reactor zero-dependency Linux io_uring Proactor ring wrapper.
/// 單一 Reactor 獨佔之零外部相依 Linux io_uring Proactor 環形佇列封裝。
/// </summary>
class IoUringProactor final {
public:
    enum class OpTag : std::uint8_t {
        Wake         = 1,
        Accept       = 2,
        Recv         = 3,
        Send         = 4,
        Timeout      = 5,
        PollSendfile = 6,
        ProvideBufs  = 7,
        Cancel       = 8
    };

    enum class BufMode : std::uint8_t {
        None       = 0,
        PBufRing   = 1,
        ProvideOps = 2
    };

    static constexpr std::uint32_t QUEUE_DEPTH = 512u;
    static constexpr std::uint16_t PBUF_COUNT  = 128u;
    static constexpr std::uint32_t PBUF_SIZE   = 8192u;
    static constexpr std::uint16_t PBUF_BGID   = 1u;

    struct Completion {
        OpTag tag{OpTag::Wake};
        std::uint32_t conn_id{0};
        std::uint32_t aux{0};
        std::int32_t res{0};
        std::uint32_t flags{0};
    };

private:
    // Kernel ABI structs matching Linux 5.19+ io_uring_buf / io_uring_buf_reg.
    // 與 Linux 5.19+ 核心 ABI 相容之 io_uring_buf / io_uring_buf_reg 結構定義。
    struct RawBufEntry {
        std::uint64_t addr{0};
        std::uint32_t len{0};
        std::uint16_t bid{0};
        std::uint16_t resv{0};
    };

    struct RawBufReg {
        std::uint64_t ring_addr{0};
        std::uint32_t ring_entries{0};
        std::uint16_t bgid{0};
        std::uint16_t flags{0};
        std::uint64_t resv[3]{};
    };

    struct RawKernelTimespec {
        std::int64_t tv_sec{0};
        std::int64_t tv_nsec{0};
    };

    static constexpr unsigned RAW_REGISTER_PBUF_RING   = 22u;
    static constexpr unsigned RAW_UNREGISTER_PBUF_RING = 23u;

    int m_ring_fd{-1};
    int m_wake_fd{-1};
    bool m_valid{false};

    void* m_sq_ptr{nullptr};
    void* m_cq_ptr{nullptr};
    struct io_uring_sqe* m_sqes{nullptr};
    struct io_uring_cqe* m_cqes{nullptr};
    std::size_t m_sq_size{0};
    std::size_t m_cq_size{0};
    std::size_t m_sqes_size{0};

    std::uint32_t* m_sq_khead{nullptr};
    std::uint32_t* m_sq_ktail{nullptr};
    std::uint32_t* m_sq_flags{nullptr};
    std::uint32_t* m_sq_array{nullptr};
    std::uint32_t* m_cq_khead{nullptr};
    std::uint32_t* m_cq_ktail{nullptr};
    std::uint32_t m_sq_mask{0};
    std::uint32_t m_cq_mask{0};
    std::uint32_t m_pending_sqes{0};

    // Provided buffer pool and optional kernel buffer ring (Linux 5.19+).
    // 提供給核心 IORING_OP_RECV 使用之緩衝區池與環形註冊表。
    BufMode m_buf_mode{BufMode::None};
    void* m_pbuf_ring_ptr{nullptr};
    std::size_t m_pbuf_ring_size{0};
    std::uint16_t* m_pbuf_tail_ptr{nullptr};
    RawBufEntry* m_pbuf_entries{nullptr};
    std::uint16_t m_pbuf_local_tail{0};
    std::vector<char> m_pbuf_storage{};

    std::uint64_t m_wake_read_buf{0};
    bool m_wake_armed{false};
    bool m_accept_armed{false};
    bool m_multishot_accept{true};
    bool m_timeout_armed{false};
    RawKernelTimespec m_timeout_ts{};
    sockaddr_storage m_accept_addr{};
    socklen_t m_accept_addr_len{static_cast<socklen_t>(sizeof(sockaddr_storage))};

    static auto sys_setup(const unsigned entries, struct io_uring_params* p) noexcept -> int {
#if defined(__NR_io_uring_setup)
        return static_cast<int>(::syscall(__NR_io_uring_setup, entries, p));
#else
        (void)entries; (void)p; return -1;
#endif
    }

    static auto sys_enter(const int fd, const unsigned to_submit, const unsigned min_complete, const unsigned flags) noexcept -> int {
#if defined(__NR_io_uring_enter)
        return static_cast<int>(::syscall(__NR_io_uring_enter, fd, to_submit, min_complete, flags, nullptr, 0));
#else
        (void)fd; (void)to_submit; (void)min_complete; (void)flags; return -1;
#endif
    }

    static auto sys_register(const int fd, const unsigned opcode, void* arg, const unsigned nr_args) noexcept -> int {
#if defined(__NR_io_uring_register)
        return static_cast<int>(::syscall(__NR_io_uring_register, fd, opcode, arg, nr_args));
#else
        (void)fd; (void)opcode; (void)arg; (void)nr_args; return -1;
#endif
    }

    auto acquire_sqe() noexcept -> struct io_uring_sqe* {
        if (!m_valid) return nullptr;
        const std::uint32_t head = __atomic_load_n(m_sq_khead, __ATOMIC_ACQUIRE);
        const std::uint32_t tail = *m_sq_ktail;
        if ((tail - head) > m_sq_mask) {
            // SQ ring full: flush pending SQEs to kernel first.
            // SQ 佇列已滿：先向核心送出待提交項目。
            flush_sqes();
            const std::uint32_t head2 = __atomic_load_n(m_sq_khead, __ATOMIC_ACQUIRE);
            if ((*m_sq_ktail - head2) > m_sq_mask) {
                return nullptr;
            }
        }
        const std::uint32_t idx = (*m_sq_ktail) & m_sq_mask;
        m_sq_array[idx] = idx;
        struct io_uring_sqe* sqe = &m_sqes[idx];
        std::memset(sqe, 0, sizeof(*sqe));
        ++(*m_sq_ktail);
        ++m_pending_sqes;
        return sqe;
    }

    auto init_buffer_ring() noexcept -> void {
        const std::size_t total_bytes = static_cast<std::size_t>(PBUF_COUNT) * static_cast<std::size_t>(PBUF_SIZE);
        m_pbuf_storage.resize(total_bytes);

        // Tier 1: Try modern IORING_REGISTER_PBUF_RING (Linux 5.19+).
        // 第 1 層：嘗試現代 IORING_REGISTER_PBUF_RING（Linux 5.19+）。
        const std::size_t ring_bytes = static_cast<std::size_t>(PBUF_COUNT) * sizeof(RawBufEntry);
        void* ring_mem = ::mmap(nullptr, ring_bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (ring_mem != MAP_FAILED) {
            RawBufReg reg{};
            reg.ring_addr = reinterpret_cast<std::uint64_t>(ring_mem);
            reg.ring_entries = static_cast<std::uint32_t>(PBUF_COUNT);
            reg.bgid = PBUF_BGID;
            reg.flags = 0;

            if (sys_register(m_ring_fd, RAW_REGISTER_PBUF_RING, &reg, 1u) == 0) {
                m_pbuf_ring_ptr = ring_mem;
                m_pbuf_ring_size = ring_bytes;
                m_pbuf_entries = reinterpret_cast<RawBufEntry*>(ring_mem);
                // tail sits at byte offset 14 of io_uring_buf_ring (overlaid with entry[0].resv).
                m_pbuf_tail_ptr = reinterpret_cast<std::uint16_t*>(static_cast<char*>(ring_mem) + 14u);
                m_pbuf_local_tail = 0u;
                for (std::uint16_t i = 0; i < PBUF_COUNT; ++i) {
                    RawBufEntry& e = m_pbuf_entries[i];
                    e.addr = reinterpret_cast<std::uint64_t>(m_pbuf_storage.data() + static_cast<std::size_t>(i) * PBUF_SIZE);
                    e.len = PBUF_SIZE;
                    e.bid = i;
                }
                m_pbuf_local_tail = PBUF_COUNT;
                std::atomic_thread_fence(std::memory_order_release);
                __atomic_store_n(m_pbuf_tail_ptr, m_pbuf_local_tail, __ATOMIC_RELEASE);
                m_buf_mode = BufMode::PBufRing;
                return;
            }
            ::munmap(ring_mem, ring_bytes);
        }

        // Tier 2: Fallback to legacy IORING_OP_PROVIDE_BUFFERS (Linux 5.7+).
        // 第 2 層：回退至舊核心 IORING_OP_PROVIDE_BUFFERS（Linux 5.7+）。
        struct io_uring_sqe* sqe = acquire_sqe();
        if (sqe) {
            sqe->opcode = IORING_OP_PROVIDE_BUFFERS;
            sqe->fd = static_cast<std::int32_t>(PBUF_COUNT);
            sqe->addr = reinterpret_cast<std::uint64_t>(m_pbuf_storage.data());
            sqe->len = PBUF_SIZE;
            sqe->off = 0u;
            sqe->buf_group = PBUF_BGID;
            sqe->user_data = pack_user_data(OpTag::ProvideBufs, 0u, 0u);
            flush_sqes();
            m_buf_mode = BufMode::ProvideOps;
        }
    }

public:
    static auto pack_user_data(const OpTag tag, const std::uint32_t conn_id, const std::uint32_t aux = 0u) noexcept -> std::uint64_t {
        return (static_cast<std::uint64_t>(tag) << 56u) |
               (static_cast<std::uint64_t>(aux & 0xFFFFFFu) << 32u) |
               static_cast<std::uint64_t>(conn_id);
    }

    static auto unpack_cqe(const struct io_uring_cqe& cqe) noexcept -> Completion {
        Completion out{};
        out.tag = static_cast<OpTag>((cqe.user_data >> 56u) & 0xFFu);
        out.aux = static_cast<std::uint32_t>((cqe.user_data >> 32u) & 0xFFFFFFu);
        out.conn_id = static_cast<std::uint32_t>(cqe.user_data & 0xFFFFFFFFu);
        out.res = cqe.res;
        out.flags = cqe.flags;
        return out;
    }

    IoUringProactor() noexcept {
        struct io_uring_params params{};
        m_ring_fd = sys_setup(QUEUE_DEPTH, &params);
        if (m_ring_fd < 0) return;

        m_sq_mask = params.sq_entries - 1u;
        m_cq_mask = params.cq_entries - 1u;
        m_sq_size = params.sq_off.array + static_cast<std::size_t>(params.sq_entries) * sizeof(__u32);
        m_cq_size = params.cq_off.cqes + static_cast<std::size_t>(params.cq_entries) * sizeof(struct io_uring_cqe);
        m_sqes_size = static_cast<std::size_t>(params.sq_entries) * sizeof(struct io_uring_sqe);

        m_sq_ptr = ::mmap(nullptr, m_sq_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_SQ_RING);
        m_cq_ptr = ::mmap(nullptr, m_cq_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_CQ_RING);
        m_sqes = reinterpret_cast<struct io_uring_sqe*>(
            ::mmap(nullptr, m_sqes_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_SQES));

        if (m_sq_ptr == MAP_FAILED || m_cq_ptr == MAP_FAILED || m_sqes == MAP_FAILED) {
            cleanup();
            return;
        }

        m_sq_khead = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_sq_ptr) + params.sq_off.head);
        m_sq_ktail = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_sq_ptr) + params.sq_off.tail);
        m_sq_flags = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_sq_ptr) + params.sq_off.flags);
        m_sq_array = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_sq_ptr) + params.sq_off.array);
        m_cq_khead = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_cq_ptr) + params.cq_off.head);
        m_cq_ktail = reinterpret_cast<std::uint32_t*>(static_cast<char*>(m_cq_ptr) + params.cq_off.tail);
        m_cqes = reinterpret_cast<struct io_uring_cqe*>(static_cast<char*>(m_cq_ptr) + params.cq_off.cqes);

        m_wake_fd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
        if (m_wake_fd < 0) {
            cleanup();
            return;
        }

        m_valid = true;
        init_buffer_ring();
        (void)arm_wake();
    }

    ~IoUringProactor() {
        cleanup();
    }

    IoUringProactor(const IoUringProactor&) = delete;
    auto operator=(const IoUringProactor&) -> IoUringProactor& = delete;

    auto cleanup() noexcept -> void {
        if (m_pbuf_ring_ptr && m_pbuf_ring_ptr != MAP_FAILED) {
            RawBufReg reg{};
            reg.bgid = PBUF_BGID;
            (void)sys_register(m_ring_fd, RAW_UNREGISTER_PBUF_RING, &reg, 1u);
            ::munmap(m_pbuf_ring_ptr, m_pbuf_ring_size);
            m_pbuf_ring_ptr = nullptr;
        }
        if (m_sq_ptr && m_sq_ptr != MAP_FAILED) {
            ::munmap(m_sq_ptr, m_sq_size);
            m_sq_ptr = nullptr;
        }
        if (m_cq_ptr && m_cq_ptr != MAP_FAILED) {
            ::munmap(m_cq_ptr, m_cq_size);
            m_cq_ptr = nullptr;
        }
        if (m_sqes && m_sqes != MAP_FAILED) {
            ::munmap(m_sqes, m_sqes_size);
            m_sqes = nullptr;
        }
        if (m_wake_fd >= 0) {
            ::close(m_wake_fd);
            m_wake_fd = -1;
        }
        if (m_ring_fd >= 0) {
            ::close(m_ring_fd);
            m_ring_fd = -1;
        }
        m_valid = false;
    }

    COMPAT_NODISCARD auto is_valid() const noexcept -> bool { return m_valid; }
    COMPAT_NODISCARD auto buf_mode() const noexcept -> BufMode { return m_buf_mode; }
    auto disable_provided_buffers() noexcept -> void { m_buf_mode = BufMode::None; }
    auto disable_multishot_accept() noexcept -> void { m_multishot_accept = false; }
    COMPAT_NODISCARD auto accept_armed() const noexcept -> bool { return m_accept_armed; }
    auto mark_accept_disarmed() noexcept -> void { m_accept_armed = false; }
    auto mark_wake_disarmed() noexcept -> void { m_wake_armed = false; }
    auto mark_timeout_disarmed() noexcept -> void { m_timeout_armed = false; }

    COMPAT_NODISCARD auto buffer_ptr(const std::uint16_t bid) const noexcept -> const char* {
        if (bid >= PBUF_COUNT) return nullptr;
        return m_pbuf_storage.data() + static_cast<std::size_t>(bid) * PBUF_SIZE;
    }

    auto recycle_buffer(const std::uint16_t bid) noexcept -> void {
        if (bid >= PBUF_COUNT) return;
        if (m_buf_mode == BufMode::PBufRing && m_pbuf_entries && m_pbuf_tail_ptr) {
            const std::uint16_t idx = static_cast<std::uint16_t>(m_pbuf_local_tail & (PBUF_COUNT - 1u));
            RawBufEntry& e = m_pbuf_entries[idx];
            e.addr = reinterpret_cast<std::uint64_t>(m_pbuf_storage.data() + static_cast<std::size_t>(bid) * PBUF_SIZE);
            e.len = PBUF_SIZE;
            e.bid = bid;
            ++m_pbuf_local_tail;
            __atomic_store_n(m_pbuf_tail_ptr, m_pbuf_local_tail, __ATOMIC_RELEASE);
        } else if (m_buf_mode == BufMode::ProvideOps) {
            struct io_uring_sqe* sqe = acquire_sqe();
            if (sqe) {
                sqe->opcode = IORING_OP_PROVIDE_BUFFERS;
                sqe->fd = 1;
                sqe->addr = reinterpret_cast<std::uint64_t>(m_pbuf_storage.data() + static_cast<std::size_t>(bid) * PBUF_SIZE);
                sqe->len = PBUF_SIZE;
                sqe->off = static_cast<std::uint64_t>(bid);
                sqe->buf_group = PBUF_BGID;
                sqe->user_data = pack_user_data(OpTag::ProvideBufs, 0u, bid);
            }
        }
    }

    /// <summary>
    /// Thread-safe wakeup triggered by cross-thread writers or server shutdown.
    /// 由跨執行緒寫入者或伺服器關閉程序觸發之執行緒安全喚醒訊號。
    /// </summary>
    auto wake() noexcept -> void {
        if (m_wake_fd < 0) return;
        const std::uint64_t one = 1ULL;
        const ssize_t rc = ::write(m_wake_fd, &one, sizeof(one));
        (void)rc;
    }

    auto arm_wake() noexcept -> bool {
        if (m_wake_armed || m_wake_fd < 0) return true;
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return false;
        sqe->opcode = IORING_OP_READ;
        sqe->fd = m_wake_fd;
        sqe->addr = reinterpret_cast<std::uint64_t>(&m_wake_read_buf);
        sqe->len = sizeof(m_wake_read_buf);
        sqe->user_data = pack_user_data(OpTag::Wake, 0u);
        m_wake_armed = true;
        return true;
    }

    auto submit_accept(const socket_t listen_fd) noexcept -> bool {
        if (m_accept_armed || listen_fd == invalid_socket) return true;
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return false;
        sqe->opcode = IORING_OP_ACCEPT;
        sqe->fd = listen_fd;
#if defined(IORING_ACCEPT_MULTISHOT)
        if (m_multishot_accept) {
            sqe->ioprio = IORING_ACCEPT_MULTISHOT;
            sqe->addr = 0u;
            sqe->addr2 = 0u;
        } else {
            m_accept_addr_len = static_cast<socklen_t>(sizeof(sockaddr_storage));
            sqe->addr = reinterpret_cast<std::uint64_t>(&m_accept_addr);
            sqe->addr2 = reinterpret_cast<std::uint64_t>(&m_accept_addr_len);
        }
#else
        m_accept_addr_len = static_cast<socklen_t>(sizeof(sockaddr_storage));
        sqe->addr = reinterpret_cast<std::uint64_t>(&m_accept_addr);
        sqe->addr2 = reinterpret_cast<std::uint64_t>(&m_accept_addr_len);
#endif
#if defined(SOCK_NONBLOCK) && defined(SOCK_CLOEXEC)
        sqe->accept_flags = static_cast<std::uint32_t>(SOCK_NONBLOCK | SOCK_CLOEXEC);
#endif
        sqe->user_data = pack_user_data(OpTag::Accept, 0u);
        m_accept_armed = true;
        return true;
    }

    auto submit_recv_pbuf(const socket_t sock, const std::uint32_t conn_id) noexcept -> bool {
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return false;
        sqe->opcode = IORING_OP_RECV;
        sqe->fd = sock;
        sqe->flags = IOSQE_BUFFER_SELECT;
        sqe->len = PBUF_SIZE;
        sqe->buf_group = PBUF_BGID;
        sqe->user_data = pack_user_data(OpTag::Recv, conn_id, 1u);
        return true;
    }

    auto submit_recv_buf(const socket_t sock, const std::uint32_t conn_id, char* buf, const std::size_t len) noexcept -> bool {
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return false;
        sqe->opcode = IORING_OP_RECV;
        sqe->fd = sock;
        sqe->addr = reinterpret_cast<std::uint64_t>(buf);
        sqe->len = static_cast<std::uint32_t>(len);
        sqe->user_data = pack_user_data(OpTag::Recv, conn_id, 0u);
        return true;
    }

    auto submit_send(const socket_t sock, const std::uint32_t conn_id, const char* data, const std::size_t len) noexcept -> bool {
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return false;
        sqe->opcode = IORING_OP_SEND;
        sqe->fd = sock;
        sqe->addr = reinterpret_cast<std::uint64_t>(data);
        sqe->len = static_cast<std::uint32_t>(len);
        sqe->msg_flags = MSG_NOSIGNAL;
        sqe->user_data = pack_user_data(OpTag::Send, conn_id);
        return true;
    }

    auto submit_writev(const socket_t sock, const std::uint32_t conn_id, const struct iovec* iov, const std::uint32_t count) noexcept -> bool {
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return false;
        sqe->opcode = IORING_OP_WRITEV;
        sqe->fd = sock;
        sqe->addr = reinterpret_cast<std::uint64_t>(iov);
        sqe->len = count;
        sqe->user_data = pack_user_data(OpTag::Send, conn_id);
        return true;
    }

    auto submit_poll_sendfile(const socket_t sock, const std::uint32_t conn_id) noexcept -> bool {
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return false;
        sqe->opcode = IORING_OP_POLL_ADD;
        sqe->fd = sock;
        sqe->poll_events = POLLOUT;
        sqe->user_data = pack_user_data(OpTag::PollSendfile, conn_id);
        return true;
    }

    auto submit_timeout(const std::int32_t timeout_ms) noexcept -> void {
        if (m_timeout_armed || timeout_ms <= 0) return;
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return;
        m_timeout_ts.tv_sec = timeout_ms / 1000;
        m_timeout_ts.tv_nsec = static_cast<std::int64_t>(timeout_ms % 1000) * 1000000LL;
        sqe->opcode = IORING_OP_TIMEOUT;
        sqe->addr = reinterpret_cast<std::uint64_t>(&m_timeout_ts);
        sqe->len = 1u;
        sqe->user_data = pack_user_data(OpTag::Timeout, 0u);
        m_timeout_armed = true;
    }

    auto cancel_by_user_data(const std::uint64_t target_ud) noexcept -> void {
        struct io_uring_sqe* sqe = acquire_sqe();
        if (!sqe) return;
        sqe->opcode = IORING_OP_ASYNC_CANCEL;
        sqe->addr = target_ud;
        sqe->user_data = pack_user_data(OpTag::Cancel, 0u);
    }

    auto flush_sqes() noexcept -> void {
        if (m_pending_sqes == 0u || !m_valid) return;
        const std::uint32_t n = m_pending_sqes;
        m_pending_sqes = 0u;
        std::atomic_thread_fence(std::memory_order_release);
        (void)sys_enter(m_ring_fd, n, 0u, 0u);
    }

    /// <summary>
    /// Submits pending SQEs and waits in the kernel via IORING_ENTER_GETEVENTS (zero sleep polling).
    /// 提交待處理之 SQE 並透過 IORING_ENTER_GETEVENTS 於核心阻塞等待完成事件（零 sleep 輪詢）。
    /// </summary>
    auto submit_and_wait(const std::int32_t timeout_ms, std::vector<Completion>& out_cqes) noexcept -> void {
        out_cqes.clear();
        if (!m_valid) return;

        // First drain any already-ready CQEs without blocking.
        drain_cqes(out_cqes);
        if (!out_cqes.empty()) {
            flush_sqes();
            return;
        }

        submit_timeout(timeout_ms);
        const std::uint32_t to_submit = m_pending_sqes;
        m_pending_sqes = 0u;
        std::atomic_thread_fence(std::memory_order_release);
        (void)sys_enter(m_ring_fd, to_submit, 1u, IORING_ENTER_GETEVENTS);
        drain_cqes(out_cqes);
    }

private:
    auto drain_cqes(std::vector<Completion>& out_cqes) noexcept -> void {
        std::uint32_t head = __atomic_load_n(m_cq_khead, __ATOMIC_RELAXED);
        const std::uint32_t tail = __atomic_load_n(m_cq_ktail, __ATOMIC_ACQUIRE);
        while (head != tail) {
            const struct io_uring_cqe& cqe = m_cqes[head & m_cq_mask];
            out_cqes.push_back(unpack_cqe(cqe));
            ++head;
        }
        __atomic_store_n(m_cq_khead, head, __ATOMIC_RELEASE);
    }
};

} // namespace detail
} // namespace httplib23

#endif // HTTPLIB23_PLATFORM_LINUX && HTTPLIB23_HAS_IO_URING && HTTPLIB23_USE_IO_URING
// <<< END MODULE: src/detail/io_uring_proactor.hpp

// >>> BEGIN MODULE: src/detail/thread_pool.hpp
// filepath: src/detail/thread_pool.hpp
/**
 * @file thread_pool.hpp
 * @brief Bounded-queue worker thread pool for background task execution.
 *        具佇列上限保護之背景工作執行緒池。
 */


namespace httplib23 {

// ============================================================================
// 7. Thread Pool Engine (With Bounded Queue Size)
// ============================================================================

class ThreadPool {
private:
    std::vector<std::thread> m_workers;
    std::queue<std::function<void()>> m_tasks;
    std::mutex m_queue_mutex;
    std::condition_variable m_cv;
    std::atomic<bool> m_stop{false};
    size_t m_max_queue_size = MAX_QUEUE_SIZE;

public:
    explicit ThreadPool(size_t threads = std::thread::hardware_concurrency(), const size_t max_queue_size = MAX_QUEUE_SIZE)
        : m_max_queue_size(max_queue_size) {
        threads = std::max<size_t>(threads, 2);
        for (size_t i = 0; i < threads; ++i) {
            m_workers.emplace_back([this]() {
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(this->m_queue_mutex);
                        this->m_cv.wait(lock, [this]() {
                            return this->m_stop || !this->m_tasks.empty();
                        });
                        if (this->m_stop && this->m_tasks.empty()) return;
                        task = std::move(this->m_tasks.front());
                        this->m_tasks.pop();
                    }
                    task();
                }
            });
        }
    }

    ~ThreadPool() {
        m_stop = true;
        m_cv.notify_all();
        for (std::thread& worker : m_workers) {
            if (worker.joinable()) worker.join();
        }
    }

    [[nodiscard]] bool enqueue(std::function<void()> task) noexcept {
        if (!task) return false;
        {
            std::unique_lock<std::mutex> lock(m_queue_mutex);
            if (m_tasks.size() >= m_max_queue_size) {
                return false;
            }
            m_tasks.push(std::move(task));
        }
        m_cv.notify_one();
        return true;
    }
};

} // namespace httplib23
// <<< END MODULE: src/detail/thread_pool.hpp

// >>> BEGIN MODULE: src/detail/websocket.hpp
// filepath: src/detail/websocket.hpp
/**
 * @file websocket.hpp
 * @brief Server-Sent Events (SSE) writer and WebSocket (RFC 6455) framing/session abstractions.
 *        伺服器推送事件（SSE）寫入器與 WebSocket（RFC 6455）訊框編解碼/連線抽象。
 */


namespace httplib23 {

// ============================================================================
// 11. Server-Sent Events (SSE) Streaming Writer
// ============================================================================

/// <summary>
/// Asynchronous SSE event writer emitting RFC-compliant chunked text/event-stream frames.
/// 非同步 SSE 事件寫入器，輸出符合規範之 Chunked text/event-stream 訊框。
/// </summary>
class SseWriter {
public:
    using SendFunc = std::function<bool(std::string)>;
    using IsOpenFunc = std::function<bool()>;
    using CloseFunc = std::function<void()>;

private:
    SendFunc m_send{};
    IsOpenFunc m_is_open{};
    CloseFunc m_close{};
    std::atomic<bool> m_finished{false};

public:
    SseWriter(SendFunc send_fn, IsOpenFunc open_fn, CloseFunc close_fn)
        : m_send(std::move(send_fn)), m_is_open(std::move(open_fn)), m_close(std::move(close_fn)) {}

    COMPAT_NODISCARD auto is_open() const noexcept -> bool {
        return !m_finished.load(std::memory_order_acquire) && m_is_open && m_is_open();
    }

    auto send_event(const string_view data, const string_view event_name = "", const string_view id = "") -> bool {
        if (!is_open()) return false;
        std::string frame;
        frame.reserve(data.size() + event_name.size() + id.size() + 32);
        if (!id.empty() && !detail::contains_crlf(id)) {
            frame += "id: ";
            frame.append(id.data(), id.size());
            frame += "\n";
        }
        if (!event_name.empty() && !detail::contains_crlf(event_name)) {
            frame += "event: ";
            frame.append(event_name.data(), event_name.size());
            frame += "\n";
        }
        std::size_t pos = 0;
        while (pos <= data.size()) {
            const std::size_t nl = data.find('\n', pos);
            const std::size_t end = (nl == string_view::npos) ? data.size() : nl;
            string_view line = data.substr(pos, end - pos);
            if (!line.empty() && line[line.size() - 1] == '\r') {
                line = line.substr(0, line.size() - 1);
            }
            frame += "data: ";
            frame.append(line.data(), line.size());
            frame += "\n";
            if (nl == string_view::npos) break;
            pos = nl + 1;
        }
        frame += "\n";
        return m_send(detail::encode_chunk(frame));
    }

    auto send_comment(const string_view comment) -> bool {
        if (!is_open() || detail::contains_crlf(comment)) return false;
        std::string frame = ": ";
        frame.append(comment.data(), comment.size());
        frame += "\n\n";
        return m_send(detail::encode_chunk(frame));
    }

    auto close() -> void {
        if (!m_finished.exchange(true, std::memory_order_acq_rel)) {
            if (m_send) {
                const bool sent = m_send("0\r\n\r\n");
                (void)sent;
            }
            if (m_close) m_close();
        }
    }
};

using SseHandler = std::function<void(const Request&, SseWriter&)>;

// ============================================================================
// 12. WebSocket (RFC 6455) Framing & Session
// ============================================================================

enum class WsOpcode : std::uint8_t {
    Continuation = 0x0,
    Text         = 0x1,
    Binary       = 0x2,
    Close        = 0x8,
    Ping         = 0x9,
    Pong         = 0xA
};

struct WsFrame {
    bool fin{true};
    WsOpcode opcode{WsOpcode::Text};
    std::string payload{};
};

/// <summary>
/// Encodes a server-to-client unmasked RFC 6455 WebSocket frame.
/// 編碼伺服器至客戶端之未遮罩 RFC 6455 WebSocket 訊框。
/// </summary>
COMPAT_NODISCARD inline auto encode_ws_frame(
    const WsOpcode opcode,
    const string_view payload,
    const bool fin = true
) -> std::string {
    std::string out;
    out.reserve(payload.size() + 10u);

    const std::uint8_t b0 = static_cast<std::uint8_t>((fin ? 0x80u : 0x00u) | (static_cast<std::uint8_t>(opcode) & 0x0Fu));
    out.push_back(static_cast<char>(b0));

    const std::size_t len = payload.size();
    if (len <= 125u) {
        out.push_back(static_cast<char>(static_cast<std::uint8_t>(len)));
    } else if (len <= 65535u) {
        out.push_back(static_cast<char>(126u));
        out.push_back(static_cast<char>((len >> 8u) & 0xFFu));
        out.push_back(static_cast<char>(len & 0xFFu));
    } else {
        out.push_back(static_cast<char>(127u));
        const std::uint64_t len64 = static_cast<std::uint64_t>(len);
        for (std::int32_t shift = 56; shift >= 0; shift -= 8) {
            out.push_back(static_cast<char>((len64 >> shift) & 0xFFu));
        }
    }

    if (len > 0) {
        out.append(payload.data(), len);
    }
    return out;
}

/// <summary>
/// Incremental RFC 6455 WebSocket frame decoder with payload size protection.
/// 具負載上限防護之增量式 RFC 6455 WebSocket 訊框解碼器。
/// </summary>
class WsFrameDecoder {
public:
    enum class Result : std::uint8_t {
        NeedMore,
        FrameReady,
        ProtocolError,
        PayloadTooLarge
    };

private:
    std::string m_buf{};

public:
    auto reset() noexcept -> void {
        m_buf.clear();
    }

    auto append(const string_view bytes) -> void {
        m_buf.append(bytes.data(), bytes.size());
    }

    COMPAT_NODISCARD auto next_frame(WsFrame& out_frame, const std::size_t max_payload_size) -> Result {
        if (m_buf.size() < 2u) return Result::NeedMore;

        const std::uint8_t b0 = static_cast<std::uint8_t>(m_buf[0]);
        const std::uint8_t b1 = static_cast<std::uint8_t>(m_buf[1]);
        const bool fin = (b0 & 0x80u) != 0;
        const std::uint8_t op = static_cast<std::uint8_t>(b0 & 0x0Fu);
        const bool masked = (b1 & 0x80u) != 0;
        std::uint64_t payload_len = static_cast<std::uint64_t>(b1 & 0x7Fu);

        std::size_t offset = 2u;
        if (payload_len == 126u) {
            if (m_buf.size() < offset + 2u) return Result::NeedMore;
            payload_len = (static_cast<std::uint64_t>(static_cast<std::uint8_t>(m_buf[offset])) << 8u) |
                          static_cast<std::uint64_t>(static_cast<std::uint8_t>(m_buf[offset + 1u]));
            offset += 2u;
        } else if (payload_len == 127u) {
            if (m_buf.size() < offset + 8u) return Result::NeedMore;
            payload_len = 0;
            for (std::size_t i = 0; i < 8u; ++i) {
                payload_len = (payload_len << 8u) | static_cast<std::uint64_t>(static_cast<std::uint8_t>(m_buf[offset + i]));
            }
            if ((payload_len & (1ULL << 63u)) != 0) return Result::ProtocolError;
            offset += 8u;
        }

        if (payload_len > max_payload_size) {
            return Result::PayloadTooLarge;
        }

        // Reject invalid reserved opcodes.
        if ((op >= 3u && op <= 7u) || op >= 11u) {
            return Result::ProtocolError;
        }

        std::uint8_t mask_key[4]{};
        if (masked) {
            if (m_buf.size() < offset + 4u) return Result::NeedMore;
            for (std::size_t i = 0; i < 4u; ++i) {
                mask_key[i] = static_cast<std::uint8_t>(m_buf[offset + i]);
            }
            offset += 4u;
        }

        const std::size_t total_len = offset + static_cast<std::size_t>(payload_len);
        if (m_buf.size() < total_len) return Result::NeedMore;

        out_frame.fin = fin;
        out_frame.opcode = static_cast<WsOpcode>(op);
        out_frame.payload.resize(static_cast<std::size_t>(payload_len));
        for (std::size_t i = 0; i < static_cast<std::size_t>(payload_len); ++i) {
            const std::uint8_t c = static_cast<std::uint8_t>(m_buf[offset + i]);
            out_frame.payload[i] = static_cast<char>(masked ? (c ^ mask_key[i & 3u]) : c);
        }

        m_buf.erase(0, total_len);
        return Result::FrameReady;
    }
};

/// <summary>
/// Thread-safe handle for sending WebSocket messages on an upgraded connection.
/// 用於已升級連線之執行緒安全 WebSocket 訊息傳送控制項。
/// </summary>
class WebSocketSession {
public:
    using SendRawFunc = std::function<bool(std::string)>;
    using IsOpenFunc = std::function<bool()>;
    using CloseFunc = std::function<void()>;

private:
    SendRawFunc m_send{};
    IsOpenFunc m_is_open{};
    CloseFunc m_close{};
    std::string m_remote_ip{};
    std::atomic<bool> m_closed{false};

public:
    WebSocketSession(SendRawFunc send_fn, IsOpenFunc open_fn, CloseFunc close_fn, std::string ip = "")
        : m_send(std::move(send_fn)), m_is_open(std::move(open_fn)), m_close(std::move(close_fn)), m_remote_ip(std::move(ip)) {}

    COMPAT_NODISCARD auto is_open() const noexcept -> bool {
        return !m_closed.load(std::memory_order_acquire) && m_is_open && m_is_open();
    }

    COMPAT_NODISCARD auto remote_ip() const noexcept -> const std::string& {
        return m_remote_ip;
    }

    auto send_text(const string_view msg) -> bool {
        if (!is_open()) return false;
        return m_send(encode_ws_frame(WsOpcode::Text, msg, true));
    }

    auto send_binary(const string_view data) -> bool {
        if (!is_open()) return false;
        return m_send(encode_ws_frame(WsOpcode::Binary, data, true));
    }

    auto send_ping(const string_view payload = "") -> bool {
        if (!is_open()) return false;
        return m_send(encode_ws_frame(WsOpcode::Ping, payload, true));
    }

    auto send_pong(const string_view payload = "") -> bool {
        if (!is_open()) return false;
        return m_send(encode_ws_frame(WsOpcode::Pong, payload, true));
    }

    auto close(const std::uint16_t code = 1000u, const string_view reason = "") -> void {
        if (!m_closed.exchange(true, std::memory_order_acq_rel)) {
            std::string payload;
            payload.push_back(static_cast<char>((code >> 8u) & 0xFFu));
            payload.push_back(static_cast<char>(code & 0xFFu));
            payload.append(reason.data(), reason.size());
            if (m_send) {
                const bool ok = m_send(encode_ws_frame(WsOpcode::Close, payload, true));
                (void)ok;
            }
            if (m_close) m_close();
        }
    }
};

struct WebSocketCallbacks {
    std::function<void(WebSocketSession&)> on_open{};
    std::function<void(WebSocketSession&, string_view, bool)> on_message{};
    std::function<void(WebSocketSession&, std::uint16_t, string_view)> on_close{};
    std::function<void(WebSocketSession&, string_view)> on_error{};
};

} // namespace httplib23
// <<< END MODULE: src/detail/websocket.hpp

// >>> BEGIN MODULE: src/detail/tls.hpp
// filepath: src/detail/tls.hpp
/**
 * @file tls.hpp
 * @brief Optional dual-backend TLS transport layer (Windows Schannel / POSIX OpenSSL)
 *        gated by -DHTTPLIB23_ENABLE_TLS (strictly zero-dependency when disabled).
 *        可選式雙後端 TLS 傳輸層（Windows Schannel / POSIX OpenSSL），
 *        透過 -DHTTPLIB23_ENABLE_TLS 啟用（預設關閉，維持零外部相依）。
 */


#if defined(HTTPLIB23_ENABLE_TLS)
    #if defined(HTTPLIB23_PLATFORM_WINDOWS) && !defined(HTTPLIB23_TLS_BACKEND_OPENSSL)
        #define HTTPLIB23_TLS_SCHANNEL 1
        #ifndef SECURITY_WIN32
            #define SECURITY_WIN32
        #endif
        #include <security.h>
        #include <schannel.h>
        #include <wincrypt.h>
        #pragma comment(lib, "secur32.lib")
        #pragma comment(lib, "crypt32.lib")
        #pragma comment(lib, "advapi32.lib")
    #else
        #define HTTPLIB23_TLS_OPENSSL 1
        #include <openssl/ssl.h>
        #include <openssl/err.h>
        #include <openssl/x509.h>
        #include <openssl/x509v3.h>
        #include <openssl/pem.h>
        #include <openssl/evp.h>
        #include <openssl/rsa.h>
        #include <openssl/bn.h>
    #endif
#endif

namespace httplib23 {

/// <summary>
/// Server-side TLS configuration supporting PEM (OpenSSL), PFX/CertStore (Schannel),
/// and ephemeral self-signed certificates for local testing.
/// 伺服器端 TLS 設定，支援 PEM（OpenSSL）、PFX/CertStore（Schannel）與測試用臨時自簽憑證。
/// </summary>
struct TlsServerOptions {
    bool enabled{false};
    std::string cert_file{};
    std::string key_file{};
    std::string cert_pem{};
    std::string key_pem{};
    std::string pfx_file{};
    std::string pfx_password{};
    std::string cert_subject{};
    bool generate_self_signed_for_test{false};
};

/// <summary>
/// Client-side TLS configuration controlling peer verification, CA bundle, and SNI.
/// 客戶端 TLS 設定，控制憑證驗證、CA 信任清單與 SNI 主機名稱。
/// </summary>
struct TlsClientOptions {
    bool enabled{false};
    bool verify_peer{true};
    std::string ca_file{};
    std::string sni_hostname{};
};

#if defined(HTTPLIB23_ENABLE_TLS)
namespace detail {

COMPAT_NODISCARD inline auto is_ip_address_literal(const std::string& host) noexcept -> bool {
    sockaddr_in a4{};
    sockaddr_in6 a6{};
    return (::inet_pton(AF_INET, host.c_str(), &a4.sin_addr) == 1) ||
           (::inet_pton(AF_INET6, host.c_str(), &a6.sin6_addr) == 1);
}

#if defined(HTTPLIB23_TLS_OPENSSL)

// ============================================================================
// OpenSSL Backend (Linux / macOS / optional Windows)
// ============================================================================

/// <summary>
/// Non-blocking memory-BIO OpenSSL server session safe across IOCP, epoll, kqueue, and io_uring.
/// 基於記憶體 BIO 之非阻塞 OpenSSL 伺服器工作階段，相容於 IOCP、epoll、kqueue 與 io_uring。
/// </summary>
class TlsServerSession final {
private:
    std::mutex m_mutex{};
    SSL* m_ssl{nullptr};
    BIO* m_rbio{nullptr};
    BIO* m_wbio{nullptr};
    bool m_handshake_done{false};
    std::string m_pending_plain{};

    auto drain_wbio_locked(std::string& out_to_wire) -> void {
        char buf[8192]{};
        while (true) {
            const int n = ::BIO_read(m_wbio, buf, static_cast<int>(sizeof(buf)));
            if (n > 0) {
                out_to_wire.append(buf, static_cast<std::size_t>(n));
            } else {
                break;
            }
        }
    }

    auto flush_pending_locked(std::string& out_to_wire) -> bool {
        if (m_pending_plain.empty()) return true;
        std::size_t off = 0u;
        while (off < m_pending_plain.size()) {
            const int chunk = static_cast<int>((m_pending_plain.size() - off) > 16384u ? 16384u : (m_pending_plain.size() - off));
            const int w = ::SSL_write(m_ssl, m_pending_plain.data() + off, chunk);
            if (w > 0) {
                off += static_cast<std::size_t>(w);
                drain_wbio_locked(out_to_wire);
            } else {
                const int err = ::SSL_get_error(m_ssl, w);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    m_pending_plain.erase(0u, off);
                    return true;
                }
                return false;
            }
        }
        m_pending_plain.clear();
        return true;
    }

public:
    explicit TlsServerSession(SSL_CTX* ctx) noexcept {
        if (!ctx) return;
        m_ssl = ::SSL_new(ctx);
        if (!m_ssl) return;
        m_rbio = ::BIO_new(::BIO_s_mem());
        m_wbio = ::BIO_new(::BIO_s_mem());
        if (!m_rbio || !m_wbio) {
            if (m_rbio) ::BIO_free(m_rbio);
            if (m_wbio) ::BIO_free(m_wbio);
            ::SSL_free(m_ssl);
            m_ssl = nullptr;
            m_rbio = nullptr;
            m_wbio = nullptr;
            return;
        }
        ::SSL_set_bio(m_ssl, m_rbio, m_wbio);
        ::SSL_set_accept_state(m_ssl);
    }

    ~TlsServerSession() {
        if (m_ssl) {
            ::SSL_free(m_ssl);
            m_ssl = nullptr;
        }
    }

    TlsServerSession(const TlsServerSession&) = delete;
    auto operator=(const TlsServerSession&) -> TlsServerSession& = delete;

    COMPAT_NODISCARD auto is_valid() const noexcept -> bool { return m_ssl != nullptr; }

    COMPAT_NODISCARD auto is_handshake_complete() noexcept -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_handshake_done;
    }

    auto process_incoming(
        const char* data,
        const std::size_t len,
        std::string& out_to_wire,
        std::string& out_plaintext
    ) -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_ssl) return false;

        if (len > 0u) {
            std::size_t off = 0u;
            while (off < len) {
                const int chunk = static_cast<int>((len - off) > 65536u ? 65536u : (len - off));
                const int w = ::BIO_write(m_rbio, data + off, chunk);
                if (w <= 0) return false;
                off += static_cast<std::size_t>(w);
            }
        }

        if (!m_handshake_done) {
            const int rc = ::SSL_do_handshake(m_ssl);
            drain_wbio_locked(out_to_wire);
            if (rc == 1) {
                m_handshake_done = true;
                if (!flush_pending_locked(out_to_wire)) return false;
            } else {
                const int err = ::SSL_get_error(m_ssl, rc);
                if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
                    return false;
                }
                return true;
            }
        }

        char buf[8192]{};
        while (true) {
            const int r = ::SSL_read(m_ssl, buf, static_cast<int>(sizeof(buf)));
            if (r > 0) {
                out_plaintext.append(buf, static_cast<std::size_t>(r));
                drain_wbio_locked(out_to_wire);
            } else {
                drain_wbio_locked(out_to_wire);
                const int err = ::SSL_get_error(m_ssl, r);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    return true;
                }
                return false;
            }
        }
    }

    auto encrypt(const char* data, const std::size_t len, std::string& out_to_wire) -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_ssl) return false;
        if (!m_handshake_done) {
            m_pending_plain.append(data, len);
            return true;
        }
        std::size_t off = 0u;
        while (off < len) {
            const int chunk = static_cast<int>((len - off) > 16384u ? 16384u : (len - off));
            const int w = ::SSL_write(m_ssl, data + off, chunk);
            if (w > 0) {
                off += static_cast<std::size_t>(w);
                drain_wbio_locked(out_to_wire);
            } else {
                const int err = ::SSL_get_error(m_ssl, w);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    m_pending_plain.append(data + off, len - off);
                    return true;
                }
                return false;
            }
        }
        return true;
    }
};

/// <summary>
/// Owns OpenSSL SSL_CTX and creates per-connection TlsServerSession instances.
/// 持有 OpenSSL SSL_CTX 並建立每連線 TlsServerSession 實例。
/// </summary>
class TlsServerContext final {
private:
    SSL_CTX* m_ctx{nullptr};

    static auto generate_self_signed(SSL_CTX* ctx) noexcept -> bool {
        EVP_PKEY* pkey = nullptr;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
        pkey = ::EVP_RSA_gen(2048);
#else
        EVP_PKEY_CTX* pctx = ::EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr);
        if (pctx) {
            if (::EVP_PKEY_keygen_init(pctx) > 0 && ::EVP_PKEY_CTX_set_rsa_keygen_bits(pctx, 2048) > 0) {
                (void)::EVP_PKEY_keygen(pctx, &pkey);
            }
            ::EVP_PKEY_CTX_free(pctx);
        }
#endif
        if (!pkey) return false;

        X509* x509 = ::X509_new();
        if (!x509) {
            ::EVP_PKEY_free(pkey);
            return false;
        }
        ::X509_set_version(x509, 2);
        ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), 1);
        ::X509_gmtime_adj(::X509_get_notBefore(x509), 0);
        ::X509_gmtime_adj(::X509_get_notAfter(x509), 31536000L);
        ::X509_set_pubkey(x509, pkey);

        X509_NAME* name = ::X509_get_subject_name(x509);
        ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
        ::X509_set_issuer_name(x509, name);

        X509V3_CTX v3ctx{};
        X509V3_set_ctx_nodb(&v3ctx);
        X509V3_set_ctx(&v3ctx, x509, x509, nullptr, nullptr, 0);
        X509_EXTENSION* ext = ::X509V3_EXT_conf_nid(nullptr, &v3ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1,IP:::1");
        if (ext) {
            ::X509_add_ext(x509, ext, -1);
            ::X509_EXTENSION_free(ext);
        }

        const bool ok = (::X509_sign(x509, pkey, ::EVP_sha256()) != 0) &&
                        (::SSL_CTX_use_certificate(ctx, x509) == 1) &&
                        (::SSL_CTX_use_PrivateKey(ctx, pkey) == 1) &&
                        (::SSL_CTX_check_private_key(ctx) == 1);

        ::X509_free(x509);
        ::EVP_PKEY_free(pkey);
        return ok;
    }

public:
    TlsServerContext() = default;
    ~TlsServerContext() {
        if (m_ctx) {
            ::SSL_CTX_free(m_ctx);
            m_ctx = nullptr;
        }
    }

    TlsServerContext(const TlsServerContext&) = delete;
    auto operator=(const TlsServerContext&) -> TlsServerContext& = delete;

    COMPAT_NODISCARD auto init(const TlsServerOptions& opts) noexcept -> bool {
        if (m_ctx) {
            ::SSL_CTX_free(m_ctx);
            m_ctx = nullptr;
        }
        m_ctx = ::SSL_CTX_new(::TLS_server_method());
        if (!m_ctx) return false;
        ::SSL_CTX_set_min_proto_version(m_ctx, TLS1_2_VERSION);

        if (!opts.cert_file.empty() && !opts.key_file.empty()) {
            if (::SSL_CTX_use_certificate_chain_file(m_ctx, opts.cert_file.c_str()) != 1 ||
                ::SSL_CTX_use_PrivateKey_file(m_ctx, opts.key_file.c_str(), SSL_FILETYPE_PEM) != 1 ||
                ::SSL_CTX_check_private_key(m_ctx) != 1) {
                return false;
            }
            return true;
        }
        if (!opts.cert_pem.empty() && !opts.key_pem.empty()) {
            BIO* cbio = ::BIO_new_mem_buf(opts.cert_pem.data(), static_cast<int>(opts.cert_pem.size()));
            BIO* kbio = ::BIO_new_mem_buf(opts.key_pem.data(), static_cast<int>(opts.key_pem.size()));
            X509* cert = cbio ? ::PEM_read_bio_X509(cbio, nullptr, nullptr, nullptr) : nullptr;
            EVP_PKEY* key = kbio ? ::PEM_read_bio_PrivateKey(kbio, nullptr, nullptr, nullptr) : nullptr;
            const bool ok = cert && key &&
                            (::SSL_CTX_use_certificate(m_ctx, cert) == 1) &&
                            (::SSL_CTX_use_PrivateKey(m_ctx, key) == 1) &&
                            (::SSL_CTX_check_private_key(m_ctx) == 1);
            if (cert) ::X509_free(cert);
            if (key) ::EVP_PKEY_free(key);
            if (cbio) ::BIO_free(cbio);
            if (kbio) ::BIO_free(kbio);
            return ok;
        }
        if (opts.generate_self_signed_for_test) {
            return generate_self_signed(m_ctx);
        }
        return false;
    }

    COMPAT_NODISCARD auto create_session() const -> std::unique_ptr<TlsServerSession> {
        if (!m_ctx) return nullptr;
        auto sess = std::make_unique<TlsServerSession>(m_ctx);
        return sess->is_valid() ? std::move(sess) : nullptr;
    }
};

/// <summary>
/// Blocking OpenSSL client TLS session compatible with httplib23::Client Keep-Alive pooling.
/// 阻塞式 OpenSSL 客戶端 TLS 工作階段，相容於 httplib23::Client Keep-Alive 連線池。
/// </summary>
class TlsClientSession final {
private:
    SSL_CTX* m_ctx{nullptr};
    SSL* m_ssl{nullptr};

public:
    TlsClientSession() = default;
    ~TlsClientSession() {
        close();
    }

    TlsClientSession(const TlsClientSession&) = delete;
    auto operator=(const TlsClientSession&) -> TlsClientSession& = delete;

    COMPAT_NODISCARD auto handshake(const socket_t sock, const std::string& host, const TlsClientOptions& opts) noexcept -> bool {
        close();
        m_ctx = ::SSL_CTX_new(::TLS_client_method());
        if (!m_ctx) return false;
        ::SSL_CTX_set_min_proto_version(m_ctx, TLS1_2_VERSION);

        const std::string target = opts.sni_hostname.empty() ? host : opts.sni_hostname;
        if (opts.verify_peer) {
            if (!opts.ca_file.empty()) {
                if (::SSL_CTX_load_verify_locations(m_ctx, opts.ca_file.c_str(), nullptr) != 1) {
                    close();
                    return false;
                }
            } else {
                (void)::SSL_CTX_set_default_verify_paths(m_ctx);
            }
            ::SSL_CTX_set_verify(m_ctx, SSL_VERIFY_PEER, nullptr);
        } else {
            ::SSL_CTX_set_verify(m_ctx, SSL_VERIFY_NONE, nullptr);
        }

        m_ssl = ::SSL_new(m_ctx);
        if (!m_ssl) {
            close();
            return false;
        }

        if (!is_ip_address_literal(target)) {
            (void)::SSL_set_tlsext_host_name(m_ssl, target.c_str());
        }
        if (opts.verify_peer) {
            if (is_ip_address_literal(target)) {
                X509_VERIFY_PARAM* param = ::SSL_get0_param(m_ssl);
                if (param) (void)::X509_VERIFY_PARAM_set1_ip_asc(param, target.c_str());
            } else {
                (void)::SSL_set1_host(m_ssl, target.c_str());
            }
        }

        ::SSL_set_fd(m_ssl, static_cast<int>(sock));
        if (::SSL_connect(m_ssl) != 1) {
            close();
            return false;
        }
        return true;
    }

    COMPAT_NODISCARD auto send_all(const socket_t /*sock*/, const string_view data) noexcept -> bool {
        if (!m_ssl) return false;
        std::size_t off = 0u;
        while (off < data.size()) {
            const int chunk = static_cast<int>((data.size() - off) > 16384u ? 16384u : (data.size() - off));
            const int n = ::SSL_write(m_ssl, data.data() + off, chunk);
            if (n <= 0) return false;
            off += static_cast<std::size_t>(n);
        }
        return true;
    }

    COMPAT_NODISCARD auto recv_some(const socket_t /*sock*/, char* buf, const std::size_t cap) noexcept -> ssize_t {
        if (!m_ssl) return -1;
        return static_cast<ssize_t>(::SSL_read(m_ssl, buf, static_cast<int>(cap)));
    }

    auto close() noexcept -> void {
        if (m_ssl) {
            (void)::SSL_shutdown(m_ssl);
            ::SSL_free(m_ssl);
            m_ssl = nullptr;
        }
        if (m_ctx) {
            ::SSL_CTX_free(m_ctx);
            m_ctx = nullptr;
        }
    }
};

#elif defined(HTTPLIB23_TLS_SCHANNEL)

// ============================================================================
// Windows Schannel Native Backend (Zero External Dependencies)
// ============================================================================

/// <summary>
/// Non-blocking buffer-based Windows Schannel server TLS session.
/// 基於緩衝區之非阻塞 Windows Schannel 伺服器 TLS 工作階段。
/// </summary>
class TlsServerSession final {
private:
    std::mutex m_mutex{};
    CredHandle* m_cred{nullptr};
    CtxtHandle m_ctxt{};
    bool m_has_ctxt{false};
    bool m_handshake_done{false};
    SecPkgContext_StreamSizes m_sizes{};
    std::string m_enc_in{};
    std::string m_pending_plain{};

    auto encrypt_locked(const char* data, const std::size_t len, std::string& out_to_wire) -> bool {
        std::size_t off = 0u;
        const std::size_t max_msg = (m_sizes.cbMaximumMessage > 0u) ? static_cast<std::size_t>(m_sizes.cbMaximumMessage) : 16384u;
        while (off < len) {
            const std::size_t chunk_len = ((len - off) > max_msg) ? max_msg : (len - off);
            const std::size_t total = static_cast<std::size_t>(m_sizes.cbHeader) + chunk_len + static_cast<std::size_t>(m_sizes.cbTrailer);
            std::string frame;
            frame.resize(total);
            std::memcpy(&frame[m_sizes.cbHeader], data + off, chunk_len);

            SecBuffer bufs[4]{};
            bufs[0].BufferType = SECBUFFER_STREAM_HEADER;
            bufs[0].cbBuffer = m_sizes.cbHeader;
            bufs[0].pvBuffer = &frame[0];

            bufs[1].BufferType = SECBUFFER_DATA;
            bufs[1].cbBuffer = static_cast<unsigned long>(chunk_len);
            bufs[1].pvBuffer = &frame[m_sizes.cbHeader];

            bufs[2].BufferType = SECBUFFER_STREAM_TRAILER;
            bufs[2].cbBuffer = m_sizes.cbTrailer;
            bufs[2].pvBuffer = &frame[m_sizes.cbHeader + chunk_len];

            bufs[3].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc desc{};
            desc.ulVersion = SECBUFFER_VERSION;
            desc.cBuffers = 4;
            desc.pBuffers = bufs;

            const SECURITY_STATUS st = ::EncryptMessage(&m_ctxt, 0, &desc, 0);
            if (st != SEC_E_OK) return false;

            const std::size_t out_len = static_cast<std::size_t>(bufs[0].cbBuffer) +
                                        static_cast<std::size_t>(bufs[1].cbBuffer) +
                                        static_cast<std::size_t>(bufs[2].cbBuffer);
            out_to_wire.append(frame.data(), out_len);
            off += chunk_len;
        }
        return true;
    }

public:
    explicit TlsServerSession(CredHandle* cred) noexcept : m_cred(cred) {}

    ~TlsServerSession() {
        if (m_has_ctxt) {
            ::DeleteSecurityContext(&m_ctxt);
            m_has_ctxt = false;
        }
    }

    TlsServerSession(const TlsServerSession&) = delete;
    auto operator=(const TlsServerSession&) -> TlsServerSession& = delete;

    COMPAT_NODISCARD auto is_valid() const noexcept -> bool { return m_cred != nullptr; }

    COMPAT_NODISCARD auto is_handshake_complete() noexcept -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_handshake_done;
    }

    auto process_incoming(
        const char* data,
        const std::size_t len,
        std::string& out_to_wire,
        std::string& out_plaintext
    ) -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_cred) return false;
        if (len > 0u) {
            m_enc_in.append(data, len);
        }

        while (!m_handshake_done) {
            if (m_enc_in.empty()) return true;

            SecBuffer in_bufs[2]{};
            in_bufs[0].BufferType = SECBUFFER_TOKEN;
            in_bufs[0].cbBuffer = static_cast<unsigned long>(m_enc_in.size());
            in_bufs[0].pvBuffer = &m_enc_in[0];
            in_bufs[1].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc in_desc{};
            in_desc.ulVersion = SECBUFFER_VERSION;
            in_desc.cBuffers = 2;
            in_desc.pBuffers = in_bufs;

            SecBuffer out_bufs[1]{};
            out_bufs[0].BufferType = SECBUFFER_TOKEN;
            out_bufs[0].cbBuffer = 0;
            out_bufs[0].pvBuffer = nullptr;

            SecBufferDesc out_desc{};
            out_desc.ulVersion = SECBUFFER_VERSION;
            out_desc.cBuffers = 1;
            out_desc.pBuffers = out_bufs;

            DWORD ctxt_attr = 0;
            TimeStamp ts{};
            const DWORD req_flags = ASC_REQ_SEQUENCE_DETECT | ASC_REQ_REPLAY_DETECT |
                                    ASC_REQ_CONFIDENTIALITY | ASC_REQ_EXTENDED_ERROR |
                                    ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_STREAM;

            const SECURITY_STATUS st = ::AcceptSecurityContext(
                m_cred,
                m_has_ctxt ? &m_ctxt : nullptr,
                &in_desc,
                req_flags,
                0,
                &m_ctxt,
                &out_desc,
                &ctxt_attr,
                &ts
            );
            if (st == SEC_E_OK || st == SEC_I_CONTINUE_NEEDED) {
                m_has_ctxt = true;
            }

            if (out_bufs[0].pvBuffer && out_bufs[0].cbBuffer > 0) {
                out_to_wire.append(static_cast<const char*>(out_bufs[0].pvBuffer), out_bufs[0].cbBuffer);
                ::FreeContextBuffer(out_bufs[0].pvBuffer);
            }

            if (st == SEC_E_INCOMPLETE_MESSAGE) {
                return true;
            }
            if (in_bufs[1].BufferType == SECBUFFER_EXTRA && in_bufs[1].cbBuffer > 0) {
                const std::size_t extra = static_cast<std::size_t>(in_bufs[1].cbBuffer);
                m_enc_in.erase(0u, m_enc_in.size() - extra);
            } else {
                m_enc_in.clear();
            }

            if (st == SEC_E_OK) {
                if (::QueryContextAttributesA(&m_ctxt, SECPKG_ATTR_STREAM_SIZES, &m_sizes) != SEC_E_OK) {
                    return false;
                }
                m_handshake_done = true;
                if (!m_pending_plain.empty()) {
                    const std::string pend = std::move(m_pending_plain);
                    m_pending_plain.clear();
                    if (!encrypt_locked(pend.data(), pend.size(), out_to_wire)) return false;
                }
                break;
            }
            if (st != SEC_I_CONTINUE_NEEDED) {
                return false;
            }
        }

        // Decrypt loop for post-handshake application data.
        while (!m_enc_in.empty()) {
            SecBuffer bufs[4]{};
            bufs[0].BufferType = SECBUFFER_DATA;
            bufs[0].cbBuffer = static_cast<unsigned long>(m_enc_in.size());
            bufs[0].pvBuffer = &m_enc_in[0];
            bufs[1].BufferType = SECBUFFER_EMPTY;
            bufs[2].BufferType = SECBUFFER_EMPTY;
            bufs[3].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc desc{};
            desc.ulVersion = SECBUFFER_VERSION;
            desc.cBuffers = 4;
            desc.pBuffers = bufs;

            const SECURITY_STATUS st = ::DecryptMessage(&m_ctxt, &desc, 0, nullptr);
            if (st == SEC_E_INCOMPLETE_MESSAGE) {
                return true;
            }
            if (st == SEC_I_CONTEXT_EXPIRED) {
                return false;
            }
            if (st != SEC_E_OK && st != SEC_I_RENEGOTIATE) {
                return false;
            }

            const char* extra_ptr = nullptr;
            std::size_t extra_len = 0u;
            for (std::size_t i = 0u; i < 4u; ++i) {
                if (bufs[i].BufferType == SECBUFFER_DATA && bufs[i].pvBuffer && bufs[i].cbBuffer > 0) {
                    out_plaintext.append(static_cast<const char*>(bufs[i].pvBuffer), bufs[i].cbBuffer);
                } else if (bufs[i].BufferType == SECBUFFER_EXTRA && bufs[i].pvBuffer && bufs[i].cbBuffer > 0) {
                    extra_ptr = static_cast<const char*>(bufs[i].pvBuffer);
                    extra_len = static_cast<std::size_t>(bufs[i].cbBuffer);
                }
            }
            if (extra_ptr && extra_len > 0u) {
                std::string leftover(extra_ptr, extra_len);
                m_enc_in.swap(leftover);
            } else {
                m_enc_in.clear();
            }
        }
        return true;
    }

    auto encrypt(const char* data, const std::size_t len, std::string& out_to_wire) -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_cred) return false;
        if (!m_handshake_done) {
            m_pending_plain.append(data, len);
            return true;
        }
        return encrypt_locked(data, len, out_to_wire);
    }
};

/// <summary>
/// Owns Windows Schannel server credentials (PFX, MY store subject, or ephemeral self-signed test cert).
/// 持有 Windows Schannel 伺服器憑證（支援 PFX、憑證庫主題或測試用臨時自簽憑證）。
/// </summary>
class TlsServerContext final {
private:
    CredHandle m_cred{};
    bool m_has_cred{false};
    PCCERT_CONTEXT m_cert{nullptr};
    HCERTSTORE m_store{nullptr};
    HCRYPTPROV m_hprov{0};
    HCRYPTKEY m_hkey{0};
    std::string m_temp_container{};

    auto acquire_cred_from_cert() noexcept -> bool {
        if (!m_cert) return false;
        SCHANNEL_CRED sc{};
        sc.dwVersion = SCHANNEL_CRED_VERSION;
        sc.cCreds = 1;
        sc.paCred = &m_cert;
        sc.dwFlags = SCH_CRED_NO_DEFAULT_CREDS | SCH_USE_STRONG_CRYPTO;
#if defined(SP_PROT_TLS1_3_SERVER)
        sc.grbitEnabledProtocols = SP_PROT_TLS1_2_SERVER | SP_PROT_TLS1_3_SERVER;
#else
        sc.grbitEnabledProtocols = SP_PROT_TLS1_2_SERVER;
#endif
        TimeStamp ts{};
        SECURITY_STATUS st = ::AcquireCredentialsHandleA(
            nullptr, const_cast<LPSTR>(UNISP_NAME_A), SECPKG_CRED_INBOUND,
            nullptr, &sc, nullptr, nullptr, &m_cred, &ts);
#if defined(SP_PROT_TLS1_3_SERVER)
        if (st != SEC_E_OK) {
            sc.grbitEnabledProtocols = SP_PROT_TLS1_2_SERVER;
            st = ::AcquireCredentialsHandleA(
                nullptr, const_cast<LPSTR>(UNISP_NAME_A), SECPKG_CRED_INBOUND,
                nullptr, &sc, nullptr, nullptr, &m_cred, &ts);
        }
#endif
        if (st == SEC_E_OK) {
            m_has_cred = true;
            return true;
        }
        return false;
    }

    auto generate_self_signed() noexcept -> bool {
        static std::atomic<std::uint64_t> counter{0u};
        m_temp_container = "httplib23_test_" + std::to_string(::GetCurrentProcessId()) + "_" +
                           std::to_string(counter.fetch_add(1u, std::memory_order_relaxed));

        if (!::CryptAcquireContextA(&m_hprov, m_temp_container.c_str(), MS_ENH_RSA_AES_PROV_A, PROV_RSA_AES, CRYPT_NEWKEYSET)) {
            if (!::CryptAcquireContextA(&m_hprov, m_temp_container.c_str(), MS_ENH_RSA_AES_PROV_A, PROV_RSA_AES, 0)) {
                return false;
            }
        }
        if (!::CryptGenKey(m_hprov, AT_KEYEXCHANGE, (2048u << 16) | CRYPT_EXPORTABLE, &m_hkey)) {
            return false;
        }

        BYTE name_bytes[256]{};
        DWORD name_cb = static_cast<DWORD>(sizeof(name_bytes));
        if (!::CertStrToNameA(X509_ASN_ENCODING, "CN=localhost", CERT_X500_NAME_STR, nullptr, name_bytes, &name_cb, nullptr)) {
            return false;
        }
        CERT_NAME_BLOB subject_blob{};
        subject_blob.cbData = name_cb;
        subject_blob.pbData = name_bytes;

        std::wstring wcontainer(m_temp_container.begin(), m_temp_container.end());
        std::wstring wprov = L"Microsoft Enhanced RSA and AES Cryptographic Provider";
        CRYPT_KEY_PROV_INFO kpi{};
        kpi.pwszContainerName = const_cast<LPWSTR>(wcontainer.c_str());
        kpi.pwszProvName = const_cast<LPWSTR>(wprov.c_str());
        kpi.dwProvType = PROV_RSA_AES;
        kpi.dwKeySpec = AT_KEYEXCHANGE;

        CRYPT_ALGORITHM_IDENTIFIER sig_alg{};
        sig_alg.pszObjId = const_cast<LPSTR>(szOID_RSA_SHA256RSA);

        SYSTEMTIME end_time{};
        ::GetSystemTime(&end_time);
        end_time.wYear = static_cast<WORD>(end_time.wYear + 1);

        m_cert = ::CertCreateSelfSignCertificate(m_hprov, &subject_blob, 0, &kpi, &sig_alg, nullptr, &end_time, nullptr);
        if (!m_cert) return false;
        return acquire_cred_from_cert();
    }

public:
    TlsServerContext() = default;
    ~TlsServerContext() {
        cleanup();
    }

    TlsServerContext(const TlsServerContext&) = delete;
    auto operator=(const TlsServerContext&) -> TlsServerContext& = delete;

    auto cleanup() noexcept -> void {
        if (m_has_cred) {
            ::FreeCredentialsHandle(&m_cred);
            m_has_cred = false;
        }
        if (m_cert) {
            ::CertFreeCertificateContext(m_cert);
            m_cert = nullptr;
        }
        if (m_store) {
            ::CertCloseStore(m_store, 0);
            m_store = nullptr;
        }
        if (m_hkey) {
            ::CryptDestroyKey(m_hkey);
            m_hkey = 0;
        }
        if (m_hprov) {
            ::CryptReleaseContext(m_hprov, 0);
            m_hprov = 0;
        }
        if (!m_temp_container.empty()) {
            HCRYPTPROV tmp = 0;
            (void)::CryptAcquireContextA(&tmp, m_temp_container.c_str(), MS_ENH_RSA_AES_PROV_A, PROV_RSA_AES, CRYPT_DELETEKEYSET);
            m_temp_container.clear();
        }
    }

    COMPAT_NODISCARD auto init(const TlsServerOptions& opts) noexcept -> bool {
        cleanup();
        if (!opts.pfx_file.empty()) {
            std::ifstream ifs(opts.pfx_file, std::ios::binary);
            if (!ifs) return false;
            std::string pfx_data((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            CRYPT_DATA_BLOB blob{};
            blob.cbData = static_cast<DWORD>(pfx_data.size());
            blob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(pfx_data.data()));
            std::wstring wpwd(opts.pfx_password.begin(), opts.pfx_password.end());
            m_store = ::PFXImportCertStore(&blob, wpwd.c_str(), 0);
            if (!m_store) return false;
            m_cert = ::CertFindCertificateInStore(m_store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, CERT_FIND_HAS_PRIVATE_KEY, nullptr, nullptr);
            return acquire_cred_from_cert();
        }
        if (!opts.cert_subject.empty()) {
            m_store = ::CertOpenSystemStoreA(0, "MY");
            if (!m_store) return false;
            m_cert = ::CertFindCertificateInStore(m_store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, CERT_FIND_SUBJECT_STR_A, opts.cert_subject.c_str(), nullptr);
            return acquire_cred_from_cert();
        }
        if (opts.generate_self_signed_for_test) {
            return generate_self_signed();
        }
        return false;
    }

    COMPAT_NODISCARD auto create_session() -> std::unique_ptr<TlsServerSession> {
        if (!m_has_cred) return nullptr;
        auto sess = std::make_unique<TlsServerSession>(&m_cred);
        return sess->is_valid() ? std::move(sess) : nullptr;
    }
};

/// <summary>
/// Blocking Windows Schannel client TLS session compatible with httplib23::Client Keep-Alive pooling.
/// 阻塞式 Windows Schannel 客戶端 TLS 工作階段，相容於 httplib23::Client Keep-Alive 連線池。
/// </summary>
class TlsClientSession final {
private:
    CredHandle m_cred{};
    bool m_has_cred{false};
    CtxtHandle m_ctxt{};
    bool m_has_ctxt{false};
    SecPkgContext_StreamSizes m_sizes{};
    std::string m_enc_in{};
    std::string m_plain_out{};

    static auto raw_send_all(const socket_t sock, const char* data, const std::size_t len) noexcept -> bool {
        std::size_t off = 0u;
        while (off < len) {
            const int chunk = static_cast<int>((len - off) > 65536u ? 65536u : (len - off));
            const ssize_t n = ::send(sock, data + off, chunk, 0);
            if (n <= 0) return false;
            off += static_cast<std::size_t>(n);
        }
        return true;
    }

public:
    TlsClientSession() = default;
    ~TlsClientSession() {
        close();
    }

    TlsClientSession(const TlsClientSession&) = delete;
    auto operator=(const TlsClientSession&) -> TlsClientSession& = delete;

    COMPAT_NODISCARD auto handshake(const socket_t sock, const std::string& host, const TlsClientOptions& opts) noexcept -> bool {
        close();
        SCHANNEL_CRED sc{};
        sc.dwVersion = SCHANNEL_CRED_VERSION;
        sc.dwFlags = SCH_USE_STRONG_CRYPTO | (opts.verify_peer
            ? SCH_CRED_AUTO_CRED_VALIDATION
            : (SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS));
#if defined(SP_PROT_TLS1_3_CLIENT)
        sc.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT | SP_PROT_TLS1_3_CLIENT;
#else
        sc.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
#endif
        TimeStamp ts{};
        SECURITY_STATUS st = ::AcquireCredentialsHandleA(
            nullptr, const_cast<LPSTR>(UNISP_NAME_A), SECPKG_CRED_OUTBOUND,
            nullptr, &sc, nullptr, nullptr, &m_cred, &ts);
#if defined(SP_PROT_TLS1_3_CLIENT)
        if (st != SEC_E_OK) {
            sc.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
            st = ::AcquireCredentialsHandleA(
                nullptr, const_cast<LPSTR>(UNISP_NAME_A), SECPKG_CRED_OUTBOUND,
                nullptr, &sc, nullptr, nullptr, &m_cred, &ts);
        }
#endif
        if (st != SEC_E_OK) return false;
        m_has_cred = true;

        const std::string target = opts.sni_hostname.empty() ? host : opts.sni_hostname;
        const DWORD req_flags = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT |
                                ISC_REQ_CONFIDENTIALITY | ISC_RET_EXTENDED_ERROR |
                                ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM |
                                (opts.verify_peer ? 0u : ISC_REQ_MANUAL_CRED_VALIDATION);

        std::string in_buf;
        char tmp[8192]{};
        bool first_call = true;

        while (true) {
            SecBuffer in_sbufs[2]{};
            SecBufferDesc in_desc{};
            in_desc.ulVersion = SECBUFFER_VERSION;
            in_desc.cBuffers = 2;
            in_desc.pBuffers = in_sbufs;
            if (!first_call) {
                in_sbufs[0].BufferType = SECBUFFER_TOKEN;
                in_sbufs[0].cbBuffer = static_cast<unsigned long>(in_buf.size());
                in_sbufs[0].pvBuffer = in_buf.empty() ? nullptr : &in_buf[0];
                in_sbufs[1].BufferType = SECBUFFER_EMPTY;
            }

            SecBuffer out_sbufs[1]{};
            out_sbufs[0].BufferType = SECBUFFER_TOKEN;
            SecBufferDesc out_desc{};
            out_desc.ulVersion = SECBUFFER_VERSION;
            out_desc.cBuffers = 1;
            out_desc.pBuffers = out_sbufs;

            DWORD ctxt_attr = 0;
            st = ::InitializeSecurityContextA(
                &m_cred,
                first_call ? nullptr : &m_ctxt,
                const_cast<LPSTR>(target.c_str()),
                req_flags,
                0,
                SECURITY_NATIVE_DREP,
                first_call ? nullptr : &in_desc,
                0,
                &m_ctxt,
                &out_desc,
                &ctxt_attr,
                &ts
            );
            first_call = false;
            if (st == SEC_E_OK || st == SEC_I_CONTINUE_NEEDED) {
                m_has_ctxt = true;
            }

            if (out_sbufs[0].pvBuffer && out_sbufs[0].cbBuffer > 0) {
                const bool sent = raw_send_all(sock, static_cast<const char*>(out_sbufs[0].pvBuffer), out_sbufs[0].cbBuffer);
                ::FreeContextBuffer(out_sbufs[0].pvBuffer);
                if (!sent) {
                    close();
                    return false;
                }
            }

            if (st == SEC_E_OK) {
                if (in_sbufs[1].BufferType == SECBUFFER_EXTRA && in_sbufs[1].cbBuffer > 0) {
                    const std::size_t extra = static_cast<std::size_t>(in_sbufs[1].cbBuffer);
                    m_enc_in.assign(in_buf.data() + (in_buf.size() - extra), extra);
                }
                if (::QueryContextAttributesA(&m_ctxt, SECPKG_ATTR_STREAM_SIZES, &m_sizes) != SEC_E_OK) {
                    close();
                    return false;
                }
                return true;
            }
            if (st == SEC_I_CONTINUE_NEEDED) {
                if (in_sbufs[1].BufferType == SECBUFFER_EXTRA && in_sbufs[1].cbBuffer > 0) {
                    const std::size_t extra = static_cast<std::size_t>(in_sbufs[1].cbBuffer);
                    in_buf.erase(0u, in_buf.size() - extra);
                } else {
                    in_buf.clear();
                }
                if (in_buf.empty()) {
                    const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
                    if (n <= 0) {
                        close();
                        return false;
                    }
                    in_buf.append(tmp, static_cast<std::size_t>(n));
                }
            } else if (st == SEC_E_INCOMPLETE_MESSAGE) {
                const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
                if (n <= 0) {
                    close();
                    return false;
                }
                in_buf.append(tmp, static_cast<std::size_t>(n));
            } else {
                close();
                return false;
            }
        }
    }

    COMPAT_NODISCARD auto send_all(const socket_t sock, const string_view data) noexcept -> bool {
        if (!m_has_ctxt) return false;
        std::size_t off = 0u;
        const std::size_t max_msg = (m_sizes.cbMaximumMessage > 0u) ? static_cast<std::size_t>(m_sizes.cbMaximumMessage) : 16384u;
        while (off < data.size()) {
            const std::size_t chunk_len = ((data.size() - off) > max_msg) ? max_msg : (data.size() - off);
            std::string frame;
            frame.resize(static_cast<std::size_t>(m_sizes.cbHeader) + chunk_len + static_cast<std::size_t>(m_sizes.cbTrailer));
            std::memcpy(&frame[m_sizes.cbHeader], data.data() + off, chunk_len);

            SecBuffer bufs[4]{};
            bufs[0].BufferType = SECBUFFER_STREAM_HEADER;
            bufs[0].cbBuffer = m_sizes.cbHeader;
            bufs[0].pvBuffer = &frame[0];
            bufs[1].BufferType = SECBUFFER_DATA;
            bufs[1].cbBuffer = static_cast<unsigned long>(chunk_len);
            bufs[1].pvBuffer = &frame[m_sizes.cbHeader];
            bufs[2].BufferType = SECBUFFER_STREAM_TRAILER;
            bufs[2].cbBuffer = m_sizes.cbTrailer;
            bufs[2].pvBuffer = &frame[m_sizes.cbHeader + chunk_len];
            bufs[3].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc desc{};
            desc.ulVersion = SECBUFFER_VERSION;
            desc.cBuffers = 4;
            desc.pBuffers = bufs;
            if (::EncryptMessage(&m_ctxt, 0, &desc, 0) != SEC_E_OK) return false;
            const std::size_t out_len = static_cast<std::size_t>(bufs[0].cbBuffer) +
                                        static_cast<std::size_t>(bufs[1].cbBuffer) +
                                        static_cast<std::size_t>(bufs[2].cbBuffer);
            if (!raw_send_all(sock, frame.data(), out_len)) return false;
            off += chunk_len;
        }
        return true;
    }

    COMPAT_NODISCARD auto recv_some(const socket_t sock, char* buf, const std::size_t cap) noexcept -> ssize_t {
        if (!m_has_ctxt) return -1;
        while (m_plain_out.empty()) {
            if (!m_enc_in.empty()) {
                SecBuffer bufs[4]{};
                bufs[0].BufferType = SECBUFFER_DATA;
                bufs[0].cbBuffer = static_cast<unsigned long>(m_enc_in.size());
                bufs[0].pvBuffer = &m_enc_in[0];
                bufs[1].BufferType = SECBUFFER_EMPTY;
                bufs[2].BufferType = SECBUFFER_EMPTY;
                bufs[3].BufferType = SECBUFFER_EMPTY;

                SecBufferDesc desc{};
                desc.ulVersion = SECBUFFER_VERSION;
                desc.cBuffers = 4;
                desc.pBuffers = bufs;

                const SECURITY_STATUS st = ::DecryptMessage(&m_ctxt, &desc, 0, nullptr);
                if (st == SEC_E_OK) {
                    const char* extra_ptr = nullptr;
                    std::size_t extra_len = 0u;
                    for (std::size_t i = 0u; i < 4u; ++i) {
                        if (bufs[i].BufferType == SECBUFFER_DATA && bufs[i].pvBuffer && bufs[i].cbBuffer > 0) {
                            m_plain_out.append(static_cast<const char*>(bufs[i].pvBuffer), bufs[i].cbBuffer);
                        } else if (bufs[i].BufferType == SECBUFFER_EXTRA && bufs[i].pvBuffer && bufs[i].cbBuffer > 0) {
                            extra_ptr = static_cast<const char*>(bufs[i].pvBuffer);
                            extra_len = static_cast<std::size_t>(bufs[i].cbBuffer);
                        }
                    }
                    if (extra_ptr && extra_len > 0u) {
                        std::string leftover(extra_ptr, extra_len);
                        m_enc_in.swap(leftover);
                    } else {
                        m_enc_in.clear();
                    }
                    if (!m_plain_out.empty()) break;
                    continue;
                }
                if (st == SEC_I_CONTEXT_EXPIRED) return 0;
                if (st != SEC_E_INCOMPLETE_MESSAGE) return -1;
            }

            char tmp[8192]{};
            const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
            if (n <= 0) return n;
            m_enc_in.append(tmp, static_cast<std::size_t>(n));
        }

        const std::size_t take = (m_plain_out.size() < cap) ? m_plain_out.size() : cap;
        std::memcpy(buf, m_plain_out.data(), take);
        m_plain_out.erase(0u, take);
        return static_cast<ssize_t>(take);
    }

    auto close() noexcept -> void {
        if (m_has_ctxt) {
            ::DeleteSecurityContext(&m_ctxt);
            m_has_ctxt = false;
        }
        if (m_has_cred) {
            ::FreeCredentialsHandle(&m_cred);
            m_has_cred = false;
        }
        m_enc_in.clear();
        m_plain_out.clear();
    }
};

#endif // HTTPLIB23_TLS_OPENSSL / HTTPLIB23_TLS_SCHANNEL

} // namespace detail
#endif // HTTPLIB23_ENABLE_TLS

} // namespace httplib23
// <<< END MODULE: src/detail/tls.hpp

// >>> BEGIN MODULE: src/detail/session.hpp
// filepath: src/detail/session.hpp
/**
 * @file session.hpp
 * @brief Per-connection HTTP session state machine, SessionPool, async write queue,
 *        and IOCP lifetime guards (AcceptEx / Read / Write).
 *        每連線 HTTP Session 狀態機、SessionPool、非同步寫入佇列與 IOCP 生命週期防護結構。
 */


namespace httplib23 {

// ============================================================================
// 8. Connection Session State Machine & Object Pool
// ============================================================================

struct ConnectionSession;

/// <summary>
/// Represents a single queued HTTP response, file transfer, or streaming frame to be sent asynchronously.
/// 代表單筆待非同步傳送的 HTTP 回應、零拷貝檔案傳輸或串流訊框。
/// </summary>
struct WriteChunk {
    std::string header{};
    std::string body{};
    std::size_t header_offset{0};
    std::size_t body_offset{0};
    bool close_after{false};
    bool is_file{false};
    std::string file_path{};
    std::uint64_t file_offset{0};
    std::uint64_t file_remaining{0};
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    HANDLE file_handle{INVALID_HANDLE_VALUE};
    TRANSMIT_FILE_BUFFERS tf_buffers{};
    bool tf_in_flight{false};
#else
    int file_fd{-1};
#endif

    /// <summary>
    /// Releases any OS file handle associated with this chunk.
    /// 釋放與本傳輸項目關聯的作業系統檔案控制代碼。
    /// </summary>
    auto close_file_handle() noexcept -> void {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        if (file_handle != INVALID_HANDLE_VALUE) {
            ::CloseHandle(file_handle);
            file_handle = INVALID_HANDLE_VALUE;
        }
#else
        if (file_fd >= 0) {
            ::close(file_fd);
            file_fd = -1;
        }
#endif
    }

    /// <summary>
    /// Returns true when header, body, and any file range have been completely written.
    /// 當標頭、主體與所有檔案區段皆已完整寫出時回傳 true。
    /// </summary>
    COMPAT_NODISCARD auto is_complete() const noexcept -> bool {
        if (is_file) {
            return header_offset >= header.size() && file_remaining == 0;
        }
        return header_offset >= header.size() && body_offset >= body.size();
    }
};

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
enum class IOOperation : std::uint8_t { ACCEPT, READ, WRITE };

/// <summary>
/// Standard-layout header placing WSAOVERLAPPED as the first member so pointer recovery
/// avoids WinSDK CONTAINING_RECORD null-pointer offset UB under UBSan.
/// 標準佈局標頭，將 WSAOVERLAPPED 置於首位以避免 UBSan 下的 CONTAINING_RECORD 空指標偏移 UB。
/// </summary>
struct OverlappedHeader {
    WSAOVERLAPPED overlapped{};
    IOOperation op_type{IOOperation::READ};
    void* ctx{nullptr};
};

/// <summary>
/// Pre-allocated context for asynchronous AcceptEx operations supporting IPv4 and IPv6.
/// 用於非同步 AcceptEx 操作之預配置上下文（同時支援 IPv4 與 IPv6）。
/// </summary>
struct AcceptContext {
    static constexpr std::size_t ADDR_SLOT_SIZE = sizeof(sockaddr_storage) + 16;

    OverlappedHeader ov{};
    socket_t accept_socket{invalid_socket};
    char addr_buf[2 * ADDR_SLOT_SIZE]{};
};

/// <summary>
/// Overlapped I/O context holding an owning session reference for the lifetime of an active IOCP op.
/// 在 IOCP 操作進行期間持有 Session 擁有權參考之 Overlapped I/O 上下文。
/// </summary>
struct IoContext {
    OverlappedHeader ov{};
    WSABUF wsa_bufs[2]{};
    char buffer[8192]{};
    IOOperation op_type{IOOperation::READ};
    socket_t socket{invalid_socket};
    // Keeps ConnectionSession alive until the kernel posts completion (prevents UAF).
    // 確保核心完成事件送達前 ConnectionSession 保持存活（防止 Use-After-Free）。
    std::shared_ptr<ConnectionSession> owner{};
};

// Backwards-compatible alias / 向下相容別名
using PerIoData = IoContext;
#endif

struct ConnectionSession {
    socket_t socket{invalid_socket};
    std::string rx_buffer{};
    std::string remote_ip{};
    std::atomic<std::int64_t> last_active_ms{
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    };
    bool header_parsed{false};
    std::size_t content_length{0};
    std::size_t header_length{0};
    bool is_chunked{false};
    detail::ChunkedDecoder chunked_decoder{};
    bool is_websocket{false};
    WsFrameDecoder ws_decoder{};
    std::shared_ptr<WebSocketSession> ws_session{};
    WebSocketCallbacks ws_callbacks{};
    bool keep_alive{true};
    std::atomic<bool> closed{false};

    // Async write queue serialized per connection to prevent overlapped buffer clobbering.
    // 每連線序列化之非同步寫入佇列，避免 overlapped 緩衝區遭到覆寫。
    std::mutex write_mutex{};
    std::deque<WriteChunk> write_queue{};
    bool write_in_progress{false};
    std::atomic<bool> is_writing{false};
    std::size_t reactor_id{0};
    bool closing_after_write{false};
#if defined(HTTPLIB23_ENABLE_TLS)
    std::unique_ptr<detail::TlsServerSession> tls{};
#endif

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    IoContext read_io{};
    IoContext write_io{};
    bool skip_iocp_on_success{false};
#else
    bool write_interest{false};
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
    std::uint32_t uring_conn_id{0};
    bool uring_recv_in_flight{false};
    bool uring_send_in_flight{false};
    bool uring_poll_sendfile{false};
    struct iovec uring_iov[2]{};
    std::string uring_fallback_rx{};
#endif
#endif

    /// <summary>
    /// Resets transient session state so the object can be safely reused by SessionPool.
    /// 重置連線狀態以供 SessionPool 安全重複使用。
    /// </summary>
    auto reset(const socket_t sock) noexcept -> void {
        socket = sock;
        rx_buffer.clear();
        if (rx_buffer.capacity() > 64u * 1024u) {
            std::string fresh;
            fresh.reserve(4096);
            rx_buffer.swap(fresh);
        }
        remote_ip.clear();
        header_parsed = false;
        content_length = 0;
        header_length = 0;
        is_chunked = false;
        chunked_decoder.reset();
        is_websocket = false;
        ws_decoder.reset();
        ws_session.reset();
        ws_callbacks = WebSocketCallbacks{};
        keep_alive = true;
        closed.store(false, std::memory_order_relaxed);
        {
            std::lock_guard<std::mutex> lock(write_mutex);
            for (auto& ch : write_queue) {
                ch.close_file_handle();
            }
            write_queue.clear();
            write_in_progress = false;
        }
        is_writing.store(false, std::memory_order_relaxed);
        reactor_id = 0;
        closing_after_write = false;
#if defined(HTTPLIB23_ENABLE_TLS)
        tls.reset();
#endif
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        skip_iocp_on_success = false;
        read_io.socket = sock;
        read_io.owner.reset();
        write_io.socket = sock;
        write_io.owner.reset();
#else
        write_interest = false;
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
        uring_conn_id = 0;
        uring_recv_in_flight = false;
        uring_send_in_flight = false;
        uring_poll_sendfile = false;
        uring_iov[0].iov_base = nullptr;
        uring_iov[0].iov_len = 0;
        uring_iov[1].iov_base = nullptr;
        uring_iov[1].iov_len = 0;
        uring_fallback_rx.clear();
#endif
#endif
        touch();
    }

    /// <summary>
    /// Updates the session's last-active timestamp for idle timeout tracking.
    /// 更新連線最後活動時間戳以供閒置逾時追蹤。
    /// </summary>
    auto touch() noexcept -> void {
        last_active_ms.store(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count(),
            std::memory_order_relaxed
        );
    }

    /// <summary>
    /// Reads the session's last-active timestamp in milliseconds since steady_clock epoch.
    /// 取得連線最後活動時間戳（steady_clock 毫秒）。
    /// </summary>
    COMPAT_NODISCARD auto get_last_active_ms() const noexcept -> std::int64_t {
        return last_active_ms.load(std::memory_order_relaxed);
    }
};

/// <summary>
/// Thread-safe reusable object pool for ConnectionSession instances to reduce heap contention.
/// 執行緒安全之 ConnectionSession 物件池，降低高併發短連線下堆積配置爭搶。
/// </summary>
class SessionPool : public std::enable_shared_from_this<SessionPool> {
private:
    static constexpr std::size_t MAX_POOLED_SESSIONS = 1024;
    std::mutex m_mutex{};
    std::vector<std::unique_ptr<ConnectionSession>> m_free_list{};

public:
    SessionPool() = default;

    /// <summary>
    /// Acquires a reset ConnectionSession wrapped in a recycling std::shared_ptr.
    /// 取得已重置的 ConnectionSession，於最後一個參考釋放時自動歸還物件池。
    /// </summary>
    COMPAT_NODISCARD auto acquire(const socket_t sock) -> std::shared_ptr<ConnectionSession> {
        std::unique_ptr<ConnectionSession> session;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (!m_free_list.empty()) {
                session = std::move(m_free_list.back());
                m_free_list.pop_back();
            }
        }
        if (!session) {
            session = std::make_unique<ConnectionSession>();
            session->rx_buffer.reserve(4096);
        }
        session->reset(sock);

        std::weak_ptr<SessionPool> weak_pool(shared_from_this());
        auto recycler = [weak_pool](ConnectionSession* raw) noexcept {
            std::unique_ptr<ConnectionSession> owned(raw);
            if (auto pool = weak_pool.lock()) {
                pool->release(std::move(owned));
            }
        };
        return std::shared_ptr<ConnectionSession>(session.release(), recycler);
    }

private:
    auto release(std::unique_ptr<ConnectionSession> session) noexcept -> void {
        if (!session) return;
        session->reset(invalid_socket);
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_free_list.size() < MAX_POOLED_SESSIONS) {
            m_free_list.push_back(std::move(session));
        }
    }
};

} // namespace httplib23
// <<< END MODULE: src/detail/session.hpp

// >>> BEGIN MODULE: src/detail/server.hpp
// filepath: src/detail/server.hpp
/**
 * @file server.hpp
 * @brief Cross-platform asynchronous HTTP Server (Windows IOCP / Linux epoll & io_uring / macOS kqueue).
 *        跨平台非同步 HTTP 伺服器（Windows IOCP / Linux epoll & io_uring / macOS kqueue）。
 */


namespace httplib23 {

// ============================================================================
// 9. Server Implementation (IOCP / epoll / kqueue)
// ============================================================================

class Server {
public:
    using MiddlewareFunc = std::function<bool(Request&, Response&)>;
    using ResponseMiddlewareFunc = std::function<void(const Request&, Response&)>;

private:
    NetworkContext m_net_ctx;
    std::atomic<socket_t> m_listen_socket{invalid_socket};
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_accepting{false};
    std::atomic<std::size_t> m_active_connections{0};
    std::atomic<std::size_t> m_in_flight_requests{0};
    std::size_t m_reactor_threads{0};
    ServerLimits m_limits{};
    Router m_router;
    std::vector<MiddlewareFunc> m_middlewares;
    std::vector<ResponseMiddlewareFunc> m_after_middlewares{};
    std::unordered_map<std::string, SseHandler> m_sse_handlers{};
    std::unordered_map<std::string, WebSocketCallbacks> m_ws_handlers{};
    TlsServerOptions m_tls_options{};
#if defined(HTTPLIB23_ENABLE_TLS)
    std::unique_ptr<detail::TlsServerContext> m_tls_ctx{};
#endif
    std::unique_ptr<ThreadPool> m_pool;
    std::thread m_accept_thread;
    std::thread m_watchdog_thread;
    DocOptions m_doc_options;

    std::mutex m_session_mutex;
    std::unordered_map<socket_t, std::shared_ptr<ConnectionSession>> m_sessions;
    std::shared_ptr<SessionPool> m_session_pool{std::make_shared<SessionPool>()};

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    static constexpr std::size_t ACCEPT_POOL_SIZE = 32;
    HANDLE m_iocp{INVALID_HANDLE_VALUE};
    std::vector<std::thread> m_iocp_threads{};
    std::atomic<std::size_t> m_pending_io{0};
    std::atomic<bool> m_iocp_draining{false};
    int m_listen_family{AF_INET};
    LPFN_ACCEPTEX m_fn_accept_ex{nullptr};
    LPFN_GETACCEPTEXSOCKADDRS m_fn_get_accept_ex_sockaddrs{nullptr};
    LPFN_TRANSMITFILE m_fn_transmit_file{nullptr};
    std::vector<std::unique_ptr<AcceptContext>> m_accept_pool{};
#else
    /// <summary>
    /// Shared-nothing per-core POSIX reactor owning its multiplexer, sessions, and cross-thread queues.
    /// 無共享每核心 POSIX Reactor，獨佔管理自身之多路復用器、連線表與跨執行緒派發佇列。
    /// </summary>
    struct PosixReactor {
        struct PendingAccept {
            socket_t sock{invalid_socket};
            std::string remote_ip{};
        };
        struct CrossWrite {
            std::weak_ptr<ConnectionSession> session{};
            WriteChunk chunk{};
        };

        std::size_t id{0};
        socket_t listen_fd{invalid_socket};
        bool listen_registered{false};
        std::unique_ptr<detail::IOMultiplexer> multiplexer{};
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
        std::unique_ptr<detail::IoUringProactor> uring{};
        std::unordered_map<std::uint32_t, std::shared_ptr<ConnectionSession>> uring_conns{};
        std::uint32_t next_conn_id{1u};
#endif
        std::unordered_map<socket_t, std::shared_ptr<ConnectionSession>> sessions{};
        std::mutex inbox_mutex{};
        std::vector<PendingAccept> pending_accepts{};
        std::mutex cross_write_mutex{};
        std::vector<CrossWrite> cross_writes{};
        std::atomic<std::size_t> pending_writes{0};
        std::atomic<std::size_t> pending_cross_writes{0};
        std::int64_t last_watchdog_ms{0};
        std::thread thread{};

        auto wake() noexcept -> void {
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            if (uring && uring->is_valid()) {
                uring->wake();
                return;
            }
#endif
            if (multiplexer) {
                multiplexer->wake();
            }
        }
    };

    std::vector<std::unique_ptr<PosixReactor>> m_reactors{};
    std::atomic<std::size_t> m_rr_next{0};
    bool m_using_reuseport{false};

    static auto current_posix_reactor() noexcept -> PosixReactor*& {
        thread_local PosixReactor* ptr{nullptr};
        return ptr;
    }
#endif

public:
    Server() = default;

    ~Server() {
        stop();
    }

    Server& set_doc_options(DocOptions options) noexcept {
        m_doc_options = std::move(options);
        return *this;
    }

    Server& enable_docs(const bool enable = true) noexcept {
        m_doc_options.enabled = enable;
        return *this;
    }

    Server& enable_swagger(const bool enable = true) noexcept {
        m_doc_options.enable_swagger = enable;
        return *this;
    }

    Server& enable_scalar(const bool enable = true) noexcept {
        m_doc_options.enable_scalar = enable;
        return *this;
    }

    COMPAT_NODISCARD auto get_doc_options() const noexcept -> const DocOptions& {
        return m_doc_options;
    }

    auto set_limits(const ServerLimits& limits) noexcept -> Server& {
        m_limits = limits;
        return *this;
    }

    auto set_max_connections(const std::size_t max_conns) noexcept -> Server& {
        m_limits.max_connections = max_conns;
        return *this;
    }

    COMPAT_NODISCARD auto get_limits() const noexcept -> const ServerLimits& {
        return m_limits;
    }

    /// <summary>
    /// Sets the number of per-core POSIX reactor threads (0 = auto-detect hardware concurrency).
    /// 設定 POSIX 每核心 Reactor 執行緒數量（0 代表自動偵測硬體核心數）。
    /// </summary>
    auto set_reactor_threads(const std::size_t count) noexcept -> Server& {
        m_reactor_threads = count;
        return *this;
    }

    COMPAT_NODISCARD auto get_reactor_threads() const noexcept -> std::size_t {
        return m_reactor_threads;
    }

    /// <summary>
    /// Configures server-side TLS options (requires -DHTTPLIB23_ENABLE_TLS=1).
    /// 設定伺服器端 TLS 選項（需編譯旗標 -DHTTPLIB23_ENABLE_TLS=1）。
    /// </summary>
    auto set_tls_options(TlsServerOptions opts) noexcept -> Server& {
        m_tls_options = std::move(opts);
        return *this;
    }

    /// <summary>
    /// Convenience method enabling TLS with provided options and starting the listener.
    /// 便捷啟動函式：套用 TLS 設定並啟動監聽。
    /// </summary>
    auto listen_tls(const std::string& host, const std::uint16_t port, TlsServerOptions opts) -> bool {
        opts.enabled = true;
        set_tls_options(std::move(opts));
        return listen(host, port);
    }

    FluentRoute Get(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::GET, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Post(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::POST, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Put(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::PUT, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Delete(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::DELETE, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Patch(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::PATCH, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Options(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::OPTIONS, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    FluentRoute Head(std::string path, std::string summary = "") {
        auto& entry = m_router.add_route(Method::HEAD, std::move(path), std::move(summary));
        return FluentRoute(entry.meta, entry.handler);
    }

    void Use(MiddlewareFunc mw) {
        if (!mw) {
            throw std::invalid_argument("Middleware cannot be empty");
        }
        m_middlewares.push_back(std::move(mw));
    }

    /// <summary>
    /// Registers a post-handler response middleware executed before HTTP response serialization.
    /// 註冊回應後置中介層，於路由處理完成後、回應序列化送出前執行（不影響 SSE / WebSocket）。
    /// </summary>
    auto UseAfter(ResponseMiddlewareFunc mw) -> Server& {
        if (!mw) {
            throw std::invalid_argument("Response middleware cannot be empty");
        }
        m_after_middlewares.push_back(std::move(mw));
        return *this;
    }

    /// <summary>
    /// Enables automatic gzip/zstd response compression middleware.
    /// 啟用自動 gzip/zstd 回應壓縮中介層。
    /// </summary>
    auto enable_compression(CompressionOptions opts = CompressionOptions{}) -> Server& {
        return UseAfter(make_compression_middleware(std::move(opts)));
    }

    /// <summary>
    /// Registers a Server-Sent Events (SSE) streaming endpoint executed on the worker ThreadPool.
    /// 註冊伺服器推送事件（SSE）串流端點，於背景 ThreadPool 執行以避免阻塞 IOCP 執行緒。
    /// </summary>
    auto Sse(std::string path, SseHandler handler) -> Server& {
        if (!handler) {
            throw std::invalid_argument("SSE handler cannot be empty");
        }
        m_sse_handlers[path] = std::move(handler);
        m_router.add_route(Method::GET, std::move(path), "Server-Sent Events Stream");
        return *this;
    }

    /// <summary>
    /// Registers an RFC 6455 WebSocket endpoint handling Upgrade handshake and framed messaging.
    /// 註冊 RFC 6455 WebSocket 端點，自動處理交握升級與訊框訊息派發。
    /// </summary>
    auto Ws(std::string path, WebSocketCallbacks callbacks) -> Server& {
        m_ws_handlers[path] = std::move(callbacks);
        m_router.add_route(Method::GET, std::move(path), "WebSocket Endpoint");
        return *this;
    }

    bool listen(const std::string& host, const uint16_t port) {
        if (m_tls_options.enabled) {
#if defined(HTTPLIB23_ENABLE_TLS)
            m_tls_ctx = std::make_unique<detail::TlsServerContext>();
            if (!m_tls_ctx->init(m_tls_options)) {
                m_tls_ctx.reset();
                return false;
            }
#else
            return false;
#endif
        } else {
#if defined(HTTPLIB23_ENABLE_TLS)
            m_tls_ctx.reset();
#endif
        }

        if (m_doc_options.enabled) {
            if (!m_doc_options.openapi_path.empty()) {
                const std::string title = m_doc_options.title;
                const std::string version = m_doc_options.version;
                m_router.add_route(Method::GET, m_doc_options.openapi_path, "Get OpenAPI 3.0 JSON Specification").handler = [this, title, version](const Request&, Response& res) {
                    res.set_json(OpenApiGenerator::generate_spec(m_router.get_routes(), title, version));
                };
            }

            if (m_doc_options.enable_swagger && !m_doc_options.swagger_path.empty() && !m_doc_options.openapi_path.empty()) {
                const std::string openapi_url = m_doc_options.openapi_path;
                const std::string title = m_doc_options.title + " - Swagger UI";
                m_router.add_route(Method::GET, m_doc_options.swagger_path, "Interactive Swagger API Documentation").handler = [openapi_url, title](const Request&, Response& res) {
                    res.set_content(SwaggerDocGenerator::generate_html(openapi_url, title), "text/html; charset=utf-8");
                };
            }

            if (m_doc_options.enable_scalar && !m_doc_options.scalar_path.empty() && !m_doc_options.openapi_path.empty()) {
                const std::string openapi_url = m_doc_options.openapi_path;
                const std::string title = m_doc_options.title + " - Scalar UI";
                m_router.add_route(Method::GET, m_doc_options.scalar_path, "Interactive Scalar API Documentation").handler = [openapi_url, title](const Request&, Response& res) {
                    res.set_content(ScalarDocGenerator::generate_html(openapi_url, title), "text/html; charset=utf-8");
                };
            }
        }

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        m_iocp = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
        if (m_iocp == NULL) return false;

        // Resolve bind address supporting IPv4, IPv6, Dual-Stack ("::" with IPV6_V6ONLY=0), and hostnames.
        // 解析監聽位址，支援 IPv4、IPv6、雙棧（"::" 搭配 IPV6_V6ONLY=0）與主機名稱。
        sockaddr_storage bind_addr{};
        int bind_addr_len = 0;
        int bind_family = AF_INET;
        std::string clean_host = host;
        if (clean_host.size() >= 2 && clean_host.front() == '[' && clean_host.back() == ']') {
            clean_host = clean_host.substr(1, clean_host.size() - 2);
        }

        sockaddr_in addr4{};
        sockaddr_in6 addr6{};
        if (::inet_pton(AF_INET, clean_host.c_str(), &addr4.sin_addr) == 1) {
            addr4.sin_family = AF_INET;
            addr4.sin_port = htons(port);
            std::memcpy(&bind_addr, &addr4, sizeof(addr4));
            bind_addr_len = static_cast<int>(sizeof(addr4));
            bind_family = AF_INET;
        } else if (::inet_pton(AF_INET6, clean_host.c_str(), &addr6.sin6_addr) == 1) {
            addr6.sin6_family = AF_INET6;
            addr6.sin6_port = htons(port);
            std::memcpy(&bind_addr, &addr6, sizeof(addr6));
            bind_addr_len = static_cast<int>(sizeof(addr6));
            bind_family = AF_INET6;
        } else {
            addrinfo hints{}, *res = nullptr;
            hints.ai_family = AF_UNSPEC;
            hints.ai_socktype = SOCK_STREAM;
            hints.ai_protocol = IPPROTO_TCP;
            hints.ai_flags = AI_PASSIVE;
            const std::string port_str = std::to_string(port);
            if (::getaddrinfo(clean_host.empty() ? nullptr : clean_host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
                CloseHandle(m_iocp);
                m_iocp = INVALID_HANDLE_VALUE;
                return false;
            }
            std::memcpy(&bind_addr, res->ai_addr, res->ai_addrlen);
            bind_addr_len = static_cast<int>(res->ai_addrlen);
            bind_family = res->ai_family;
            ::freeaddrinfo(res);
        }

        const socket_t listen_fd = WSASocketW(bind_family, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
        if (listen_fd == invalid_socket) {
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }
        m_listen_socket.store(listen_fd, std::memory_order_release);

        BOOL reuse = TRUE;
        setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
        if (bind_family == AF_INET6 && clean_host == "::") {
            DWORD v6only = 0;
            ::setsockopt(listen_fd, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&v6only), sizeof(v6only));
        }

        if (bind(listen_fd, reinterpret_cast<sockaddr*>(&bind_addr), bind_addr_len) == socket_error_val) {
            close_socket(listen_fd);
            m_listen_socket.store(invalid_socket, std::memory_order_release);
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }

        if (::listen(listen_fd, SOMAXCONN) == socket_error_val) {
            close_socket(listen_fd);
            m_listen_socket.store(invalid_socket, std::memory_order_release);
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }

        m_running = true;
        m_accepting.store(true, std::memory_order_release);
        m_iocp_draining.store(false, std::memory_order_release);
        m_pending_io.store(0, std::memory_order_release);
        m_listen_family = bind_family;
        m_pool = std::make_unique<ThreadPool>();

        if (!load_accept_extensions()) {
            m_running = false;
            close_socket(listen_fd);
            m_listen_socket.store(invalid_socket, std::memory_order_release);
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }
        if (CreateIoCompletionPort(reinterpret_cast<HANDLE>(listen_fd), m_iocp, static_cast<ULONG_PTR>(listen_fd), 0) == NULL) {
            m_running = false;
            close_socket(listen_fd);
            m_listen_socket.store(invalid_socket, std::memory_order_release);
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
            return false;
        }

        const size_t thread_count = std::max<size_t>(2, std::thread::hardware_concurrency());
        for (size_t i = 0; i < thread_count; ++i) {
            m_iocp_threads.emplace_back([this]() { iocp_worker_loop(); });
        }

        // Pre-post AcceptEx pool to eliminate dedicated blocking accept thread.
        // 預先投遞 AcceptEx 連線池以消除阻塞式 accept 執行緒。
        m_accept_pool.clear();
        m_accept_pool.reserve(ACCEPT_POOL_SIZE);
        for (std::size_t i = 0; i < ACCEPT_POOL_SIZE; ++i) {
            auto ctx = std::make_unique<AcceptContext>();
            post_accept(ctx.get());
            m_accept_pool.push_back(std::move(ctx));
        }

        m_watchdog_thread = std::thread([this]() { timeout_watchdog_loop(); });
        return true;
#else
        // Resolve bind address supporting IPv4, IPv6, Dual-Stack ("::" with IPV6_V6ONLY=0), and hostnames.
        // 解析監聽位址，支援 IPv4、IPv6、雙棧（"::" 搭配 IPV6_V6ONLY=0）與主機名稱。
        sockaddr_storage bind_addr{};
        socklen_t bind_addr_len = 0;
        int bind_family = AF_INET;
        std::string clean_host = host;
        if (clean_host.size() >= 2 && clean_host.front() == '[' && clean_host.back() == ']') {
            clean_host = clean_host.substr(1, clean_host.size() - 2);
        }

        sockaddr_in addr4{};
        sockaddr_in6 addr6{};
        if (::inet_pton(AF_INET, clean_host.c_str(), &addr4.sin_addr) == 1) {
            addr4.sin_family = AF_INET;
            addr4.sin_port = htons(port);
            std::memcpy(&bind_addr, &addr4, sizeof(addr4));
            bind_addr_len = static_cast<socklen_t>(sizeof(addr4));
            bind_family = AF_INET;
        } else if (::inet_pton(AF_INET6, clean_host.c_str(), &addr6.sin6_addr) == 1) {
            addr6.sin6_family = AF_INET6;
            addr6.sin6_port = htons(port);
            std::memcpy(&bind_addr, &addr6, sizeof(addr6));
            bind_addr_len = static_cast<socklen_t>(sizeof(addr6));
            bind_family = AF_INET6;
        } else {
            addrinfo hints{}, *res = nullptr;
            hints.ai_family = AF_UNSPEC;
            hints.ai_socktype = SOCK_STREAM;
            hints.ai_protocol = IPPROTO_TCP;
            hints.ai_flags = AI_PASSIVE;
            const std::string port_str = std::to_string(port);
            if (::getaddrinfo(clean_host.empty() ? nullptr : clean_host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
                return false;
            }
            std::memcpy(&bind_addr, res->ai_addr, res->ai_addrlen);
            bind_addr_len = static_cast<socklen_t>(res->ai_addrlen);
            bind_family = res->ai_family;
            ::freeaddrinfo(res);
        }

        const std::size_t num_reactors = (m_reactor_threads == 0)
            ? std::max<std::size_t>(1, std::min<std::size_t>(64, static_cast<std::size_t>(std::thread::hardware_concurrency())))
            : m_reactor_threads;

        m_reactors.clear();
        m_reactors.reserve(num_reactors);
        m_using_reuseport = false;
        m_rr_next.store(0, std::memory_order_relaxed);

        // Try shared-nothing SO_REUSEPORT (one listen socket per reactor) when port > 0.
        // 當 port > 0 且支援 SO_REUSEPORT 時，嘗試為每個 Reactor 各自綁定獨立監聽 Socket。
        std::vector<socket_t> listen_fds;
#if defined(SO_REUSEPORT)
        if (port > 0 && num_reactors > 1) {
            bool all_ok = true;
            listen_fds.reserve(num_reactors);
            for (std::size_t i = 0; i < num_reactors; ++i) {
                const socket_t fd = create_posix_listen_socket(bind_addr, bind_addr_len, bind_family, clean_host, true);
                if (fd == invalid_socket) {
                    all_ok = false;
                    break;
                }
                listen_fds.push_back(fd);
            }
            if (all_ok) {
                m_using_reuseport = true;
            } else {
                for (const socket_t fd : listen_fds) {
                    close_socket(fd);
                }
                listen_fds.clear();
            }
        }
#endif

        if (listen_fds.empty()) {
            const socket_t single_fd = create_posix_listen_socket(bind_addr, bind_addr_len, bind_family, clean_host, false);
            if (single_fd == invalid_socket) {
                return false;
            }
            listen_fds.push_back(single_fd);
        }

        for (std::size_t i = 0; i < num_reactors; ++i) {
            auto r = std::make_unique<PosixReactor>();
            r->id = i;
            bool using_uring_proactor = false;
#if defined(HTTPLIB23_PLATFORM_LINUX)
#if HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            r->uring = std::make_unique<detail::IoUringProactor>();
            if (r->uring && r->uring->is_valid()) {
                using_uring_proactor = true;
            } else {
                r->uring.reset();
                r->multiplexer = std::make_unique<detail::EpollMultiplexer>();
            }
#else
            r->multiplexer = std::make_unique<detail::EpollMultiplexer>();
#endif
#elif defined(HTTPLIB23_PLATFORM_MACOS)
            r->multiplexer = std::make_unique<detail::KqueueMultiplexer>();
#endif
            if (!using_uring_proactor && !r->multiplexer) {
                for (const socket_t fd : listen_fds) close_socket(fd);
                for (auto& existing : m_reactors) {
                    if (existing->listen_fd != invalid_socket) close_socket(existing->listen_fd);
                }
                m_reactors.clear();
                return false;
            }
            if (i < listen_fds.size()) {
                r->listen_fd = listen_fds[i];
                if (!using_uring_proactor && !r->multiplexer->add_socket(r->listen_fd)) {
                    for (std::size_t j = i; j < listen_fds.size(); ++j) close_socket(listen_fds[j]);
                    for (auto& existing : m_reactors) {
                        if (existing->listen_fd != invalid_socket) close_socket(existing->listen_fd);
                    }
                    m_reactors.clear();
                    return false;
                }
                r->listen_registered = true;
            }
            m_reactors.push_back(std::move(r));
        }

        m_listen_socket.store(m_reactors[0]->listen_fd, std::memory_order_release);
        m_running.store(true, std::memory_order_release);
        m_accepting.store(true, std::memory_order_release);
        m_pool = std::make_unique<ThreadPool>();

        for (std::size_t i = 0; i < m_reactors.size(); ++i) {
            PosixReactor* r_ptr = m_reactors[i].get();
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            if (r_ptr->uring && r_ptr->uring->is_valid()) {
                r_ptr->thread = std::thread([this, r_ptr]() { posix_uring_reactor_loop(*r_ptr); });
                continue;
            }
#endif
            r_ptr->thread = std::thread([this, r_ptr]() { posix_reactor_loop(*r_ptr); });
        }
        return true;
#endif
    }

    /// <summary>
    /// Gracefully stops accepting new connections, waits up to drain_timeout for in-flight
    /// requests to complete, then closes remaining sockets and joins worker threads.
    /// 優雅停止：先停止接受新連線並於 drain_timeout 內等待進行中請求完成，再關閉連線與執行緒。
    /// </summary>
    auto stop(const std::chrono::milliseconds drain_timeout = std::chrono::milliseconds(5000)) noexcept -> void {
        if (!m_running.load(std::memory_order_acquire)) return;

        // Phase 1: stop accepting new connections while workers finish in-flight requests.
        // 階段 1：停止接受新連線，讓工作執行緒繼續完成進行中的請求與回應。
        m_accepting.store(false, std::memory_order_release);
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        const socket_t listen_fd = m_listen_socket.exchange(invalid_socket, std::memory_order_acq_rel);
        if (listen_fd != invalid_socket) {
            close_socket(listen_fd);
        }
#else
        for (auto& r : m_reactors) {
            if (r) {
                r->wake();
            }
        }
#endif

        if (drain_timeout.count() > 0) {
            const auto drain_deadline = std::chrono::steady_clock::now() + drain_timeout;
            while (m_in_flight_requests.load(std::memory_order_acquire) > 0 &&
                   std::chrono::steady_clock::now() < drain_deadline) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            // Also give queued responses a brief moment to flush to the kernel socket buffer.
            const auto flush_wait = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
            while (std::chrono::steady_clock::now() < flush_wait) {
                bool any_writing = false;
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
                {
                    std::lock_guard<std::mutex> lock(m_session_mutex);
                    for (const auto& kv : m_sessions) {
                        if (kv.second && kv.second->is_writing.load(std::memory_order_acquire)) {
                            any_writing = true;
                            break;
                        }
                    }
                }
#else
                for (const auto& r : m_reactors) {
                    if (r && (r->pending_writes.load(std::memory_order_acquire) > 0 ||
                              r->pending_cross_writes.load(std::memory_order_acquire) > 0)) {
                        any_writing = true;
                        break;
                    }
                }
#endif
                if (!any_writing) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        // Phase 2: stop server loop, cancel remaining sessions, and join threads.
        // 階段 2：停止伺服器主迴圈、取消剩餘連線並回收所有執行緒。
        if (!m_running.exchange(false, std::memory_order_acq_rel)) return;

        if (m_accept_thread.joinable()) m_accept_thread.join();
        if (m_watchdog_thread.joinable()) m_watchdog_thread.join();

#if !defined(HTTPLIB23_PLATFORM_WINDOWS)
        for (auto& r : m_reactors) {
            if (r) {
                r->wake();
            }
        }
        // Stop worker pool after signaling stop so no SSE handler queues onto dead reactors.
        for (auto& r : m_reactors) {
            if (r && r->thread.joinable()) {
                r->thread.join();
            }
        }
        m_pool.reset();
        for (auto& r : m_reactors) {
            if (!r) continue;
            std::vector<socket_t> socks;
            socks.reserve(r->sessions.size());
            for (const auto& kv : r->sessions) {
                socks.push_back(kv.first);
            }
            for (const socket_t sock : socks) {
                remove_session_on_reactor(*r, sock);
            }
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            r->uring_conns.clear();
            r->uring.reset();
#endif
            {
                std::lock_guard<std::mutex> lock(r->inbox_mutex);
                for (const auto& pa : r->pending_accepts) {
                    close_socket(pa.sock);
                }
                r->pending_accepts.clear();
            }
            {
                std::lock_guard<std::mutex> lock(r->cross_write_mutex);
                for (auto& cw : r->cross_writes) {
                    cw.chunk.close_file_handle();
                }
                r->cross_writes.clear();
                r->pending_cross_writes.store(0, std::memory_order_relaxed);
            }
            if (r->listen_fd != invalid_socket) {
                close_socket(r->listen_fd);
                r->listen_fd = invalid_socket;
            }
            r->multiplexer.reset();
        }
        m_listen_socket.store(invalid_socket, std::memory_order_release);
        m_reactors.clear();
        m_active_connections.store(0, std::memory_order_release);
#if defined(HTTPLIB23_ENABLE_TLS)
        m_tls_ctx.reset();
#endif
        return;
#endif

        // Cancel & close all active client sessions before waking IOCP workers.
        // 在喚醒結束 IOCP 工作執行緒之前，先取消並關閉所有活躍連線。
        std::vector<socket_t> active_sockets;
        {
            std::lock_guard<std::mutex> lock(m_session_mutex);
            active_sockets.reserve(m_sessions.size());
            for (const auto& pair : m_sessions) {
                active_sockets.push_back(pair.first);
            }
        }
        for (const socket_t sock : active_sockets) {
            remove_session(sock);
        }

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        // Wait briefly for cancelled overlapped completions to release session refs.
        // 短暫等待已取消的 Overlapped 完成通知，確保 Session 參考計數完全釋放。
        const auto wait_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (m_pending_io.load(std::memory_order_acquire) > 0 &&
               std::chrono::steady_clock::now() < wait_deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        m_iocp_draining.store(true, std::memory_order_release);
        if (m_iocp != INVALID_HANDLE_VALUE) {
            for (std::size_t i = 0; i < m_iocp_threads.size(); ++i) {
                PostQueuedCompletionStatus(m_iocp, 0, 0, NULL);
            }
        }
        for (auto& th : m_iocp_threads) {
            if (th.joinable()) th.join();
        }
        m_iocp_threads.clear();

        // Free AcceptEx contexts only after all IOCP workers have exited.
        // 待所有 IOCP 工作執行緒結束後才釋放 AcceptEx 上下文。
        for (auto& ctx : m_accept_pool) {
            if (ctx && ctx->accept_socket != invalid_socket) {
                close_socket(ctx->accept_socket);
                ctx->accept_socket = invalid_socket;
            }
        }
        m_accept_pool.clear();

        if (m_iocp != INVALID_HANDLE_VALUE) {
            CloseHandle(m_iocp);
            m_iocp = INVALID_HANDLE_VALUE;
        }
        m_pool.reset();
#if defined(HTTPLIB23_ENABLE_TLS)
        m_tls_ctx.reset();
#endif
#endif
    }

private:
    static auto format_sockaddr_ip(const sockaddr* addr) -> std::string {
        if (!addr) return "";
        char ip_buf[INET6_ADDRSTRLEN]{};
        if (addr->sa_family == AF_INET) {
            const auto* s4 = reinterpret_cast<const sockaddr_in*>(addr);
            if (::inet_ntop(AF_INET, &s4->sin_addr, ip_buf, sizeof(ip_buf))) {
                return std::string(ip_buf);
            }
        } else if (addr->sa_family == AF_INET6) {
            const auto* s6 = reinterpret_cast<const sockaddr_in6*>(addr);
            if (::inet_ntop(AF_INET6, &s6->sin6_addr, ip_buf, sizeof(ip_buf))) {
                return std::string(ip_buf);
            }
        }
        return "";
    }

#if !defined(HTTPLIB23_PLATFORM_WINDOWS)
    static auto create_posix_listen_socket(
        const sockaddr_storage& bind_addr,
        const socklen_t bind_addr_len,
        const int bind_family,
        const std::string& clean_host,
        const bool enable_reuseport
    ) noexcept -> socket_t {
        const socket_t fd = ::socket(bind_family, SOCK_STREAM, IPPROTO_TCP);
        if (fd == invalid_socket) return invalid_socket;

        int reuse = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#if defined(SO_REUSEPORT)
        if (enable_reuseport) {
            int reuseport = 1;
            if (::setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, reinterpret_cast<const char*>(&reuseport), sizeof(reuseport)) != 0) {
                close_socket(fd);
                return invalid_socket;
            }
        }
#else
        (void)enable_reuseport;
#endif
        if (bind_family == AF_INET6 && clean_host == "::") {
            int v6only = 0;
            ::setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&v6only), sizeof(v6only));
        }
        set_nonblocking(fd);

        if (::bind(fd, reinterpret_cast<const sockaddr*>(&bind_addr), bind_addr_len) == socket_error_val) {
            close_socket(fd);
            return invalid_socket;
        }

        if (::listen(fd, SOMAXCONN) == socket_error_val) {
            close_socket(fd);
            return invalid_socket;
        }
        return fd;
    }

    static auto set_session_writing(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session, const bool writing) noexcept -> void {
        const bool prev = session->is_writing.exchange(writing, std::memory_order_acq_rel);
        if (!prev && writing) {
            reactor.pending_writes.fetch_add(1, std::memory_order_acq_rel);
        } else if (prev && !writing) {
            reactor.pending_writes.fetch_sub(1, std::memory_order_acq_rel);
        }
    }

    static auto clear_posix_write_queue(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        for (auto& ch : session->write_queue) {
            ch.close_file_handle();
        }
        session->write_queue.clear();
        session->write_in_progress = false;
        set_session_writing(reactor, session, false);
    }

    static auto advance_posix_chunk(WriteChunk& front, std::size_t remaining) noexcept -> void {
        if (front.header_offset < front.header.size()) {
            const std::size_t h_rem = front.header.size() - front.header_offset;
            const std::size_t consumed = (remaining < h_rem) ? remaining : h_rem;
            front.header_offset += consumed;
            remaining -= consumed;
        }
        if (remaining > 0 && front.body_offset < front.body.size()) {
            const std::size_t b_rem = front.body.size() - front.body_offset;
            const std::size_t consumed = (remaining < b_rem) ? remaining : b_rem;
            front.body_offset += consumed;
        }
    }

    static auto write_503_nonblocking(const socket_t client_sock) noexcept -> void {
        static constexpr char RESP_503[] =
            "HTTP/1.1 503 Service Unavailable\r\n"
            "Content-Type: text/plain\r\n"
            "Content-Length: 19\r\n"
            "Connection: close\r\n\r\n"
            "Service Unavailable";
#if defined(HTTPLIB23_PLATFORM_LINUX)
        const ssize_t rc = ::send(client_sock, RESP_503, sizeof(RESP_503) - 1, MSG_NOSIGNAL);
#else
        const ssize_t rc = ::send(client_sock, RESP_503, sizeof(RESP_503) - 1, 0);
#endif
        (void)rc;
        ::shutdown(client_sock, SHUT_WR);
        close_socket(client_sock);
    }

    static auto set_posix_write_interest(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session, const bool enable) noexcept -> void {
        if (!session || !reactor.multiplexer || session->closed.load(std::memory_order_acquire)) return;
        if (session->write_interest != enable) {
            session->write_interest = enable;
            (void)reactor.multiplexer->set_write_interest(session->socket, enable);
        }
    }

    auto remove_session_on_reactor(PosixReactor& reactor, const socket_t sock) noexcept -> void {
        const auto it = reactor.sessions.find(sock);
        if (it == reactor.sessions.end()) return;
        std::shared_ptr<ConnectionSession> session = std::move(it->second);
        reactor.sessions.erase(it);
        if (m_active_connections.load(std::memory_order_acquire) > 0) {
            m_active_connections.fetch_sub(1, std::memory_order_acq_rel);
        }
        if (!session) return;
        std::lock_guard<std::mutex> wlock(session->write_mutex);
        if (session->closed.exchange(true, std::memory_order_acq_rel)) return;
        clear_posix_write_queue(reactor, session);
        if (reactor.multiplexer) {
            reactor.multiplexer->remove_socket(sock);
        }
        close_socket(sock);
    }

    /// <summary>
    /// Drives the POSIX per-session async write queue using non-blocking writev() and zero-copy sendfile().
    /// 使用非阻塞 writev() 與零拷貝 sendfile() 推進 POSIX 每連線非同步寫入佇列。
    /// </summary>
    auto drive_posix_writes(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!session || session->closed.load(std::memory_order_acquire)) return;

        bool need_close = false;
        bool write_error = false;
        {
            std::lock_guard<std::mutex> lock(session->write_mutex);
            if (session->closed.load(std::memory_order_acquire)) return;

            while (!session->write_queue.empty()) {
                WriteChunk& front = session->write_queue.front();

                if (front.is_file) {
                    while (front.header_offset < front.header.size()) {
                        const char* ptr = front.header.data() + front.header_offset;
                        const std::size_t rem = front.header.size() - front.header_offset;
#if defined(HTTPLIB23_PLATFORM_LINUX)
                        const ssize_t n = ::send(session->socket, ptr, rem, MSG_NOSIGNAL);
#else
                        const ssize_t n = ::send(session->socket, ptr, rem, 0);
#endif
                        if (n > 0) {
                            front.header_offset += static_cast<std::size_t>(n);
                            session->touch();
                        } else if (n < 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                session->write_in_progress = true;
                                set_session_writing(reactor, session, true);
                                set_posix_write_interest(reactor, session, true);
                                return;
                            }
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        } else {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
                    }
                    if (write_error) break;

                    if (front.file_fd < 0) {
                        front.file_fd = ::open(front.file_path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                        if (front.file_fd < 0) {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
                    }

                    bool would_block = false;
                    while (front.file_remaining > 0) {
                        static constexpr std::uint64_t MAX_SENDFILE_SLICE = 16ULL * 1024ULL * 1024ULL;
                        const std::uint64_t slice = (front.file_remaining > MAX_SENDFILE_SLICE) ? MAX_SENDFILE_SLICE : front.file_remaining;
#if defined(HTTPLIB23_PLATFORM_LINUX)
                        off_t off = static_cast<off_t>(front.file_offset);
                        const ssize_t sent = ::sendfile(session->socket, front.file_fd, &off, static_cast<std::size_t>(slice));
                        if (sent > 0) {
                            front.file_offset += static_cast<std::uint64_t>(sent);
                            front.file_remaining -= static_cast<std::uint64_t>(sent);
                            session->touch();
                        } else if (sent < 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                would_block = true;
                                break;
                            }
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        } else {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
#elif defined(HTTPLIB23_PLATFORM_MACOS)
                        off_t len = static_cast<off_t>(slice);
                        const int rc = ::sendfile(front.file_fd, session->socket, static_cast<off_t>(front.file_offset), &len, nullptr, 0);
                        if (len > 0) {
                            front.file_offset += static_cast<std::uint64_t>(len);
                            front.file_remaining -= static_cast<std::uint64_t>(len);
                            session->touch();
                        }
                        if (rc != 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                would_block = true;
                                break;
                            }
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        } else if (len == 0) {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
#else
                        clear_posix_write_queue(reactor, session);
                        write_error = true;
                        break;
#endif
                    }
                    if (write_error) break;
                    if (would_block) {
                        session->write_in_progress = true;
                        set_session_writing(reactor, session, true);
                        set_posix_write_interest(reactor, session, true);
                        return;
                    }
                } else {
                    struct iovec iov[2]{};
                    int iov_cnt = 0;
                    if (front.header_offset < front.header.size()) {
                        iov[iov_cnt].iov_base = const_cast<char*>(front.header.data() + front.header_offset);
                        iov[iov_cnt].iov_len = front.header.size() - front.header_offset;
                        ++iov_cnt;
                    }
                    if (front.body_offset < front.body.size()) {
                        iov[iov_cnt].iov_base = const_cast<char*>(front.body.data() + front.body_offset);
                        iov[iov_cnt].iov_len = front.body.size() - front.body_offset;
                        ++iov_cnt;
                    }
                    if (iov_cnt > 0) {
                        const ssize_t n = ::writev(session->socket, iov, iov_cnt);
                        if (n > 0) {
                            advance_posix_chunk(front, static_cast<std::size_t>(n));
                            session->touch();
                            if (!front.is_complete()) {
                                continue;
                            }
                        } else if (n < 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                session->write_in_progress = true;
                                set_session_writing(reactor, session, true);
                                set_posix_write_interest(reactor, session, true);
                                return;
                            }
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        } else {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                            break;
                        }
                    }
                }

                if (front.is_complete()) {
                    front.close_file_handle();
                    const bool close_after = front.close_after;
                    session->write_queue.pop_front();
                    if (close_after) {
                        clear_posix_write_queue(reactor, session);
                        set_posix_write_interest(reactor, session, false);
                        need_close = true;
                        break;
                    }
                }
            }

            if (!need_close && !write_error) {
                session->write_in_progress = false;
                set_session_writing(reactor, session, false);
                set_posix_write_interest(reactor, session, false);
            }
        }

        if (need_close) {
            ::shutdown(session->socket, SHUT_WR);
            remove_session_on_reactor(reactor, session->socket);
        } else if (write_error) {
            remove_session_on_reactor(reactor, session->socket);
        }
    }

    auto enqueue_write_posix(const std::shared_ptr<ConnectionSession>& session, WriteChunk chunk) noexcept -> bool {
        if (!session || session->closed.load(std::memory_order_acquire)) return false;
        const std::size_t target_id = session->reactor_id;
        if (target_id >= m_reactors.size() || !m_reactors[target_id]) return false;

        PosixReactor& reactor = *m_reactors[target_id];
        if (current_posix_reactor() == &reactor) {
            {
                std::lock_guard<std::mutex> lock(session->write_mutex);
                if (session->closed.load(std::memory_order_acquire)) return false;
                session->write_queue.push_back(std::move(chunk));
                session->write_in_progress = true;
                set_session_writing(reactor, session, true);
            }
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            if (reactor.uring && reactor.uring->is_valid()) {
                drive_uring_writes(reactor, session);
                return true;
            }
#endif
            drive_posix_writes(reactor, session);
            return true;
        }

        if (!m_running.load(std::memory_order_acquire)) return false;
        {
            std::lock_guard<std::mutex> lock(reactor.cross_write_mutex);
            typename PosixReactor::CrossWrite cw{};
            cw.session = session;
            cw.chunk = std::move(chunk);
            reactor.cross_writes.push_back(std::move(cw));
            reactor.pending_cross_writes.fetch_add(1, std::memory_order_acq_rel);
        }
        reactor.wake();
        return true;
    }

    auto register_client_on_reactor(PosixReactor& reactor, const socket_t client_sock, std::string remote_ip) noexcept -> void {
        if (m_limits.max_connections > 0 &&
            m_active_connections.load(std::memory_order_acquire) >= m_limits.max_connections) {
            write_503_nonblocking(client_sock);
            return;
        }

        auto session = m_session_pool->acquire(client_sock);
        session->reactor_id = reactor.id;
        session->remote_ip = std::move(remote_ip);
#if defined(HTTPLIB23_ENABLE_TLS)
        if (m_tls_ctx) {
            session->tls = m_tls_ctx->create_session();
            if (!session->tls) {
                close_socket(client_sock);
                return;
            }
        }
#endif
        reactor.sessions[client_sock] = session;
        m_active_connections.fetch_add(1, std::memory_order_acq_rel);

#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
        if (reactor.uring && reactor.uring->is_valid()) {
            const std::uint32_t cid = reactor.next_conn_id++;
            if (reactor.next_conn_id == 0u) reactor.next_conn_id = 1u;
            session->uring_conn_id = cid;
            reactor.uring_conns[cid] = session;
            submit_uring_recv(reactor, session);
            return;
        }
#endif

        if (!reactor.multiplexer->add_socket(client_sock)) {
            remove_session_on_reactor(reactor, client_sock);
        }
    }

#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
    auto maybe_reap_uring_conn(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!session) return;
        if (session->closed.load(std::memory_order_acquire) &&
            !session->uring_recv_in_flight &&
            !session->uring_send_in_flight &&
            !session->uring_poll_sendfile) {
            clear_posix_write_queue(reactor, session);
            reactor.uring_conns.erase(session->uring_conn_id);
        }
    }

    auto close_uring_session(PosixReactor& reactor, const socket_t sock) noexcept -> void {
        const auto it = reactor.sessions.find(sock);
        if (it == reactor.sessions.end()) return;
        std::shared_ptr<ConnectionSession> session = std::move(it->second);
        reactor.sessions.erase(it);
        if (m_active_connections.load(std::memory_order_acquire) > 0) {
            m_active_connections.fetch_sub(1, std::memory_order_acq_rel);
        }
        if (!session) return;
        if (session->closed.exchange(true, std::memory_order_acq_rel)) return;
        set_session_writing(reactor, session, false);
        close_socket(sock);
        if (!session->uring_send_in_flight && !session->uring_poll_sendfile) {
            std::lock_guard<std::mutex> wlock(session->write_mutex);
            clear_posix_write_queue(reactor, session);
        }
        maybe_reap_uring_conn(reactor, session);
    }

    auto submit_uring_recv(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!reactor.uring || !session || session->uring_recv_in_flight ||
            session->closed.load(std::memory_order_acquire) || session->closing_after_write) {
            return;
        }
        bool ok = false;
        if (reactor.uring->buf_mode() != detail::IoUringProactor::BufMode::None) {
            ok = reactor.uring->submit_recv_pbuf(session->socket, session->uring_conn_id);
        } else {
            if (session->uring_fallback_rx.size() < detail::IoUringProactor::PBUF_SIZE) {
                session->uring_fallback_rx.resize(detail::IoUringProactor::PBUF_SIZE);
            }
            ok = reactor.uring->submit_recv_buf(
                session->socket, session->uring_conn_id,
                &session->uring_fallback_rx[0], session->uring_fallback_rx.size()
            );
        }
        if (ok) {
            session->uring_recv_in_flight = true;
        }
    }

    /// <summary>
    /// Drives async write queue using io_uring IORING_OP_SEND/WRITEV and non-blocking sendfile().
    /// 使用 io_uring IORING_OP_SEND/WRITEV 與非阻塞 sendfile() 推進非同步寫入佇列。
    /// </summary>
    auto drive_uring_writes(PosixReactor& reactor, const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        if (!reactor.uring || !session || session->closed.load(std::memory_order_acquire) ||
            session->uring_send_in_flight || session->uring_poll_sendfile) {
            return;
        }

        bool need_close = false;
        bool write_error = false;
        {
            std::lock_guard<std::mutex> lock(session->write_mutex);
            if (session->closed.load(std::memory_order_acquire)) return;

            while (!session->write_queue.empty()) {
                WriteChunk& front = session->write_queue.front();

                if (front.is_file) {
                    if (front.header_offset < front.header.size()) {
                        const char* ptr = front.header.data() + front.header_offset;
                        const std::size_t rem = front.header.size() - front.header_offset;
                        if (reactor.uring->submit_send(session->socket, session->uring_conn_id, ptr, rem)) {
                            session->uring_send_in_flight = true;
                            session->write_in_progress = true;
                            set_session_writing(reactor, session, true);
                            return;
                        }
                        write_error = true;
                        break;
                    }

                    if (front.file_fd < 0) {
                        front.file_fd = ::open(front.file_path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
                        if (front.file_fd < 0) {
                            write_error = true;
                            break;
                        }
                    }

                    bool would_block = false;
                    while (front.file_remaining > 0) {
                        static constexpr std::uint64_t MAX_SENDFILE_SLICE = 16ULL * 1024ULL * 1024ULL;
                        const std::uint64_t slice = (front.file_remaining > MAX_SENDFILE_SLICE) ? MAX_SENDFILE_SLICE : front.file_remaining;
                        off_t off = static_cast<off_t>(front.file_offset);
                        const ssize_t sent = ::sendfile(session->socket, front.file_fd, &off, static_cast<std::size_t>(slice));
                        if (sent > 0) {
                            front.file_offset += static_cast<std::uint64_t>(sent);
                            front.file_remaining -= static_cast<std::uint64_t>(sent);
                            session->touch();
                        } else if (sent < 0) {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                would_block = true;
                                break;
                            }
                            write_error = true;
                            break;
                        } else {
                            write_error = true;
                            break;
                        }
                    }
                    if (write_error) break;
                    if (would_block) {
                        if (reactor.uring->submit_poll_sendfile(session->socket, session->uring_conn_id)) {
                            session->uring_poll_sendfile = true;
                            session->write_in_progress = true;
                            set_session_writing(reactor, session, true);
                            return;
                        }
                        write_error = true;
                        break;
                    }
                } else {
                    std::uint32_t iov_cnt = 0u;
                    if (front.header_offset < front.header.size()) {
                        session->uring_iov[iov_cnt].iov_base = const_cast<char*>(front.header.data() + front.header_offset);
                        session->uring_iov[iov_cnt].iov_len = front.header.size() - front.header_offset;
                        ++iov_cnt;
                    }
                    if (front.body_offset < front.body.size()) {
                        session->uring_iov[iov_cnt].iov_base = const_cast<char*>(front.body.data() + front.body_offset);
                        session->uring_iov[iov_cnt].iov_len = front.body.size() - front.body_offset;
                        ++iov_cnt;
                    }
                    if (iov_cnt == 1u) {
                        if (reactor.uring->submit_send(
                                session->socket, session->uring_conn_id,
                                static_cast<const char*>(session->uring_iov[0].iov_base),
                                session->uring_iov[0].iov_len)) {
                            session->uring_send_in_flight = true;
                            session->write_in_progress = true;
                            set_session_writing(reactor, session, true);
                            return;
                        }
                        write_error = true;
                        break;
                    } else if (iov_cnt == 2u) {
                        if (reactor.uring->submit_writev(session->socket, session->uring_conn_id, session->uring_iov, 2u)) {
                            session->uring_send_in_flight = true;
                            session->write_in_progress = true;
                            set_session_writing(reactor, session, true);
                            return;
                        }
                        write_error = true;
                        break;
                    }
                }

                if (front.is_complete()) {
                    front.close_file_handle();
                    const bool close_after = front.close_after;
                    session->write_queue.pop_front();
                    if (close_after) {
                        clear_posix_write_queue(reactor, session);
                        need_close = true;
                        break;
                    }
                }
            }

            if (!need_close && !write_error) {
                session->write_in_progress = false;
                set_session_writing(reactor, session, false);
            }
        }

        if (need_close) {
            ::shutdown(session->socket, SHUT_WR);
            close_uring_session(reactor, session->socket);
        } else if (write_error) {
            close_uring_session(reactor, session->socket);
        }
    }
#endif
#endif

    auto send_wire_bytes(const std::shared_ptr<ConnectionSession>& session, std::string bytes, const bool close_after = false) noexcept -> bool {
        if (!session || session->closed.load(std::memory_order_acquire)) return false;
        session->touch();
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        WriteChunk chunk;
        chunk.header = std::move(bytes);
        chunk.close_after = close_after;
        enqueue_write(session, std::move(chunk));
        return true;
#else
        WriteChunk chunk;
        chunk.header = std::move(bytes);
        chunk.close_after = close_after;
        return enqueue_write_posix(session, std::move(chunk));
#endif
    }

    auto send_raw_bytes(const std::shared_ptr<ConnectionSession>& session, std::string bytes, const bool close_after = false) noexcept -> bool {
        if (!session || session->closed.load(std::memory_order_acquire)) return false;
#if defined(HTTPLIB23_ENABLE_TLS)
        if (session->tls) {
            std::string encrypted;
            if (!bytes.empty()) {
                if (!session->tls->encrypt(bytes.data(), bytes.size(), encrypted)) {
                    return false;
                }
            }
            return send_wire_bytes(session, std::move(encrypted), close_after);
        }
#endif
        return send_wire_bytes(session, std::move(bytes), close_after);
    }

    auto process_socket_bytes(const std::shared_ptr<ConnectionSession>& session, const char* data, const std::size_t len) noexcept -> bool {
#if defined(HTTPLIB23_ENABLE_TLS)
        if (session->tls) {
            std::string to_wire;
            std::string plaintext;
            const bool tls_ok = session->tls->process_incoming(data, len, to_wire, plaintext);
            if (!to_wire.empty()) {
                (void)send_wire_bytes(session, std::move(to_wire), false);
            }
            if (!tls_ok) {
                return false;
            }
            if (!plaintext.empty()) {
                return process_read_bytes(session, plaintext.data(), plaintext.size());
            }
            return true;
        }
#endif
        return process_read_bytes(session, data, len);
    }

    auto process_ws_bytes(const std::shared_ptr<ConnectionSession>& session, const char* data, const std::size_t len) noexcept -> bool {
        session->touch();
        session->ws_decoder.append(string_view(data, len));

        while (!session->closed.load(std::memory_order_acquire)) {
            WsFrame frame{};
            const auto res = session->ws_decoder.next_frame(frame, m_limits.max_body_size);
            if (res == WsFrameDecoder::Result::NeedMore) {
                return true;
            }
            if (res == WsFrameDecoder::Result::PayloadTooLarge) {
                if (session->ws_session) {
                    if (session->ws_callbacks.on_error) {
                        session->ws_callbacks.on_error(*session->ws_session, "WebSocket payload too large");
                    }
                    session->ws_session->close(1009u, "Message too big");
                }
                return false;
            }
            if (res == WsFrameDecoder::Result::ProtocolError) {
                if (session->ws_session) {
                    if (session->ws_callbacks.on_error) {
                        session->ws_callbacks.on_error(*session->ws_session, "WebSocket protocol error");
                    }
                    session->ws_session->close(1002u, "Protocol error");
                }
                return false;
            }

            if (!session->ws_session) return false;
            if (frame.opcode == WsOpcode::Text || frame.opcode == WsOpcode::Binary) {
                if (session->ws_callbacks.on_message) {
                    try {
                        session->ws_callbacks.on_message(
                            *session->ws_session,
                            string_view(frame.payload),
                            frame.opcode == WsOpcode::Binary
                        );
                    } catch (const std::exception& ex) {
                        if (session->ws_callbacks.on_error) {
                            session->ws_callbacks.on_error(*session->ws_session, ex.what());
                        }
                    } catch (...) {
                    }
                }
            } else if (frame.opcode == WsOpcode::Ping) {
                session->ws_session->send_pong(string_view(frame.payload));
            } else if (frame.opcode == WsOpcode::Close) {
                std::uint16_t code = 1000u;
                string_view reason;
                if (frame.payload.size() >= 2u) {
                    code = static_cast<std::uint16_t>(
                        (static_cast<std::uint16_t>(static_cast<std::uint8_t>(frame.payload[0])) << 8u) |
                        static_cast<std::uint16_t>(static_cast<std::uint8_t>(frame.payload[1]))
                    );
                    if (frame.payload.size() > 2u) {
                        reason = string_view(frame.payload).substr(2u);
                    }
                }
                if (session->ws_callbacks.on_close) {
                    session->ws_callbacks.on_close(*session->ws_session, code, reason);
                }
                session->ws_session->close(code, reason);
                return false;
            }
        }
        return false;
    }

    // Iterative read processor returning true if the session should keep reading.
    // 迭代式讀取處理器；若連線應繼續讀取則回傳 true。
    auto process_read_bytes(const std::shared_ptr<ConnectionSession>& session, const char* data, const std::size_t len) noexcept -> bool {
        if (session->is_websocket) {
            return process_ws_bytes(session, data, len);
        }
        session->touch();
        session->rx_buffer.append(data, len);

        bool should_disconnect = false;
        while (true) {
            const string_view rx_sv(session->rx_buffer);

            if (!session->header_parsed) {
                const std::size_t header_end = rx_sv.find("\r\n\r\n");
                if (header_end != string_view::npos) {
                    session->header_length = header_end + 4;
                    if (session->header_length > m_limits.max_header_size) {
                        send_error_response(session, 413, "Header Size Exceeds Limit", true);
                        should_disconnect = true;
                        break;
                    }
                    const string_view header_sv = rx_sv.substr(0, header_end);
                    const auto inspect = detail::inspect_request_headers(header_sv, m_limits);
                    if (inspect.error_status != 0) {
                        send_error_response(session, inspect.error_status, inspect.error_message, true);
                        should_disconnect = true;
                        break;
                    }
                    session->header_parsed = true;
                    session->content_length = inspect.content_length;
                    session->is_chunked = inspect.is_chunked;
                    session->chunked_decoder.reset();
                    session->keep_alive = inspect.keep_alive;

                    if (inspect.expect_continue) {
                        send_raw_bytes(session, "HTTP/1.1 100 Continue\r\n\r\n", false);
                    }
                } else {
                    if (session->rx_buffer.size() > m_limits.max_header_size) {
                        send_error_response(session, 413, "Header Size Exceeds Limit", true);
                        should_disconnect = true;
                    }
                    break;
                }
            }

            if (session->header_parsed) {
                if (session->is_chunked) {
                    if (session->rx_buffer.size() < session->header_length) break;
                    const string_view chunk_input = string_view(session->rx_buffer).substr(session->header_length);
                    std::size_t consumed = 0;
                    const auto dec_res = session->chunked_decoder.feed(chunk_input, m_limits.max_body_size, consumed);
                    if (dec_res == detail::ChunkedDecoder::Result::Error) {
                        send_error_response(session, 400, "Malformed Chunked Body", true);
                        should_disconnect = true;
                        break;
                    }
                    if (dec_res == detail::ChunkedDecoder::Result::PayloadTooLarge) {
                        send_error_response(session, 413, "Payload Too Large", true);
                        should_disconnect = true;
                        break;
                    }
                    if (dec_res == detail::ChunkedDecoder::Result::NeedMore) {
                        session->rx_buffer.erase(session->header_length, consumed);
                        break;
                    }
                    // Chunked body finished! Assemble header + decoded body.
                    std::string full_request = session->rx_buffer.substr(0, session->header_length);
                    full_request.append(session->chunked_decoder.decoded_body());
                    session->rx_buffer.erase(0, session->header_length + consumed);
                    if (session->rx_buffer.empty() && session->rx_buffer.capacity() > m_limits.rx_buffer_shrink_threshold) {
                        std::string fresh;
                        fresh.reserve(4096);
                        session->rx_buffer.swap(fresh);
                    }
                    const bool keep = session->keep_alive;
                    session->header_parsed = false;
                    session->content_length = 0;
                    session->header_length = 0;
                    session->is_chunked = false;
                    session->chunked_decoder.reset();

                    handle_http_request(session, full_request, keep);
                    if (session->is_websocket) {
                        if (!session->rx_buffer.empty()) {
                            std::string leftover = std::move(session->rx_buffer);
                            session->rx_buffer.clear();
                            return process_ws_bytes(session, leftover.data(), leftover.size());
                        }
                        return true;
                    }
                    if (!keep) {
                        should_disconnect = true;
                        break;
                    }
                    continue;
                }

                const std::size_t total_expected = session->header_length + session->content_length;
                if (session->rx_buffer.size() >= total_expected) {
                    std::string full_request = session->rx_buffer.substr(0, total_expected);
                    session->rx_buffer.erase(0, total_expected);
                    // High-watermark shrink to avoid pinning huge memory after a single large request.
                    // 高水位緩衝區縮容，避免單次大請求導致連線永久佔用大量記憶體。
                    if (session->rx_buffer.empty() && session->rx_buffer.capacity() > m_limits.rx_buffer_shrink_threshold) {
                        std::string fresh;
                        fresh.reserve(4096);
                        session->rx_buffer.swap(fresh);
                    }
                    const bool keep = session->keep_alive;
                    session->header_parsed = false;
                    session->content_length = 0;
                    session->header_length = 0;

                    handle_http_request(session, full_request, keep);
                    if (session->is_websocket) {
                        if (!session->rx_buffer.empty()) {
                            std::string leftover = std::move(session->rx_buffer);
                            session->rx_buffer.clear();
                            return process_ws_bytes(session, leftover.data(), leftover.size());
                        }
                        return true;
                    }
                    if (!keep) {
                        should_disconnect = true;
                        break;
                    }
                } else {
                    break;
                }
            }
        }
        return !should_disconnect;
    }

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    auto load_accept_extensions() noexcept -> bool {
        const socket_t listen_fd = m_listen_socket.load(std::memory_order_acquire);
        if (listen_fd == invalid_socket) return false;
        GUID accept_ex_guid = WSAID_ACCEPTEX;
        DWORD bytes = 0;
        if (::WSAIoctl(listen_fd, SIO_GET_EXTENSION_FUNCTION_POINTER,
                       &accept_ex_guid, sizeof(accept_ex_guid),
                       &m_fn_accept_ex, sizeof(m_fn_accept_ex),
                       &bytes, NULL, NULL) == SOCKET_ERROR || !m_fn_accept_ex) {
            return false;
        }
        GUID addrs_guid = WSAID_GETACCEPTEXSOCKADDRS;
        if (::WSAIoctl(listen_fd, SIO_GET_EXTENSION_FUNCTION_POINTER,
                       &addrs_guid, sizeof(addrs_guid),
                       &m_fn_get_accept_ex_sockaddrs, sizeof(m_fn_get_accept_ex_sockaddrs),
                       &bytes, NULL, NULL) == SOCKET_ERROR || !m_fn_get_accept_ex_sockaddrs) {
            return false;
        }
        GUID tf_guid = WSAID_TRANSMITFILE;
        ::WSAIoctl(listen_fd, SIO_GET_EXTENSION_FUNCTION_POINTER,
                   &tf_guid, sizeof(tf_guid),
                   &m_fn_transmit_file, sizeof(m_fn_transmit_file),
                   &bytes, NULL, NULL);
        return true;
    }

    static auto clear_write_queue_locked(const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        for (auto& ch : session->write_queue) {
            ch.close_file_handle();
        }
        session->write_queue.clear();
        session->write_in_progress = false;
        session->is_writing.store(false, std::memory_order_release);
    }

    auto post_accept(AcceptContext* ctx) noexcept -> void {
        const socket_t listen_fd = m_listen_socket.load(std::memory_order_acquire);
        if (!ctx || !m_accepting.load(std::memory_order_acquire) || listen_fd == invalid_socket) return;

        const socket_t accept_sock = ::WSASocketW(m_listen_family, SOCK_STREAM, IPPROTO_TCP, NULL, 0, WSA_FLAG_OVERLAPPED);
        if (accept_sock == invalid_socket) return;

        ZeroMemory(&ctx->ov.overlapped, sizeof(OVERLAPPED));
        ctx->ov.op_type = IOOperation::ACCEPT;
        ctx->ov.ctx = ctx;
        ctx->accept_socket = accept_sock;
        m_pending_io.fetch_add(1, std::memory_order_acq_rel);

        DWORD bytes_received = 0;
        const DWORD addr_len = static_cast<DWORD>(AcceptContext::ADDR_SLOT_SIZE);
        const BOOL ok = m_fn_accept_ex(
            listen_fd,
            accept_sock,
            ctx->addr_buf,
            0,
            addr_len,
            addr_len,
            &bytes_received,
            &ctx->ov.overlapped
        );

        if (!ok && ::WSAGetLastError() != ERROR_IO_PENDING) {
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
            close_socket(accept_sock);
            ctx->accept_socket = invalid_socket;
        }
    }

    auto handle_accept_completion(AcceptContext* ctx, const BOOL result) noexcept -> void {
        const socket_t client_socket = ctx->accept_socket;
        ctx->accept_socket = invalid_socket;

        std::string remote_ip;
        if (result && m_running.load(std::memory_order_acquire) && client_socket != invalid_socket) {
            sockaddr* local_addr = nullptr;
            sockaddr* remote_addr = nullptr;
            int local_len = 0;
            int remote_len = 0;
            const DWORD slot = static_cast<DWORD>(AcceptContext::ADDR_SLOT_SIZE);
            m_fn_get_accept_ex_sockaddrs(ctx->addr_buf, 0, slot, slot, &local_addr, &local_len, &remote_addr, &remote_len);
            remote_ip = format_sockaddr_ip(remote_addr);
        }

        // Re-post AcceptEx immediately to keep the accept pipeline full.
        // 立即重新投遞 AcceptEx 以維持高併發連線接收管線飽滿。
        if (m_accepting.load(std::memory_order_acquire)) {
            post_accept(ctx);
        }

        const socket_t listen_fd = m_listen_socket.load(std::memory_order_acquire);
        if (!result || !m_accepting.load(std::memory_order_acquire) || client_socket == invalid_socket || listen_fd == invalid_socket) {
            if (client_socket != invalid_socket) {
                close_socket(client_socket);
            }
            return;
        }

        // Update accepted socket context before any send/shutdown (required for AcceptEx sockets).
        // 在任何 send/shutdown 之前先呼叫 SO_UPDATE_ACCEPT_CONTEXT（AcceptEx 必須）。
        ::setsockopt(client_socket, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT,
                     reinterpret_cast<const char*>(&listen_fd), sizeof(listen_fd));

        // Connection limit backpressure: reject excess connections immediately with 503.
        // 連線上限背壓防護：超出 max_connections 時立即回傳 503 並關閉連線。
        if (m_limits.max_connections > 0 &&
            m_active_connections.load(std::memory_order_acquire) >= m_limits.max_connections) {
            static constexpr char RESP_503[] =
                "HTTP/1.1 503 Service Unavailable\r\n"
                "Content-Type: text/plain\r\n"
                "Content-Length: 19\r\n"
                "Connection: close\r\n\r\n"
                "Service Unavailable";
            ::send(client_socket, RESP_503, static_cast<int>(sizeof(RESP_503) - 1), 0);
            ::shutdown(client_socket, SD_SEND);
            close_socket(client_socket);
            return;
        }

        int nodelay = 1;
        ::setsockopt(client_socket, IPPROTO_TCP, TCP_NODELAY,
                     reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));

        if (CreateIoCompletionPort(reinterpret_cast<HANDLE>(client_socket), m_iocp,
                                   static_cast<ULONG_PTR>(client_socket), 0) == NULL) {
            close_socket(client_socket);
            return;
        }

        auto session = m_session_pool->acquire(client_socket);
        session->remote_ip = std::move(remote_ip);
#if defined(HTTPLIB23_ENABLE_TLS)
        if (m_tls_ctx) {
            session->tls = m_tls_ctx->create_session();
            if (!session->tls) {
                close_socket(client_socket);
                return;
            }
        }
#endif

        // Skip IOCP queue wake-up when WSARecv/WSASend completes synchronously.
        // 當 WSARecv/WSASend 同步完成時略過 IOCP 佇列喚醒以降低執行緒切換成本。
        if (::SetFileCompletionNotificationModes(
                reinterpret_cast<HANDLE>(client_socket),
                FILE_SKIP_COMPLETION_PORT_ON_SUCCESS | FILE_SKIP_SET_EVENT_ON_HANDLE) != 0) {
            session->skip_iocp_on_success = true;
        }

        session->read_io.ov.op_type = IOOperation::READ;
        session->read_io.ov.ctx = &session->read_io;
        session->read_io.op_type = IOOperation::READ;
        session->read_io.socket = client_socket;
        session->read_io.wsa_bufs[0].buf = session->read_io.buffer;
        session->read_io.wsa_bufs[0].len = static_cast<ULONG>(sizeof(session->read_io.buffer));

        session->write_io.ov.op_type = IOOperation::WRITE;
        session->write_io.ov.ctx = &session->write_io;
        session->write_io.op_type = IOOperation::WRITE;
        session->write_io.socket = client_socket;

        {
            std::lock_guard<std::mutex> lock(m_session_mutex);
            m_sessions[client_socket] = session;
            m_active_connections.fetch_add(1, std::memory_order_acq_rel);
        }

        post_read_loop(session);
    }

    // Iterative WSARecv loop handling FILE_SKIP_COMPLETION_PORT_ON_SUCCESS without recursion.
    // 迭代式 WSARecv 迴圈，無遞迴處理 FILE_SKIP_COMPLETION_PORT_ON_SUCCESS 同步完成。
    auto post_read_loop(const std::shared_ptr<ConnectionSession>& session) noexcept -> void {
        while (session && !session->closed.load(std::memory_order_acquire)) {
            ZeroMemory(&session->read_io.ov.overlapped, sizeof(OVERLAPPED));
            session->read_io.ov.op_type = IOOperation::READ;
            session->read_io.ov.ctx = &session->read_io;
            session->read_io.op_type = IOOperation::READ;
            session->read_io.socket = session->socket;
            session->read_io.wsa_bufs[0].buf = session->read_io.buffer;
            session->read_io.wsa_bufs[0].len = static_cast<ULONG>(sizeof(session->read_io.buffer));
            session->read_io.owner = session;
            m_pending_io.fetch_add(1, std::memory_order_acq_rel);

            DWORD flags = 0;
            DWORD bytes_recv = 0;
            const int rc = WSARecv(session->socket, &session->read_io.wsa_bufs[0], 1, &bytes_recv, &flags, &session->read_io.ov.overlapped, NULL);
            if (rc == SOCKET_ERROR) {
                if (WSAGetLastError() == ERROR_IO_PENDING) {
                    return; // IOCP will deliver completion.
                }
                auto release = std::move(session->read_io.owner);
                (void)release;
                m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                remove_session(session->socket);
                return;
            }

            if (!session->skip_iocp_on_success) {
                return; // IOCP will still deliver completion packet.
            }

            // Completed synchronously and skipped IOCP queue.
            auto release = std::move(session->read_io.owner);
            (void)release;
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
            if (bytes_recv == 0 || session->closed.load(std::memory_order_acquire)) {
                remove_session(session->socket);
                return;
            }
            if (!process_socket_bytes(session, session->read_io.buffer, static_cast<std::size_t>(bytes_recv))) {
                return;
            }
        }
    }

    static auto advance_write_chunk(WriteChunk& front, std::size_t remaining) noexcept -> void {
        if (front.header_offset < front.header.size()) {
            const std::size_t h_rem = front.header.size() - front.header_offset;
            const std::size_t consumed = (remaining < h_rem) ? remaining : h_rem;
            front.header_offset += consumed;
            remaining -= consumed;
        }
        if (remaining > 0 && front.body_offset < front.body.size()) {
            const std::size_t b_rem = front.body.size() - front.body_offset;
            const std::size_t consumed = (remaining < b_rem) ? remaining : b_rem;
            front.body_offset += consumed;
        }
    }

    // Iterative WSASend driver returning (need_close, write_error).
    // 迭代式 WSASend 驅動器，回傳 (need_close, write_error)。
    auto issue_write_loop_locked(const std::shared_ptr<ConnectionSession>& session, bool& out_need_close, bool& out_write_error) noexcept -> void {
        out_need_close = false;
        out_write_error = false;
        static constexpr std::size_t MAX_WSASEND_SLICE = 16u * 1024u * 1024u;

        while (true) {
            if (session->closed.load(std::memory_order_acquire) || session->write_queue.empty()) {
                session->write_in_progress = false;
                session->is_writing.store(false, std::memory_order_release);
                return;
            }

            WriteChunk& front = session->write_queue.front();

            // Zero-copy Windows TransmitFile path for static file & Range responses.
            // 靜態檔案與 Range 回應使用 Windows TransmitFile 零拷貝傳輸路徑。
            if (front.is_file && m_fn_transmit_file) {
                if (front.file_handle == INVALID_HANDLE_VALUE) {
                    front.file_handle = ::CreateFileA(
                        front.file_path.c_str(),
                        GENERIC_READ,
                        FILE_SHARE_READ,
                        NULL,
                        OPEN_EXISTING,
                        FILE_FLAG_OVERLAPPED | FILE_FLAG_SEQUENTIAL_SCAN,
                        NULL
                    );
                    if (front.file_handle == INVALID_HANDLE_VALUE) {
                        clear_write_queue_locked(session);
                        out_write_error = true;
                        return;
                    }
                }

                static constexpr std::uint64_t MAX_TF_SLICE = 16ULL * 1024ULL * 1024ULL;
                const std::uint64_t slice = (front.file_remaining > MAX_TF_SLICE) ? MAX_TF_SLICE : front.file_remaining;
                const bool send_hdr = (front.header_offset < front.header.size());

                TRANSMIT_FILE_BUFFERS* tf_buf_ptr = nullptr;
                if (send_hdr) {
                    front.tf_buffers.Head = const_cast<char*>(front.header.data() + front.header_offset);
                    front.tf_buffers.HeadLength = static_cast<DWORD>(front.header.size() - front.header_offset);
                    front.tf_buffers.Tail = nullptr;
                    front.tf_buffers.TailLength = 0;
                    tf_buf_ptr = &front.tf_buffers;
                }

                ZeroMemory(&session->write_io.ov.overlapped, sizeof(OVERLAPPED));
                session->write_io.ov.op_type = IOOperation::WRITE;
                session->write_io.ov.ctx = &session->write_io;
                session->write_io.op_type = IOOperation::WRITE;
                session->write_io.socket = session->socket;
                session->write_io.owner = session;
                session->write_io.ov.overlapped.Offset = static_cast<DWORD>(front.file_offset & 0xFFFFFFFFULL);
                session->write_io.ov.overlapped.OffsetHigh = static_cast<DWORD>((front.file_offset >> 32) & 0xFFFFFFFFULL);
                front.tf_in_flight = true;
                m_pending_io.fetch_add(1, std::memory_order_acq_rel);

                const BOOL tf_ok = m_fn_transmit_file(
                    session->socket,
                    front.file_handle,
                    static_cast<DWORD>(slice),
                    0,
                    &session->write_io.ov.overlapped,
                    tf_buf_ptr,
                    0
                );
                if (!tf_ok) {
                    if (WSAGetLastError() == ERROR_IO_PENDING) {
                        return;
                    }
                    auto release = std::move(session->write_io.owner);
                    (void)release;
                    m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                    clear_write_queue_locked(session);
                    out_write_error = true;
                    return;
                }
                if (!session->skip_iocp_on_success) {
                    return;
                }
                auto release = std::move(session->write_io.owner);
                (void)release;
                m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                front.tf_in_flight = false;
                if (send_hdr) front.header_offset = front.header.size();
                front.file_offset += slice;
                front.file_remaining -= slice;
                if (front.is_complete()) {
                    front.close_file_handle();
                    const bool close_after = front.close_after;
                    session->write_queue.pop_front();
                    if (close_after) {
                        clear_write_queue_locked(session);
                        out_need_close = true;
                        return;
                    }
                }
                continue;
            }

            DWORD buf_count = 0;

            if (front.header_offset < front.header.size()) {
                const std::size_t rem = front.header.size() - front.header_offset;
                const std::size_t len = (rem > MAX_WSASEND_SLICE) ? MAX_WSASEND_SLICE : rem;
                session->write_io.wsa_bufs[buf_count].buf = const_cast<char*>(front.header.data() + front.header_offset);
                session->write_io.wsa_bufs[buf_count].len = static_cast<ULONG>(len);
                ++buf_count;
            }

            if (front.body_offset < front.body.size() && buf_count < 2) {
                const std::size_t rem = front.body.size() - front.body_offset;
                const std::size_t len = (rem > MAX_WSASEND_SLICE) ? MAX_WSASEND_SLICE : rem;
                session->write_io.wsa_bufs[buf_count].buf = const_cast<char*>(front.body.data() + front.body_offset);
                session->write_io.wsa_bufs[buf_count].len = static_cast<ULONG>(len);
                ++buf_count;
            }

            if (buf_count == 0) {
                const bool close_after = front.close_after;
                session->write_queue.pop_front();
                if (close_after) {
                    session->write_queue.clear();
                    session->write_in_progress = false;
                    session->is_writing.store(false, std::memory_order_release);
                    out_need_close = true;
                    return;
                }
                continue;
            }

            ZeroMemory(&session->write_io.ov.overlapped, sizeof(OVERLAPPED));
            session->write_io.ov.op_type = IOOperation::WRITE;
            session->write_io.ov.ctx = &session->write_io;
            session->write_io.op_type = IOOperation::WRITE;
            session->write_io.socket = session->socket;
            session->write_io.owner = session;
            m_pending_io.fetch_add(1, std::memory_order_acq_rel);

            DWORD bytes_sent = 0;
            const int rc = WSASend(session->socket, session->write_io.wsa_bufs, buf_count, &bytes_sent, 0, &session->write_io.ov.overlapped, NULL);
            if (rc == SOCKET_ERROR) {
                if (WSAGetLastError() == ERROR_IO_PENDING) {
                    return;
                }
                auto release = std::move(session->write_io.owner);
                (void)release;
                m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
                session->write_queue.clear();
                session->write_in_progress = false;
                session->is_writing.store(false, std::memory_order_release);
                out_write_error = true;
                return;
            }

            if (!session->skip_iocp_on_success) {
                return;
            }

            // Completed synchronously and skipped IOCP queue.
            auto release = std::move(session->write_io.owner);
            (void)release;
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);
            if (bytes_sent == 0) {
                session->write_queue.clear();
                session->write_in_progress = false;
                session->is_writing.store(false, std::memory_order_release);
                out_write_error = true;
                return;
            }

            advance_write_chunk(front, static_cast<std::size_t>(bytes_sent));
            if (front.is_complete()) {
                const bool close_after = front.close_after;
                session->write_queue.pop_front();
                if (close_after) {
                    session->write_queue.clear();
                    session->write_in_progress = false;
                    session->is_writing.store(false, std::memory_order_release);
                    out_need_close = true;
                    return;
                }
            }
        }
    }

    auto enqueue_write(const std::shared_ptr<ConnectionSession>& session, WriteChunk chunk) noexcept -> void {
        if (!session || session->closed.load(std::memory_order_acquire)) return;

        bool need_close = false;
        bool write_error = false;
        {
            std::lock_guard<std::mutex> lock(session->write_mutex);
            if (session->closed.load(std::memory_order_acquire)) return;
            session->write_queue.push_back(std::move(chunk));
            if (!session->write_in_progress) {
                session->write_in_progress = true;
                session->is_writing.store(true, std::memory_order_release);
                issue_write_loop_locked(session, need_close, write_error);
            }
        }

        if (need_close) {
            ::shutdown(session->socket, SD_SEND);
            remove_session(session->socket);
        } else if (write_error) {
            remove_session(session->socket);
        }
    }
#else
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
    /// <summary>
    /// True Linux io_uring Proactor loop: multishot accept, provided buffer ring recv,
    /// async send/writev, sendfile polling, and IORING_ENTER_GETEVENTS kernel wait.
    /// 原生 Linux io_uring Proactor 事件迴圈：支援 multishot accept、Provided Buffer Ring 接收、
    /// 非同步 send/writev、sendfile 續傳與 IORING_ENTER_GETEVENTS 核心阻塞等待。
    /// </summary>
    auto posix_uring_reactor_loop(PosixReactor& reactor) noexcept -> void {
        using Proactor = detail::IoUringProactor;
        using Tag = Proactor::OpTag;

        current_posix_reactor() = &reactor;
        reactor.last_watchdog_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count();

        if (reactor.listen_fd != invalid_socket) {
            (void)reactor.uring->submit_accept(reactor.listen_fd);
        }

        std::vector<Proactor::Completion> cqes;
        cqes.reserve(128);

        while (m_running.load(std::memory_order_acquire)) {
            if (!m_accepting.load(std::memory_order_acquire) && reactor.listen_registered) {
                reactor.uring->cancel_by_user_data(Proactor::pack_user_data(Tag::Accept, 0u));
                reactor.listen_registered = false;
            }

            // Drain accepted sockets dispatched from reactor 0 (round-robin fallback).
            std::vector<typename PosixReactor::PendingAccept> new_accepts;
            {
                std::lock_guard<std::mutex> lock(reactor.inbox_mutex);
                if (!reactor.pending_accepts.empty()) {
                    new_accepts.swap(reactor.pending_accepts);
                }
            }
            for (auto& pa : new_accepts) {
                register_client_on_reactor(reactor, pa.sock, std::move(pa.remote_ip));
            }

            // Drain cross-thread writes (e.g. SSE events from worker ThreadPool).
            std::vector<typename PosixReactor::CrossWrite> xwrites;
            {
                std::lock_guard<std::mutex> lock(reactor.cross_write_mutex);
                if (!reactor.cross_writes.empty()) {
                    xwrites.swap(reactor.cross_writes);
                }
            }
            for (auto& cw : xwrites) {
                reactor.pending_cross_writes.fetch_sub(1, std::memory_order_acq_rel);
                if (auto s = cw.session.lock()) {
                    if (!s->closed.load(std::memory_order_acquire)) {
                        {
                            std::lock_guard<std::mutex> lock(s->write_mutex);
                            if (!s->closed.load(std::memory_order_acquire)) {
                                s->write_queue.push_back(std::move(cw.chunk));
                                s->write_in_progress = true;
                                set_session_writing(reactor, s, true);
                            }
                        }
                        drive_uring_writes(reactor, s);
                    }
                }
            }

            // Per-reactor idle connection watchdog.
            const std::int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count();
            if (now_ms - reactor.last_watchdog_ms >= 2000) {
                reactor.last_watchdog_ms = now_ms;
                const std::int64_t timeout_ms = std::chrono::duration_cast<std::chrono::milliseconds>(CONNECTION_TIMEOUT).count();
                std::vector<socket_t> timed_out;
                for (const auto& pair : reactor.sessions) {
                    if (now_ms - pair.second->get_last_active_ms() > timeout_ms) {
                        timed_out.push_back(pair.first);
                    }
                }
                for (const socket_t sock : timed_out) {
                    close_uring_session(reactor, sock);
                }
            }

            (void)reactor.uring->arm_wake();
            if (reactor.listen_registered && m_accepting.load(std::memory_order_acquire)) {
                (void)reactor.uring->submit_accept(reactor.listen_fd);
            }

            reactor.uring->submit_and_wait(50, cqes);

            for (const auto& cqe : cqes) {
                if (cqe.tag == Tag::Wake) {
                    reactor.uring->mark_wake_disarmed();
                    (void)reactor.uring->arm_wake();
                } else if (cqe.tag == Tag::Timeout) {
                    reactor.uring->mark_timeout_disarmed();
                } else if (cqe.tag == Tag::ProvideBufs) {
                    if (cqe.res < 0) {
                        reactor.uring->disable_provided_buffers();
                    }
                } else if (cqe.tag == Tag::Accept) {
                    const bool has_more = (cqe.flags & IORING_CQE_F_MORE) != 0u;
                    if (!has_more) {
                        reactor.uring->mark_accept_disarmed();
                    }
                    if (cqe.res == -EINVAL) {
                        // Older kernel does not support IORING_ACCEPT_MULTISHOT: fallback to single-shot accept.
                        // 舊核心不支援 multishot accept：自動回退為單次 accept。
                        reactor.uring->disable_multishot_accept();
                    } else if (cqe.res >= 0) {
                        const socket_t client_sock = static_cast<socket_t>(cqe.res);
                        if (!m_accepting.load(std::memory_order_acquire) || !m_running.load(std::memory_order_acquire)) {
                            close_socket(client_sock);
                        } else {
                            set_nonblocking(client_sock);
                            int nodelay = 1;
                            ::setsockopt(client_sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
                            sockaddr_storage peer{};
                            socklen_t peer_len = static_cast<socklen_t>(sizeof(peer));
                            std::string remote_ip;
                            if (::getpeername(client_sock, reinterpret_cast<sockaddr*>(&peer), &peer_len) == 0) {
                                remote_ip = format_sockaddr_ip(reinterpret_cast<const sockaddr*>(&peer));
                            }

                            if (m_using_reuseport || m_reactors.size() <= 1) {
                                register_client_on_reactor(reactor, client_sock, std::move(remote_ip));
                            } else {
                                const std::size_t idx = m_rr_next.fetch_add(1, std::memory_order_relaxed) % m_reactors.size();
                                if (idx == reactor.id) {
                                    register_client_on_reactor(reactor, client_sock, std::move(remote_ip));
                                } else {
                                    PosixReactor& target = *m_reactors[idx];
                                    {
                                        std::lock_guard<std::mutex> lock(target.inbox_mutex);
                                        typename PosixReactor::PendingAccept pa{};
                                        pa.sock = client_sock;
                                        pa.remote_ip = std::move(remote_ip);
                                        target.pending_accepts.push_back(std::move(pa));
                                    }
                                    target.wake();
                                }
                            }
                        }
                    }
                    if (!has_more && reactor.listen_registered && m_accepting.load(std::memory_order_acquire)) {
                        (void)reactor.uring->submit_accept(reactor.listen_fd);
                    }
                } else if (cqe.tag == Tag::Recv) {
                    const auto it = reactor.uring_conns.find(cqe.conn_id);
                    if (it == reactor.uring_conns.end()) {
                        if ((cqe.flags & IORING_CQE_F_BUFFER) != 0u) {
                            reactor.uring->recycle_buffer(static_cast<std::uint16_t>(cqe.flags >> IORING_CQE_BUFFER_SHIFT));
                        }
                        continue;
                    }
                    std::shared_ptr<ConnectionSession> session = it->second;
                    session->uring_recv_in_flight = false;

                    const bool has_pbuf = (cqe.flags & IORING_CQE_F_BUFFER) != 0u;
                    const std::uint16_t bid = has_pbuf
                        ? static_cast<std::uint16_t>(cqe.flags >> IORING_CQE_BUFFER_SHIFT)
                        : 0u;

                    if (session->closed.load(std::memory_order_acquire)) {
                        if (has_pbuf) reactor.uring->recycle_buffer(bid);
                        maybe_reap_uring_conn(reactor, session);
                        continue;
                    }

                    if (cqe.res > 0) {
                        const char* data = has_pbuf
                            ? reactor.uring->buffer_ptr(bid)
                            : session->uring_fallback_rx.data();
                        const bool keep_reading = (data != nullptr) &&
                            process_socket_bytes(session, data, static_cast<std::size_t>(cqe.res));
                        if (has_pbuf) reactor.uring->recycle_buffer(bid);

                        if (session->closed.load(std::memory_order_acquire)) {
                            maybe_reap_uring_conn(reactor, session);
                        } else if (keep_reading && !session->closing_after_write) {
                            submit_uring_recv(reactor, session);
                        } else if (session->is_writing.load(std::memory_order_acquire)) {
                            session->closing_after_write = true;
                        } else {
                            close_uring_session(reactor, session->socket);
                        }
                    } else if (cqe.res == -ENOBUFS && cqe.aux == 1u) {
                        if (session->uring_fallback_rx.size() < Proactor::PBUF_SIZE) {
                            session->uring_fallback_rx.resize(Proactor::PBUF_SIZE);
                        }
                        if (reactor.uring->submit_recv_buf(
                                session->socket, session->uring_conn_id,
                                &session->uring_fallback_rx[0], session->uring_fallback_rx.size())) {
                            session->uring_recv_in_flight = true;
                        } else {
                            close_uring_session(reactor, session->socket);
                        }
                    } else if (cqe.res == -EINTR || cqe.res == -EAGAIN) {
                        if (has_pbuf) reactor.uring->recycle_buffer(bid);
                        if (!session->closing_after_write) {
                            submit_uring_recv(reactor, session);
                        }
                    } else {
                        if (has_pbuf) reactor.uring->recycle_buffer(bid);
                        if (!session->is_writing.load(std::memory_order_acquire)) {
                            close_uring_session(reactor, session->socket);
                        } else {
                            maybe_reap_uring_conn(reactor, session);
                        }
                    }
                } else if (cqe.tag == Tag::Send) {
                    const auto it = reactor.uring_conns.find(cqe.conn_id);
                    if (it == reactor.uring_conns.end()) continue;
                    std::shared_ptr<ConnectionSession> session = it->second;
                    session->uring_send_in_flight = false;

                    if (session->closed.load(std::memory_order_acquire)) {
                        maybe_reap_uring_conn(reactor, session);
                        continue;
                    }

                    bool need_close = false;
                    bool write_error = false;
                    {
                        std::lock_guard<std::mutex> lock(session->write_mutex);
                        if (cqe.res > 0 && !session->write_queue.empty()) {
                            WriteChunk& front = session->write_queue.front();
                            advance_posix_chunk(front, static_cast<std::size_t>(cqe.res));
                            session->touch();
                            if (front.is_complete()) {
                                front.close_file_handle();
                                const bool close_after = front.close_after;
                                session->write_queue.pop_front();
                                if (close_after) {
                                    clear_posix_write_queue(reactor, session);
                                    need_close = true;
                                }
                            }
                        } else if (cqe.res == -EINTR || cqe.res == -EAGAIN) {
                            // Will re-submit immediately below.
                        } else {
                            clear_posix_write_queue(reactor, session);
                            write_error = true;
                        }
                    }

                    if (need_close) {
                        ::shutdown(session->socket, SHUT_WR);
                        close_uring_session(reactor, session->socket);
                    } else if (write_error) {
                        close_uring_session(reactor, session->socket);
                    } else {
                        drive_uring_writes(reactor, session);
                    }
                } else if (cqe.tag == Tag::PollSendfile) {
                    const auto it = reactor.uring_conns.find(cqe.conn_id);
                    if (it == reactor.uring_conns.end()) continue;
                    std::shared_ptr<ConnectionSession> session = it->second;
                    session->uring_poll_sendfile = false;
                    if (session->closed.load(std::memory_order_acquire)) {
                        maybe_reap_uring_conn(reactor, session);
                    } else if (cqe.res >= 0) {
                        drive_uring_writes(reactor, session);
                    } else {
                        close_uring_session(reactor, session->socket);
                    }
                }
            }
        }

        current_posix_reactor() = nullptr;
    }
#endif

    auto posix_reactor_loop(PosixReactor& reactor) noexcept -> void {
        current_posix_reactor() = &reactor;
        reactor.last_watchdog_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count();

        while (m_running.load(std::memory_order_acquire)) {
            // Stop accepting immediately when graceful shutdown begins.
            if (!m_accepting.load(std::memory_order_acquire) && reactor.listen_registered) {
                reactor.multiplexer->remove_socket(reactor.listen_fd);
                reactor.listen_registered = false;
            }

            // Drain accepted sockets dispatched from reactor 0 (round-robin fallback).
            std::vector<typename PosixReactor::PendingAccept> new_accepts;
            {
                std::lock_guard<std::mutex> lock(reactor.inbox_mutex);
                if (!reactor.pending_accepts.empty()) {
                    new_accepts.swap(reactor.pending_accepts);
                }
            }
            for (auto& pa : new_accepts) {
                register_client_on_reactor(reactor, pa.sock, std::move(pa.remote_ip));
            }

            // Drain cross-thread writes (e.g. SSE events from worker ThreadPool).
            std::vector<typename PosixReactor::CrossWrite> xwrites;
            {
                std::lock_guard<std::mutex> lock(reactor.cross_write_mutex);
                if (!reactor.cross_writes.empty()) {
                    xwrites.swap(reactor.cross_writes);
                }
            }
            for (auto& cw : xwrites) {
                reactor.pending_cross_writes.fetch_sub(1, std::memory_order_acq_rel);
                if (auto s = cw.session.lock()) {
                    if (!s->closed.load(std::memory_order_acquire)) {
                        {
                            std::lock_guard<std::mutex> lock(s->write_mutex);
                            if (!s->closed.load(std::memory_order_acquire)) {
                                s->write_queue.push_back(std::move(cw.chunk));
                                s->write_in_progress = true;
                                set_session_writing(reactor, s, true);
                            }
                        }
                        drive_posix_writes(reactor, s);
                    }
                }
            }

            // Per-reactor idle connection watchdog (lock-free, no global watchdog thread).
            const std::int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count();
            if (now_ms - reactor.last_watchdog_ms >= 2000) {
                reactor.last_watchdog_ms = now_ms;
                const std::int64_t timeout_ms = std::chrono::duration_cast<std::chrono::milliseconds>(CONNECTION_TIMEOUT).count();
                std::vector<socket_t> timed_out;
                for (const auto& pair : reactor.sessions) {
                    if (now_ms - pair.second->get_last_active_ms() > timeout_ms) {
                        timed_out.push_back(pair.first);
                    }
                }
                for (const socket_t sock : timed_out) {
                    remove_session_on_reactor(reactor, sock);
                }
            }

            reactor.multiplexer->poll_events(50, [this, &reactor](socket_t fd, bool is_read, bool is_write, bool is_error) {
                if (!m_running.load(std::memory_order_acquire)) return;

                if (reactor.listen_fd != invalid_socket && fd == reactor.listen_fd) {
                    if (is_read) {
                        while (m_accepting.load(std::memory_order_acquire)) {
                            sockaddr_storage client_addr{};
                            socklen_t addr_len = sizeof(client_addr);
                            const socket_t client_sock = ::accept(reactor.listen_fd, reinterpret_cast<sockaddr*>(&client_addr), &addr_len);
                            if (client_sock == invalid_socket) {
                                break;
                            }

                            set_nonblocking(client_sock);
                            int nodelay = 1;
                            ::setsockopt(client_sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
#if defined(HTTPLIB23_PLATFORM_MACOS)
                            int opt = 1;
                            ::setsockopt(client_sock, SOL_SOCKET, SO_NOSIGPIPE, &opt, sizeof(opt));
#endif
                            std::string remote_ip = format_sockaddr_ip(reinterpret_cast<const sockaddr*>(&client_addr));

                            if (m_using_reuseport || m_reactors.size() <= 1) {
                                register_client_on_reactor(reactor, client_sock, std::move(remote_ip));
                            } else {
                                const std::size_t idx = m_rr_next.fetch_add(1, std::memory_order_relaxed) % m_reactors.size();
                                if (idx == reactor.id) {
                                    register_client_on_reactor(reactor, client_sock, std::move(remote_ip));
                                } else {
                                    PosixReactor& target = *m_reactors[idx];
                                    {
                                        std::lock_guard<std::mutex> lock(target.inbox_mutex);
                                        typename PosixReactor::PendingAccept pa{};
                                        pa.sock = client_sock;
                                        pa.remote_ip = std::move(remote_ip);
                                        target.pending_accepts.push_back(std::move(pa));
                                    }
                                    target.multiplexer->wake();
                                }
                            }
                        }
                    }
                    return;
                }

                const auto it = reactor.sessions.find(fd);
                if (it == reactor.sessions.end()) return;
                std::shared_ptr<ConnectionSession> session = it->second;
                if (!session) return;

                if (is_write) {
                    drive_posix_writes(reactor, session);
                    if (session->closed.load(std::memory_order_acquire)) {
                        return;
                    }
                }

                if (is_read && !session->closing_after_write) {
                    char buf[8192];
                    bool peer_closed = false;

                    while (true) {
                        const ssize_t bytes_read = ::recv(fd, buf, sizeof(buf), 0);
                        if (bytes_read > 0) {
                            if (!process_socket_bytes(session, buf, static_cast<std::size_t>(bytes_read))) {
                                if (session->is_writing.load(std::memory_order_acquire)) {
                                    session->closing_after_write = true;
                                } else {
                                    peer_closed = true;
                                }
                                break;
                            }
                        } else if (bytes_read == 0) {
                            peer_closed = true;
                            break;
                        } else {
                            const int err = get_last_socket_error();
                            if (err == EINTR) continue;
                            if (err == EAGAIN || err == EWOULDBLOCK) {
                                break;
                            }
                            peer_closed = true;
                            break;
                        }
                    }

                    if (peer_closed) {
                        remove_session_on_reactor(reactor, fd);
                        return;
                    }
                }

                if (is_error && !session->closed.load(std::memory_order_acquire)) {
                    if (!session->is_writing.load(std::memory_order_acquire)) {
                        remove_session_on_reactor(reactor, fd);
                    }
                }
            });
        }

        current_posix_reactor() = nullptr;
    }
#endif

    void timeout_watchdog_loop() noexcept {
        while (m_running) {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            if (!m_running) break;

            const int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count();
            const int64_t timeout_ms = std::chrono::duration_cast<std::chrono::milliseconds>(CONNECTION_TIMEOUT).count();

            std::vector<socket_t> timed_out_sockets;
            {
                std::lock_guard<std::mutex> lock(m_session_mutex);
                for (const auto& pair : m_sessions) {
                    if (now_ms - pair.second->get_last_active_ms() > timeout_ms) {
                        timed_out_sockets.push_back(pair.first);
                    }
                }
            }

            for (const socket_t sock : timed_out_sockets) {
                remove_session(sock);
            }
        }
    }

    auto remove_session(const socket_t sock) noexcept -> void {
#if !defined(HTTPLIB23_PLATFORM_WINDOWS)
        PosixReactor* cur = current_posix_reactor();
        if (cur != nullptr) {
#if defined(HTTPLIB23_PLATFORM_LINUX) && HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)
            if (cur->uring && cur->uring->is_valid()) {
                close_uring_session(*cur, sock);
                return;
            }
#endif
            remove_session_on_reactor(*cur, sock);
        }
        return;
#else
        std::shared_ptr<ConnectionSession> session;
        {
            std::lock_guard<std::mutex> lock(m_session_mutex);
            const auto it = m_sessions.find(sock);
            if (it == m_sessions.end()) return;
            session = std::move(it->second);
            m_sessions.erase(it);
            if (m_active_connections.load(std::memory_order_acquire) > 0) {
                m_active_connections.fetch_sub(1, std::memory_order_acq_rel);
            }
        }

        if (!session) return;

        if (session->closed.exchange(true, std::memory_order_acq_rel)) return;
        ::CancelIoEx(reinterpret_cast<HANDLE>(sock), NULL);
        close_socket(sock);
        {
            std::lock_guard<std::mutex> wlock(session->write_mutex);
            clear_write_queue_locked(session);
        }
#endif
    }

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    auto iocp_worker_loop() noexcept -> void {
        DWORD bytes_transferred = 0;
        ULONG_PTR completion_key = 0;
        LPOVERLAPPED overlapped = NULL;

        while (true) {
            const BOOL result = GetQueuedCompletionStatus(
                m_iocp,
                &bytes_transferred,
                &completion_key,
                &overlapped,
                INFINITE
            );

            if (overlapped == NULL) {
                if (m_iocp_draining.load(std::memory_order_acquire) || !m_running.load(std::memory_order_acquire)) {
                    break;
                }
                continue;
            }

            OverlappedHeader* hdr = reinterpret_cast<OverlappedHeader*>(overlapped);
            m_pending_io.fetch_sub(1, std::memory_order_acq_rel);

            if (hdr->op_type == IOOperation::ACCEPT) {
                handle_accept_completion(static_cast<AcceptContext*>(hdr->ctx), result);
                continue;
            }

            // Reclaim ownership ref via standard-layout OverlappedHeader (UBSan-clean).
            // 透過標準佈局 OverlappedHeader 立即收回擁有權參考（UBSan 零違規）。
            IoContext* io_data = static_cast<IoContext*>(hdr->ctx);
            std::shared_ptr<ConnectionSession> session = std::move(io_data->owner);

            if (!session) continue;
            const socket_t client_socket = io_data->socket;

            if (!result || bytes_transferred == 0 || session->closed.load(std::memory_order_acquire)) {
                if (io_data->op_type == IOOperation::WRITE) {
                    std::lock_guard<std::mutex> wlock(session->write_mutex);
                    clear_write_queue_locked(session);
                }
                remove_session(client_socket);
                continue;
            }

            if (io_data->op_type == IOOperation::READ) {
                if (process_socket_bytes(session, io_data->buffer, static_cast<std::size_t>(bytes_transferred))) {
                    post_read_loop(session);
                }
            } else if (io_data->op_type == IOOperation::WRITE) {
                bool need_close = false;
                bool write_error = false;
                {
                    std::lock_guard<std::mutex> wlock(session->write_mutex);
                    if (session->write_queue.empty()) {
                        session->write_in_progress = false;
                        session->is_writing.store(false, std::memory_order_release);
                    } else {
                        WriteChunk& front = session->write_queue.front();
                        if (front.tf_in_flight) {
                            front.tf_in_flight = false;
                            std::size_t rem = static_cast<std::size_t>(bytes_transferred);
                            if (front.header_offset < front.header.size()) {
                                const std::size_t h_rem = front.header.size() - front.header_offset;
                                const std::size_t used = (rem < h_rem) ? rem : h_rem;
                                front.header_offset += used;
                                rem -= used;
                            }
                            if (rem > 0 && front.file_remaining > 0) {
                                const std::uint64_t f_used = (static_cast<std::uint64_t>(rem) < front.file_remaining)
                                    ? static_cast<std::uint64_t>(rem)
                                    : front.file_remaining;
                                front.file_offset += f_used;
                                front.file_remaining -= f_used;
                            }
                        } else {
                            advance_write_chunk(front, static_cast<std::size_t>(bytes_transferred));
                        }
                        if (front.is_complete()) {
                            front.close_file_handle();
                            const bool close_after = front.close_after;
                            session->write_queue.pop_front();
                            if (close_after) {
                                clear_write_queue_locked(session);
                                need_close = true;
                            } else if (!session->write_queue.empty()) {
                                issue_write_loop_locked(session, need_close, write_error);
                            } else {
                                session->write_in_progress = false;
                                session->is_writing.store(false, std::memory_order_release);
                            }
                        } else {
                            issue_write_loop_locked(session, need_close, write_error);
                        }
                    }
                }

                if (need_close) {
                    ::shutdown(client_socket, SD_SEND);
                    remove_session(client_socket);
                } else if (write_error) {
                    remove_session(client_socket);
                }
            }
        }
    }
#endif

    auto send_error_response(const std::shared_ptr<ConnectionSession>& session, const int32_t status_code, const string_view msg, const bool close_after = false) noexcept -> void {
        if (!session) return;
        Response res;
        res.status = status_code;
        res.set_content(msg, "text/plain");
        send_response_scatter(session, res, !close_after);
    }

    auto send_response_scatter(const std::shared_ptr<ConnectionSession>& session, Response& res, const bool keep_alive_override = true, const bool suppress_body = false) noexcept -> void {
        if (!session) return;
        res.keep_alive = keep_alive_override;
#if defined(HTTPLIB23_ENABLE_TLS)
        if (session->tls) {
            const std::string hdr = res.serialize_headers();
            std::string encrypted;
            if (!session->tls->encrypt(hdr.data(), hdr.size(), encrypted)) {
                remove_session(session->socket);
                return;
            }
            if (!suppress_body) {
                if (res.file.active) {
                    std::ifstream ifs(res.file.path, std::ios::binary);
                    if (ifs) {
                        ifs.seekg(static_cast<std::streamoff>(res.file.offset));
                        std::uint64_t rem = res.file.length;
                        char fbuf[16384]{};
                        while (rem > 0u) {
                            const std::size_t want = static_cast<std::size_t>((rem > sizeof(fbuf)) ? sizeof(fbuf) : rem);
                            ifs.read(fbuf, static_cast<std::streamsize>(want));
                            const std::streamsize got = ifs.gcount();
                            if (got <= 0) break;
                            if (!session->tls->encrypt(fbuf, static_cast<std::size_t>(got), encrypted)) {
                                remove_session(session->socket);
                                return;
                            }
                            rem -= static_cast<std::uint64_t>(got);
                        }
                    }
                } else if (!res.body.empty()) {
                    if (!session->tls->encrypt(res.body.data(), res.body.size(), encrypted)) {
                        remove_session(session->socket);
                        return;
                    }
                }
            }
            (void)send_wire_bytes(session, std::move(encrypted), !keep_alive_override);
            return;
        }
#endif
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        WriteChunk chunk;
        chunk.header = res.serialize_headers();
        chunk.close_after = !keep_alive_override;
        if (!suppress_body) {
            if (res.file.active) {
                chunk.is_file = true;
                chunk.file_path = std::move(res.file.path);
                chunk.file_offset = res.file.offset;
                chunk.file_remaining = res.file.length;
            } else {
                chunk.body = std::move(res.body);
            }
        }
        enqueue_write(session, std::move(chunk));
#else
        WriteChunk chunk;
        chunk.header = res.serialize_headers();
        chunk.close_after = !keep_alive_override;
        if (!suppress_body) {
            if (res.file.active) {
                chunk.is_file = true;
                chunk.file_path = std::move(res.file.path);
                chunk.file_offset = res.file.offset;
                chunk.file_remaining = res.file.length;
            } else {
                chunk.body = std::move(res.body);
            }
        }
        (void)enqueue_write_posix(session, std::move(chunk));
#endif
    }

    auto handle_http_request(const std::shared_ptr<ConnectionSession>& session, const std::string& request_str, const bool keep_alive_req) noexcept -> void {
        if (!session) return;
        struct InFlightGuard {
            std::atomic<std::size_t>& counter;
            explicit InFlightGuard(std::atomic<std::size_t>& c) noexcept : counter(c) {
                counter.fetch_add(1, std::memory_order_acq_rel);
            }
            ~InFlightGuard() noexcept {
                counter.fetch_sub(1, std::memory_order_acq_rel);
            }
        } guard(m_in_flight_requests);

        Request req;
        req.remote_ip = session->remote_ip;
        Response res;

        const string_view req_sv(request_str);
        const size_t req_line_end = req_sv.find("\r\n");
        if (req_line_end != string_view::npos) {
            const string_view req_line = req_sv.substr(0, req_line_end);
            const size_t sp1 = req_line.find(' ');
            if (sp1 != string_view::npos) {
                const size_t sp2 = req_line.find(' ', sp1 + 1);
                if (sp2 != string_view::npos) {
                    const string_view method_str = req_line.substr(0, sp1);
                    const string_view target = req_line.substr(sp1 + 1, sp2 - sp1 - 1);
                    
                    req.method = string_to_method(method_str);
                    req.raw_target = std::string(target);

                    const size_t query_pos = target.find('?');
                    if (query_pos != string_view::npos) {
                        req.path = std::string(target.substr(0, query_pos));
                        req.query_params = detail::parse_query_string(target.substr(query_pos + 1));
                    } else {
                        req.path = std::string(target);
                    }
                }
            }
        }

        size_t header_pos = req_line_end + 2;
        const size_t header_end_all = req_sv.find("\r\n\r\n");
        while (header_pos < header_end_all && header_pos != string_view::npos) {
            size_t line_end = req_sv.find("\r\n", header_pos);
            if (line_end == string_view::npos || line_end > header_end_all) line_end = header_end_all;
            const string_view header_line = req_sv.substr(header_pos, line_end - header_pos);
            const size_t colon = header_line.find(':');
            if (colon != string_view::npos) {
                std::string key(detail::trim(header_line.substr(0, colon)));
                std::string val(detail::trim(header_line.substr(colon + 1)));
                req.headers[std::move(key)] = std::move(val);
            }
            header_pos = line_end + 2;
        }

        if (header_end_all != string_view::npos && header_end_all + 4 <= req_sv.size()) {
            req.body = std::string(req_sv.substr(header_end_all + 4));
        }

        bool proceed = true;
        for (const auto& mw : m_middlewares) {
            if (!mw(req, res)) {
                proceed = false;
                break;
            }
        }

        if (proceed) {
            // Check SSE streaming endpoint.
            // 檢查是否為 SSE 串流端點。
            if (req.method == Method::GET) {
                const auto sse_it = m_sse_handlers.find(req.path);
                if (sse_it != m_sse_handlers.end() && m_pool) {
                    Response sse_hdr;
                    sse_hdr.status = 200;
                    sse_hdr.set_chunked(true);
                    sse_hdr.set_header("Content-Type", "text/event-stream; charset=utf-8");
                    sse_hdr.set_header("Cache-Control", "no-cache");
                    sse_hdr.set_header("X-Accel-Buffering", "no");
                    send_raw_bytes(session, sse_hdr.serialize_headers(), false);

                    SseHandler fn = sse_it->second;
                    std::weak_ptr<ConnectionSession> weak_sess(session);
                    const socket_t sock_id = session->socket;
                    const bool queued = m_pool->enqueue([this, weak_sess, sock_id, req, fn]() {
                        SseWriter writer(
                            [this, weak_sess](std::string frame) -> bool {
                                auto s = weak_sess.lock();
                                if (!s) return false;
                                return send_raw_bytes(s, std::move(frame), false);
                            },
                            [weak_sess]() -> bool {
                                auto s = weak_sess.lock();
                                return s && !s->closed.load(std::memory_order_acquire);
                            },
                            [this, sock_id]() {
                                (void)sock_id;
                            }
                        );
                        try {
                            fn(req, writer);
                        } catch (...) {
                        }
                        writer.close();
                    });
                    if (!queued) {
                        send_error_response(session, 503, "Service Unavailable", true);
                    }
                    return;
                }

                // Check RFC 6455 WebSocket upgrade endpoint.
                // 檢查是否為 RFC 6455 WebSocket 升級端點。
                const auto ws_it = m_ws_handlers.find(req.path);
                if (ws_it != m_ws_handlers.end()) {
                    const auto upgrade_opt = req.get_header_view("Upgrade");
                    const auto key_opt = req.get_header_view("Sec-WebSocket-Key");
                    if (!upgrade_opt.has_value() || !CaseInsensitiveCompare{}(*upgrade_opt, "websocket") || !key_opt.has_value()) {
                        send_error_response(session, 400, "Invalid WebSocket Upgrade Request", true);
                        return;
                    }

                    const std::string accept_val = detail::compute_websocket_accept(*key_opt);
                    std::string upgrade_resp =
                        "HTTP/1.1 101 Switching Protocols\r\n"
                        "Upgrade: websocket\r\n"
                        "Connection: Upgrade\r\n"
                        "Sec-WebSocket-Accept: " + accept_val + "\r\n\r\n";

                    session->is_websocket = true;
                    session->ws_decoder.reset();
                    session->ws_callbacks = ws_it->second;
                    std::weak_ptr<ConnectionSession> weak_sess(session);
                    const socket_t sock_id = session->socket;
                    session->ws_session = std::make_shared<WebSocketSession>(
                        [this, weak_sess](std::string frame) -> bool {
                            auto s = weak_sess.lock();
                            if (!s) return false;
                            return send_raw_bytes(s, std::move(frame), false);
                        },
                        [weak_sess]() -> bool {
                            auto s = weak_sess.lock();
                            return s && !s->closed.load(std::memory_order_acquire);
                        },
                        [this, weak_sess, sock_id]() {
                            if (auto s = weak_sess.lock()) {
                                send_raw_bytes(s, "", true);
                            } else {
                                remove_session(sock_id);
                            }
                        },
                        session->remote_ip
                    );

                    send_raw_bytes(session, std::move(upgrade_resp), false);
                    if (session->ws_callbacks.on_open) {
                        session->ws_callbacks.on_open(*session->ws_session);
                    }
                    return;
                }
            }

            HandlerFunc handler;
            std::unordered_map<std::string, std::string> path_params;
            // Allow HEAD requests to transparently reuse GET handlers (body suppressed on wire).
            // 允許 HEAD 請求自動共用 GET 路由處理器（並於傳輸層自動略過 Body）。
            if (m_router.match(req.method, req.path, handler, path_params, /*allow_get_fallback=*/true)) {
                req.path_params = std::move(path_params);
                try {
                    handler(req, res);
                } catch (const std::exception& ex) {
                    res.status = 500;
                    res.set_content("500 Internal Server Error: " + std::string(ex.what()), "text/plain; charset=utf-8");
                } catch (...) {
                    res.status = 500;
                    res.set_content("500 Internal Server Error: Unknown Exception", "text/plain; charset=utf-8");
                }
            } else {
                res.status = 404;
                res.set_content("404 Not Found", "text/plain");
            }
        }

        for (const auto& mw : m_after_middlewares) {
            try {
                mw(req, res);
            } catch (...) {
            }
        }

        send_response_scatter(session, res, keep_alive_req, /*suppress_body=*/(req.method == Method::HEAD));
    }
};

} // namespace httplib23
// <<< END MODULE: src/detail/server.hpp

// >>> BEGIN MODULE: src/detail/client.hpp
// filepath: src/detail/client.hpp
/**
 * @file client.hpp
 * @brief High-resilience HTTP/1.1 Client featuring Keep-Alive connection pooling,
 *        configurable timeouts, IPv6/Dual-Stack resolution, chunked decoding,
 *        and smart idempotent exponential backoff retries.
 *        高韌性 HTTP/1.1 客戶端，支援 Keep-Alive 連線池、可配置逾時、IPv6 雙棧解析、
 *        Chunked 解碼與智慧冪等指數退避重試。
 */


namespace httplib23 {

// ============================================================================
// 10. HTTP Client Engine (Keep-Alive Pool, Timeouts, IPv6, Chunked Decode)
// ============================================================================

/// <summary>
/// Configurable timeout, pooling, and retry options for httplib23::Client.
/// httplib23::Client 之可配置逾時、連線池與重試策略參數。
/// </summary>
struct ClientOptions {
    std::chrono::milliseconds connect_timeout{5000};
    std::chrono::milliseconds read_timeout{5000};
    std::chrono::milliseconds write_timeout{5000};
    bool keep_alive{true};
    std::int32_t max_retries{3};
    bool retry_non_idempotent{false};
    std::size_t max_idle_connections{16};
    std::chrono::seconds idle_timeout{30};
};

class Client {
private:
    struct PooledSocket {
        socket_t sock{invalid_socket};
        std::chrono::steady_clock::time_point last_used{};
#if defined(HTTPLIB23_ENABLE_TLS)
        std::shared_ptr<detail::TlsClientSession> tls{};
#endif
    };

    std::string m_host{};
    std::uint16_t m_port{80};
    bool m_is_ipv6_literal{false};
    ClientOptions m_options{};
    TlsClientOptions m_tls_options{};
    NetworkContext m_net_ctx{};

    std::mutex m_pool_mutex{};
    std::vector<PooledSocket> m_idle_pool{};
    std::atomic<std::size_t> m_reused_count{0};

    COMPAT_NODISCARD static auto is_idempotent(const Method method) noexcept -> bool {
        return method == Method::GET ||
               method == Method::HEAD ||
               method == Method::PUT ||
               method == Method::DELETE ||
               method == Method::OPTIONS;
    }

    auto set_socket_io_timeouts(const socket_t sock) const noexcept -> void {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        const DWORD rcv_ms = static_cast<DWORD>(m_options.read_timeout.count() > 0 ? m_options.read_timeout.count() : 0);
        const DWORD snd_ms = static_cast<DWORD>(m_options.write_timeout.count() > 0 ? m_options.write_timeout.count() : 0);
        ::setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&rcv_ms), sizeof(rcv_ms));
        ::setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&snd_ms), sizeof(snd_ms));
#else
        struct timeval rcv_tv{};
        rcv_tv.tv_sec = static_cast<time_t>(m_options.read_timeout.count() / 1000);
        rcv_tv.tv_usec = static_cast<suseconds_t>((m_options.read_timeout.count() % 1000) * 1000);
        struct timeval snd_tv{};
        snd_tv.tv_sec = static_cast<time_t>(m_options.write_timeout.count() / 1000);
        snd_tv.tv_usec = static_cast<suseconds_t>((m_options.write_timeout.count() % 1000) * 1000);
        ::setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &rcv_tv, sizeof(rcv_tv));
        ::setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &snd_tv, sizeof(snd_tv));
#endif
    }

    static auto set_blocking_mode(const socket_t sock, const bool blocking) noexcept -> void {
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
        u_long mode = blocking ? 0UL : 1UL;
        ::ioctlsocket(sock, FIONBIO, &mode);
#else
        const int flags = ::fcntl(sock, F_GETFL, 0);
        if (flags != -1) {
            ::fcntl(sock, F_SETFL, blocking ? (flags & ~O_NONBLOCK) : (flags | O_NONBLOCK));
        }
#endif
    }

    auto acquire_pooled_socket() noexcept -> PooledSocket {
        PooledSocket empty{};
        if (!m_options.keep_alive) return empty;
        const auto now = std::chrono::steady_clock::now();
        std::lock_guard<std::mutex> lock(m_pool_mutex);
        while (!m_idle_pool.empty()) {
            PooledSocket ps = std::move(m_idle_pool.back());
            m_idle_pool.pop_back();
            if (now - ps.last_used <= m_options.idle_timeout) {
                return ps;
            }
            close_socket(ps.sock);
        }
        return empty;
    }

#if defined(HTTPLIB23_ENABLE_TLS)
    auto return_pooled_socket(const socket_t sock, std::shared_ptr<detail::TlsClientSession> tls_sess) noexcept -> void {
#else
    auto return_pooled_socket(const socket_t sock) noexcept -> void {
#endif
        if (sock == invalid_socket) return;
        if (!m_options.keep_alive || m_options.max_idle_connections == 0) {
            close_socket(sock);
            return;
        }
        std::lock_guard<std::mutex> lock(m_pool_mutex);
        if (m_idle_pool.size() >= m_options.max_idle_connections) {
            close_socket(sock);
            return;
        }
        PooledSocket ps{};
        ps.sock = sock;
        ps.last_used = std::chrono::steady_clock::now();
#if defined(HTTPLIB23_ENABLE_TLS)
        ps.tls = std::move(tls_sess);
#endif
        m_idle_pool.push_back(std::move(ps));
    }

    auto connect_with_timeout() const noexcept -> socket_t {
        addrinfo hints{}, *res = nullptr;
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        const std::string port_str = std::to_string(m_port);
        if (::getaddrinfo(m_host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
            return invalid_socket;
        }

        socket_t connected_sock = invalid_socket;
        for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
            const socket_t sock = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (sock == invalid_socket) continue;

            int nodelay = 1;
            ::setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));

            if (m_options.connect_timeout.count() > 0) {
                set_blocking_mode(sock, false);
                const int rc = ::connect(sock, p->ai_addr, static_cast<int>(p->ai_addrlen));
                if (rc == 0) {
                    set_blocking_mode(sock, true);
                    connected_sock = sock;
                    break;
                }
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
                const int err = ::WSAGetLastError();
                const bool in_progress = (err == WSAEWOULDBLOCK || err == WSAEINPROGRESS);
#else
                const int err = errno;
                const bool in_progress = (err == EINPROGRESS || err == EWOULDBLOCK);
#endif
                if (in_progress) {
                    fd_set wfds;
                    FD_ZERO(&wfds);
                    FD_SET(sock, &wfds);
                    struct timeval tv{};
                    tv.tv_sec = static_cast<decltype(tv.tv_sec)>(m_options.connect_timeout.count() / 1000);
                    tv.tv_usec = static_cast<decltype(tv.tv_usec)>((m_options.connect_timeout.count() % 1000) * 1000);
#if defined(HTTPLIB23_PLATFORM_WINDOWS)
                    const int sel = ::select(0, nullptr, &wfds, nullptr, &tv);
#else
                    const int sel = ::select(sock + 1, nullptr, &wfds, nullptr, &tv);
#endif
                    if (sel > 0) {
                        int so_err = 0;
                        socklen_t so_len = static_cast<socklen_t>(sizeof(so_err));
                        if (::getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_err), &so_len) == 0 && so_err == 0) {
                            set_blocking_mode(sock, true);
                            connected_sock = sock;
                            break;
                        }
                    }
                }
            } else {
                if (::connect(sock, p->ai_addr, static_cast<int>(p->ai_addrlen)) == 0) {
                    connected_sock = sock;
                    break;
                }
            }
            close_socket(sock);
        }

        ::freeaddrinfo(res);
        if (connected_sock != invalid_socket) {
            set_socket_io_timeouts(connected_sock);
        }
        return connected_sock;
    }

    static auto send_all(const socket_t sock, const string_view data) noexcept -> bool {
        std::size_t total = 0;
        while (total < data.size()) {
#if defined(HTTPLIB23_PLATFORM_LINUX)
            const ssize_t n = ::send(sock, data.data() + total, static_cast<int>(data.size() - total), MSG_NOSIGNAL);
#else
            const ssize_t n = ::send(sock, data.data() + total, static_cast<int>(data.size() - total), 0);
#endif
            if (n <= 0) return false;
            total += static_cast<std::size_t>(n);
        }
        return true;
    }

    struct SingleAttemptResult {
        bool ok{false};
        bool pre_send_failure{false};
        bool stale_pool_socket{false};
        bool keep_socket_open{false};
        Response response{};
        std::string error{};
    };

    auto perform_attempt(
        const Method method,
        const string_view path,
        const string_view body,
        const string_view content_type,
        const HeaderMap& custom_headers
    ) noexcept -> SingleAttemptResult {
        SingleAttemptResult attempt{};

        PooledSocket pooled = acquire_pooled_socket();
        socket_t sock = pooled.sock;
        const bool from_pool = (sock != invalid_socket);
#if defined(HTTPLIB23_ENABLE_TLS)
        std::shared_ptr<detail::TlsClientSession> tls_sess = std::move(pooled.tls);
#endif
        if (!from_pool) {
            sock = connect_with_timeout();
            if (sock == invalid_socket) {
                attempt.pre_send_failure = true;
                attempt.error = "Failed to connect to host";
                return attempt;
            }
            if (m_tls_options.enabled) {
#if defined(HTTPLIB23_ENABLE_TLS)
                tls_sess = std::make_shared<detail::TlsClientSession>();
                if (!tls_sess->handshake(sock, m_host, m_tls_options)) {
                    close_socket(sock);
                    attempt.pre_send_failure = true;
                    attempt.error = "TLS handshake failed";
                    return attempt;
                }
#else
                close_socket(sock);
                attempt.pre_send_failure = true;
                attempt.error = "TLS not enabled at compile time (-DHTTPLIB23_ENABLE_TLS)";
                return attempt;
#endif
            }
        } else {
            set_socket_io_timeouts(sock);
        }

        auto transport_send = [&](const string_view d) noexcept -> bool {
#if defined(HTTPLIB23_ENABLE_TLS)
            if (tls_sess) return tls_sess->send_all(sock, d);
#endif
            return send_all(sock, d);
        };
        auto transport_recv = [&](char* b, const std::size_t cap) noexcept -> ssize_t {
#if defined(HTTPLIB23_ENABLE_TLS)
            if (tls_sess) return tls_sess->recv_some(sock, b, cap);
#endif
            return ::recv(sock, b, static_cast<int>(cap), 0);
        };

        std::string req_str;
        req_str.reserve(256 + body.size());
        req_str += std::string(method_to_string(method)) + " " + std::string(path) + " HTTP/1.1\r\n";
        req_str += "Host: ";
        if (m_is_ipv6_literal) {
            req_str += "[" + m_host + "]";
        } else {
            req_str += m_host;
        }
        req_str += "\r\n";
        req_str += "User-Agent: httplib23-Client/2.0\r\n";
        req_str += m_options.keep_alive ? "Connection: keep-alive\r\n" : "Connection: close\r\n";

        if (!body.empty()) {
            if (!content_type.empty()) {
                req_str += "Content-Type: " + std::string(content_type) + "\r\n";
            }
            req_str += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        }

        for (const auto& kv : custom_headers) {
            req_str += kv.first + ": " + kv.second + "\r\n";
        }
        req_str += "\r\n";
        if (!body.empty()) {
            req_str.append(body.data(), body.size());
        }

        if (!transport_send(req_str)) {
            close_socket(sock);
            attempt.stale_pool_socket = from_pool;
            attempt.error = "Failed to send HTTP request";
            return attempt;
        }

        // Read response headers incrementally.
        std::string raw;
        raw.reserve(4096);
        char buf[4096];
        std::size_t header_end = std::string::npos;

        while (header_end == std::string::npos) {
            if (raw.size() > MAX_HEADER_SIZE) {
                close_socket(sock);
                attempt.error = "Response headers exceed maximum allowed size";
                return attempt;
            }
            const ssize_t n = transport_recv(buf, sizeof(buf));
            if (n <= 0) {
                close_socket(sock);
                attempt.stale_pool_socket = (from_pool && raw.empty());
                attempt.error = (n == 0) ? "Connection closed before response headers" : "Receive timeout or socket error";
                return attempt;
            }
            raw.append(buf, static_cast<std::size_t>(n));
            header_end = raw.find("\r\n\r\n");
        }

        Response response;
        const string_view header_block(raw.data(), header_end);
        std::size_t line_start = 0;
        std::size_t first_end = header_block.find("\r\n");
        const string_view status_line = (first_end == string_view::npos) ? header_block : header_block.substr(0, first_end);
        {
            const std::size_t sp1 = status_line.find(' ');
            if (sp1 != string_view::npos) {
                const string_view rest = detail::trim(status_line.substr(sp1 + 1));
                std::int32_t code = 0;
                const auto parsed = compat::from_chars(rest.data(), rest.data() + rest.size(), code);
                if (parsed.ec == std::errc{}) {
                    response.status = code;
                }
            }
        }

        bool has_content_length = false;
        std::size_t content_length = 0;
        bool is_chunked = false;
        bool server_keep_alive = true;

        if (first_end != string_view::npos) {
            line_start = first_end + 2;
            while (line_start < header_block.size()) {
                std::size_t line_end = header_block.find("\r\n", line_start);
                if (line_end == string_view::npos) line_end = header_block.size();
                const string_view line = header_block.substr(line_start, line_end - line_start);
                line_start = (line_end == header_block.size()) ? header_block.size() : (line_end + 2);
                const std::size_t colon = line.find(':');
                if (colon == string_view::npos) continue;
                const string_view key = detail::trim(line.substr(0, colon));
                const string_view val = detail::trim(line.substr(colon + 1));
                response.headers[std::string(key)] = std::string(val);

                if (CaseInsensitiveCompare{}(key, "Content-Length")) {
                    std::size_t len = 0;
                    const auto res = compat::from_chars(val.data(), val.data() + val.size(), len);
                    if (res.ec == std::errc{}) {
                        has_content_length = true;
                        content_length = len;
                    }
                } else if (CaseInsensitiveCompare{}(key, "Transfer-Encoding")) {
                    if (val.find("chunked") != string_view::npos || val.find("CHUNKED") != string_view::npos) {
                        is_chunked = true;
                    }
                } else if (CaseInsensitiveCompare{}(key, "Connection")) {
                    if (CaseInsensitiveCompare{}(val, "close")) server_keep_alive = false;
                    else if (CaseInsensitiveCompare{}(val, "keep-alive")) server_keep_alive = true;
                }
            }
        }

        const bool no_body_response =
            (method == Method::HEAD) ||
            (response.status >= 100 && response.status < 200) ||
            response.status == 204 ||
            response.status == 304;

        std::string body_bytes = raw.substr(header_end + 4);
        bool framed_ok = true;

        if (no_body_response) {
            response.body.clear();
        } else if (is_chunked) {
            detail::ChunkedDecoder decoder;
            std::size_t consumed = 0;
            auto dec_res = decoder.feed(body_bytes, MAX_BODY_SIZE, consumed);
            while (dec_res == detail::ChunkedDecoder::Result::NeedMore) {
                const ssize_t n = transport_recv(buf, sizeof(buf));
                if (n <= 0) {
                    close_socket(sock);
                    attempt.error = "Incomplete chunked response";
                    return attempt;
                }
                dec_res = decoder.feed(string_view(buf, static_cast<std::size_t>(n)), MAX_BODY_SIZE, consumed);
            }
            if (dec_res != detail::ChunkedDecoder::Result::Done) {
                close_socket(sock);
                attempt.error = "Malformed chunked response";
                return attempt;
            }
            response.body = std::move(decoder.decoded_body());
        } else if (has_content_length) {
            while (body_bytes.size() < content_length) {
                const ssize_t n = transport_recv(buf, sizeof(buf));
                if (n <= 0) {
                    close_socket(sock);
                    attempt.error = "Incomplete response body";
                    return attempt;
                }
                body_bytes.append(buf, static_cast<std::size_t>(n));
            }
            if (body_bytes.size() > content_length) {
                body_bytes.resize(content_length);
            }
            response.body = std::move(body_bytes);
        } else {
            // Read until EOF (cannot reuse socket afterwards).
            server_keep_alive = false;
            framed_ok = false;
            while (true) {
                const ssize_t n = transport_recv(buf, sizeof(buf));
                if (n <= 0) break;
                body_bytes.append(buf, static_cast<std::size_t>(n));
            }
            response.body = std::move(body_bytes);
        }

        if (from_pool) {
            m_reused_count.fetch_add(1, std::memory_order_relaxed);
        }

        if (m_options.keep_alive && server_keep_alive && framed_ok) {
#if defined(HTTPLIB23_ENABLE_TLS)
            return_pooled_socket(sock, std::move(tls_sess));
#else
            return_pooled_socket(sock);
#endif
            attempt.keep_socket_open = true;
        } else {
            close_socket(sock);
        }

        attempt.ok = true;
        attempt.response = std::move(response);
        return attempt;
    }

public:
    explicit Client(std::string host_or_url, const std::uint16_t port = 0)
        : m_host(std::move(host_or_url)), m_port(port == 0u ? static_cast<std::uint16_t>(80u) : port) {
        string_view host_sv(m_host);
        if (detail::starts_with(host_sv, "http://")) {
            m_host = m_host.substr(7);
        } else if (detail::starts_with(host_sv, "https://")) {
            m_host = m_host.substr(8);
            m_tls_options.enabled = true;
            if (port == 0u) m_port = 443u;
        } else if (detail::starts_with(host_sv, "wss://")) {
            m_host = m_host.substr(6);
            m_tls_options.enabled = true;
            if (port == 0u) m_port = 443u;
        } else if (detail::starts_with(host_sv, "ws://")) {
            m_host = m_host.substr(5);
        }

        const std::size_t slash_pos = m_host.find('/');
        if (slash_pos != std::string::npos) {
            m_host = m_host.substr(0, slash_pos);
        }

        // Handle bracketed IPv6 literals such as [::1]:8080 or [::1].
        // 處理方括號包覆之 IPv6 位址（例如 [::1]:8080 或 [::1]）。
        if (!m_host.empty() && m_host.front() == '[') {
            const std::size_t close_br = m_host.find(']');
            if (close_br != std::string::npos) {
                m_is_ipv6_literal = true;
                if (close_br + 1 < m_host.size() && m_host[close_br + 1] == ':') {
                    std::uint16_t parsed_port = 0;
                    const string_view port_sv(m_host.data() + close_br + 2, m_host.size() - close_br - 2);
                    const auto res = compat::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), parsed_port);
                    if (res.ec == std::errc{}) {
                        m_port = parsed_port;
                    }
                }
                m_host = m_host.substr(1, close_br - 1);
                return;
            }
        }

        const std::size_t colon = m_host.find(':');
        if (colon != std::string::npos && m_host.find(':', colon + 1) == std::string::npos) {
            std::uint16_t parsed_port = 0;
            const string_view port_sv(m_host.data() + colon + 1, m_host.size() - colon - 1);
            const auto res = compat::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), parsed_port);
            if (res.ec == std::errc{}) {
                m_port = parsed_port;
            }
            m_host = m_host.substr(0, colon);
        } else if (m_host.find(':') != std::string::npos) {
            m_is_ipv6_literal = true;
        }
    }

    ~Client() {
        std::lock_guard<std::mutex> lock(m_pool_mutex);
        for (const auto& ps : m_idle_pool) {
            close_socket(ps.sock);
        }
        m_idle_pool.clear();
    }

    auto set_options(const ClientOptions& opts) noexcept -> Client& { m_options = opts; return *this; }
    auto set_tls_options(TlsClientOptions opts) noexcept -> Client& { m_tls_options = std::move(opts); return *this; }
    COMPAT_NODISCARD auto get_tls_options() const noexcept -> const TlsClientOptions& { return m_tls_options; }
    auto set_connect_timeout(const std::chrono::milliseconds t) noexcept -> Client& { m_options.connect_timeout = t; return *this; }
    auto set_read_timeout(const std::chrono::milliseconds t) noexcept -> Client& { m_options.read_timeout = t; return *this; }
    auto set_write_timeout(const std::chrono::milliseconds t) noexcept -> Client& { m_options.write_timeout = t; return *this; }
    auto set_keep_alive(const bool enable) noexcept -> Client& { m_options.keep_alive = enable; return *this; }
    auto set_max_retries(const std::int32_t retries) noexcept -> Client& { m_options.max_retries = retries; return *this; }
    auto set_retry_non_idempotent(const bool enable) noexcept -> Client& { m_options.retry_non_idempotent = enable; return *this; }
    auto set_max_idle_connections(const std::size_t max_idle) noexcept -> Client& { m_options.max_idle_connections = max_idle; return *this; }

    COMPAT_NODISCARD auto reused_connection_count() const noexcept -> std::size_t {
        return m_reused_count.load(std::memory_order_relaxed);
    }

    COMPAT_NODISCARD auto Get(const string_view path, const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::GET, path, "", "", headers);
    }

    COMPAT_NODISCARD auto Head(const string_view path, const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::HEAD, path, "", "", headers);
    }

    COMPAT_NODISCARD auto Post(const string_view path, const string_view body, const string_view content_type = "application/json", const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::POST, path, body, content_type, headers);
    }

    COMPAT_NODISCARD auto Put(const string_view path, const string_view body, const string_view content_type = "application/json", const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::PUT, path, body, content_type, headers);
    }

    COMPAT_NODISCARD auto Patch(const string_view path, const string_view body, const string_view content_type = "application/json", const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::PATCH, path, body, content_type, headers);
    }

    COMPAT_NODISCARD auto Delete(const string_view path, const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::DELETE, path, "", "", headers);
    }

    COMPAT_NODISCARD auto Options(const string_view path, const HeaderMap& headers = {}) noexcept -> expected<Response, std::string> {
        return send_request(Method::OPTIONS, path, "", "", headers);
    }

    COMPAT_NODISCARD auto send_request(
        const Method method,
        const string_view path,
        const string_view body = "",
        const string_view content_type = "",
        const HeaderMap& custom_headers = {}
    ) noexcept -> expected<Response, std::string> {
        const std::int32_t max_attempts = (m_options.max_retries > 0) ? (m_options.max_retries + 1) : 1;
        bool stale_retried = false;
        std::string last_error = "Failed to receive response after retries";

        for (std::int32_t attempt = 0; attempt < max_attempts; ) {
            auto r = perform_attempt(method, path, body, content_type, custom_headers);
            if (r.ok) {
                return std::move(r.response);
            }
            last_error = std::move(r.error);

            // Transparently retry once when an idle keep-alive socket was closed by the peer.
            if (r.stale_pool_socket && !stale_retried) {
                stale_retried = true;
                continue;
            }

            const bool may_retry = r.pre_send_failure || is_idempotent(method) || m_options.retry_non_idempotent;
            if (!may_retry || attempt + 1 >= max_attempts) {
                break;
            }

            // Exponential backoff: 10ms, 20ms, 40ms, ... capped at 500ms.
            const std::int64_t delay_ms = (static_cast<std::int64_t>(10) << (attempt < 6 ? attempt : 6));
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms > 500 ? 500 : delay_ms));
            ++attempt;
        }
        return unexpected<std::string>(std::move(last_error));
    }
};

} // namespace httplib23
// <<< END MODULE: src/detail/client.hpp

#endif // HTTPLIB23_HPP
