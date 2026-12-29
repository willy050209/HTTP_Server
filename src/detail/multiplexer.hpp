// filepath: src/detail/multiplexer.hpp
/**
 * @file multiplexer.hpp
 * @brief Cross-platform I/O multiplexer abstractions (epoll, io_uring, kqueue) with write-readiness
 *        toggling, cross-thread wakeup (eventfd / EVFILT_USER), and DocOptions configuration.
 *        跨平台 I/O 多路復用引擎抽象（epoll、io_uring、kqueue），支援寫入就緒通知、
 *        跨執行緒喚醒機制（eventfd / EVFILT_USER）與 DocOptions 文件設定。
 */
#pragma once

#include "platform.hpp"
#include "compat.hpp"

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
