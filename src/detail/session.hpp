// filepath: src/detail/session.hpp
/**
 * @file session.hpp
 * @brief Per-connection HTTP session state machine, SessionPool, async write queue,
 *        and IOCP lifetime guards (AcceptEx / Read / Write).
 *        每連線 HTTP Session 狀態機、SessionPool、非同步寫入佇列與 IOCP 生命週期防護結構。
 */
#pragma once

#include "platform.hpp"
#include "compat.hpp"
#include "utils.hpp"
#include "websocket.hpp"
#include "tls.hpp"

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
