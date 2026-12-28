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
