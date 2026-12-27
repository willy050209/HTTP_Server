// filepath: src/detail/session.hpp
/**
 * @file session.hpp
 * @brief Per-connection HTTP session state machine, async write queue, and IOCP lifetime guards.
 *        每連線 HTTP Session 狀態機、非同步寫入佇列與 IOCP 生命週期防護結構。
 */
#pragma once

#include "platform.hpp"
#include "compat.hpp"

namespace httplib23 {

// ============================================================================
// 8. Connection Session State Machine (Data-Race-Free & IOCP Lifetime Guarded)
// ============================================================================

struct ConnectionSession;

/// <summary>
/// Represents a single queued HTTP response or streaming frame to be sent asynchronously.
/// 代表單筆待非同步傳送的 HTTP 回應或串流訊框。
/// </summary>
struct WriteChunk {
    std::string header{};
    std::string body{};
    std::size_t header_offset{0};
    std::size_t body_offset{0};
    bool close_after{false};

    /// <summary>
    /// Returns true when both header and body have been completely written.
    /// 當標頭與主體皆已完整寫出時回傳 true。
    /// </summary>
    COMPAT_NODISCARD auto is_complete() const noexcept -> bool {
        return header_offset >= header.size() && body_offset >= body.size();
    }
};

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
enum class IOOperation : std::uint8_t { READ, WRITE };

struct IoContext;

/// <summary>
/// Standard-layout wrapper placing WSAOVERLAPPED as the first member so pointer recovery
/// avoids WinSDK CONTAINING_RECORD null-pointer offset UB under UBSan.
/// 標準佈局包裝結構，將 WSAOVERLAPPED 置於首位以完全避免 UBSan 下的 CONTAINING_RECORD 空指標偏移 UB。
/// </summary>
struct OverlappedHeader {
    WSAOVERLAPPED overlapped{};
    IoContext* ctx{nullptr};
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
    std::atomic<std::int64_t> last_active_ms{
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    };
    bool header_parsed{false};
    std::size_t content_length{0};
    std::size_t header_length{0};
    bool keep_alive{true};
    std::atomic<bool> closed{false};

    // Async write queue serialized per connection to prevent overlapped buffer clobbering.
    // 每連線序列化之非同步寫入佇列，避免 overlapped 緩衝區遭到覆寫。
    std::mutex write_mutex{};
    std::deque<WriteChunk> write_queue{};
    bool write_in_progress{false};

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    IoContext read_io{};
    IoContext write_io{};
    std::atomic<bool> is_writing{false};
#endif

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

} // namespace httplib23
