// filepath: src/detail/session.hpp
/**
 * @file session.hpp
 * @brief Per-connection HTTP session state machine and platform I/O contexts.
 *        每連線 HTTP Session 狀態機與跨平台 I/O 上下文結構。
 */
#pragma once

#include "platform.hpp"
#include "compat.hpp"

namespace httplib23 {

// ============================================================================
// 8. Connection Session State Machine (Data-Race-Free Atomic Timestamp)
// ============================================================================

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
enum class IOOperation : uint8_t { READ, WRITE };

struct PerIoData {
    WSAOVERLAPPED overlapped;
    WSABUF wsa_bufs[2];
    char buffer[8192];
    IOOperation op_type = IOOperation::READ;
    socket_t socket = invalid_socket;
    std::string send_header_buf;
    std::string send_body_buf;
};
#endif

struct ConnectionSession {
    socket_t socket = invalid_socket;
    std::string rx_buffer;
    std::atomic<int64_t> last_active_ms{
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count()
    };
    bool header_parsed = false;
    size_t content_length = 0;
    size_t header_length = 0;
    bool keep_alive = true;

#if defined(HTTPLIB23_PLATFORM_WINDOWS)
    PerIoData read_io{};
    PerIoData write_io{};
    std::atomic<bool> is_writing{false};
#endif

    void touch() noexcept {
        last_active_ms.store(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
            ).count(),
            std::memory_order_relaxed
        );
    }

    [[nodiscard]] int64_t get_last_active_ms() const noexcept {
        return last_active_ms.load(std::memory_order_relaxed);
    }
};

} // namespace httplib23
