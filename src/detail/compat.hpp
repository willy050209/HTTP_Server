// filepath: src/detail/compat.hpp
/**
 * @file compat.hpp
 * @brief C++11/14/17/20/23 compatibility layer, network RAII context, and security constants.
 *        C++11/14/17/20/23 向下相容層、網路 RAII 生命週期管理器與安全限制常數。
 */
#pragma once

#include "platform.hpp"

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
