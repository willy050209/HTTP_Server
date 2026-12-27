// filepath: src/detail/logger.hpp
/**
 * @file logger.hpp
 * @brief Asynchronous producer-consumer logging engine with source_location capture.
 *        非同步生產者-消費者日誌引擎，支援零巨集 source_location 追蹤。
 */
#pragma once

#include "compat.hpp"
#include "utils.hpp"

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
    std::atomic<LogLevel> m_level{LogLevel::INFO};
    LogCallback m_custom_sink = nullptr;
    std::queue<std::pair<LogLevel, std::string>> m_log_queue;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::thread m_bg_thread;
    std::atomic<bool> m_running{true};

    HTTPLIB23_NODISCARD static string_view extract_filename(const string_view path) noexcept {
        const size_t pos = path.find_last_of("/\\");
        if (pos != string_view::npos) return path.substr(pos + 1);
        return path;
    }

    HTTPLIB23_NODISCARD static std::string get_current_timestamp() noexcept {
        auto now = std::chrono::system_clock::now();
        std::time_t tt = std::chrono::system_clock::to_time_t(now);
        std::tm tm_buf{};
#if defined(_WIN32) || defined(_WIN64)
        localtime_s(&tm_buf, &tt);
#else
        localtime_r(&tt, &tm_buf);
#endif
        char buf[64];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_buf);
        return std::string(buf);
    }

public:
    static Logger& instance() noexcept {
        static Logger log;
        return log;
    }

    void set_level(const LogLevel level) noexcept {
        m_level.store(level, std::memory_order_relaxed);
    }

    HTTPLIB23_NODISCARD LogLevel get_level() const noexcept {
        return m_level.load(std::memory_order_relaxed);
    }

    HTTPLIB23_NODISCARD bool is_enabled(const LogLevel level) const noexcept {
        return level >= m_level.load(std::memory_order_relaxed);
    }

    void set_sink(LogCallback callback) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_custom_sink = std::move(callback);
    }

    void log(const LogLevel level,
             const source_location& loc,
             const string_view msg) {
        if (!is_enabled(level)) return;

        std::string timestamp = get_current_timestamp();
        std::string final_log = compat::format("[{}] [{}] [{}:{}] {}\n",
            timestamp,
            level_to_string(level),
            extract_filename(loc.file_name()),
            loc.line(),
            msg
        );

        push_to_queue(level, std::move(final_log));
    }

    void push_to_queue(const LogLevel level, std::string final_log) {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_log_queue.emplace(level, std::move(final_log));
        }
        m_cv.notify_one();
    }

private:
    Logger() {
        m_bg_thread = std::thread([this]() {
            while (true) {
                std::pair<LogLevel, std::string> log_item;
                LogCallback current_sink = nullptr;
                {
                    std::unique_lock<std::mutex> lock(m_mutex);
                    m_cv.wait(lock, [this]() {
                        return !m_running || !m_log_queue.empty();
                    });
                    if (!m_running && m_log_queue.empty()) break;

                    log_item = std::move(m_log_queue.front());
                    m_log_queue.pop();
                    current_sink = m_custom_sink;
                }

                if (current_sink) {
                    current_sink(log_item.first, log_item.second);
                } else {
#if HTTPLIB23_HAS_PRINT
                    std::print("{}", log_item.second);
                    std::fflush(stdout);
#else
                    std::cout << log_item.second << std::flush;
#endif
                }
            }
        });
    }

    ~Logger() {
        m_running = false;
        m_cv.notify_all();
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
