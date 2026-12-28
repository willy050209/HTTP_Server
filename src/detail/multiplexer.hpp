// filepath: src/detail/multiplexer.hpp
/**
 * @file multiplexer.hpp
 * @brief Cross-platform I/O multiplexer abstractions (epoll, io_uring, kqueue) and DocOptions.
 *        跨平台 I/O 多路復用引擎抽象（epoll、io_uring、kqueue）與 DocOptions 設定。
 */
#pragma once

#include "platform.hpp"
#include "compat.hpp"

namespace httplib23 {

// ============================================================================
// 6. Cross-Platform I/O Multiplexer Engine Abstraction
// ============================================================================

namespace detail {

class IOMultiplexer {
public:
    virtual ~IOMultiplexer() = default;
    virtual bool add_socket(socket_t sock) = 0;
    virtual bool remove_socket(socket_t sock) = 0;
    virtual void poll_events(int timeout_ms, std::function<void(socket_t sock, bool is_read, bool is_write)> callback) = 0;
};

#if defined(HTTPLIB23_PLATFORM_LINUX)
class EpollMultiplexer : public IOMultiplexer {
private:
    int epoll_fd = -1;

public:
    EpollMultiplexer() {
        epoll_fd = ::epoll_create1(0);
    }
    ~EpollMultiplexer() override {
        if (epoll_fd != -1) {
            ::close(epoll_fd);
        }
    }

    bool add_socket(socket_t sock) override {
        epoll_event ev{};
        ev.events = EPOLLIN; // Level-Triggered for 100% reliable read notification
        ev.data.fd = sock;
        return ::epoll_ctl(epoll_fd, EPOLL_CTL_ADD, sock, &ev) == 0;
    }

    bool remove_socket(socket_t sock) override {
        return ::epoll_ctl(epoll_fd, EPOLL_CTL_DEL, sock, nullptr) == 0;
    }

    void poll_events(int timeout_ms, std::function<void(socket_t sock, bool is_read, bool is_write)> callback) override {
        constexpr int MAX_EVENTS = 64;
        epoll_event events[MAX_EVENTS];
        const int nfds = ::epoll_wait(epoll_fd, events, MAX_EVENTS, timeout_ms);
        for (int i = 0; i < nfds; ++i) {
            const socket_t sock = events[i].data.fd;
            const bool is_read = (events[i].events & EPOLLIN) != 0;
            const bool is_write = (events[i].events & EPOLLOUT) != 0;
            callback(sock, is_read, is_write);
        }
    }
};

#if HTTPLIB23_HAS_IO_URING && defined(HTTPLIB23_USE_IO_URING)

class IoUringMultiplexer : public IOMultiplexer {
private:
    int m_ring_fd = -1;
    struct io_uring_sqe* m_sqes = nullptr;
    struct io_uring_cqe* m_cqes = nullptr;
    uint32_t* m_sq_khead = nullptr;
    uint32_t* m_sq_ktail = nullptr;
    uint32_t* m_sq_flags = nullptr;
    uint32_t* m_sq_array = nullptr;
    uint32_t* m_cq_khead = nullptr;
    uint32_t* m_cq_ktail = nullptr;
    size_t m_sq_size = 0;
    size_t m_cq_size = 0;
    size_t m_sqes_size = 0;
    void* m_sq_ptr = nullptr;
    void* m_cq_ptr = nullptr;
    uint32_t m_sq_mask = 0;
    uint32_t m_cq_mask = 0;
    std::mutex m_mutex;
    std::unordered_set<socket_t> m_active_sockets;
    std::unique_ptr<EpollMultiplexer> m_fallback_epoll;

    static int io_uring_setup_syscall(unsigned entries, struct io_uring_params *p) {
#if defined(__NR_io_uring_setup)
        return static_cast<int>(::syscall(__NR_io_uring_setup, entries, p));
#else
        (void)entries; (void)p; return -1;
#endif
    }

    static int io_uring_enter_syscall(int fd, unsigned to_submit, unsigned min_complete, unsigned flags, sigset_t *sig) {
#if defined(__NR_io_uring_enter)
        return static_cast<int>(::syscall(__NR_io_uring_enter, fd, to_submit, min_complete, flags, sig));
#else
        (void)fd; (void)to_submit; (void)min_complete; (void)flags; (void)sig; return -1;
#endif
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

        m_sq_ptr = ::mmap(0, m_sq_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_SQ_RING);
        m_cq_ptr = ::mmap(0, m_cq_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_CQ_RING);

        if (m_sq_ptr == MAP_FAILED || m_cq_ptr == MAP_FAILED) {
            m_fallback_epoll = std::make_unique<EpollMultiplexer>();
            return;
        }

        m_sq_khead = reinterpret_cast<uint32_t*>(static_cast<char*>(m_sq_ptr) + p.sq_off.head);
        m_sq_ktail = reinterpret_cast<uint32_t*>(static_cast<char*>(m_sq_ptr) + p.sq_off.tail);
        m_sq_flags = reinterpret_cast<uint32_t*>(static_cast<char*>(m_sq_ptr) + p.sq_off.flags);
        m_sq_array = reinterpret_cast<uint32_t*>(static_cast<char*>(m_sq_ptr) + p.sq_off.array);

        m_sqes_size = p.sq_entries * sizeof(struct io_uring_sqe);
        m_sqes = reinterpret_cast<struct io_uring_sqe*>(::mmap(0, m_sqes_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, m_ring_fd, IORING_OFF_SQES));

        if (m_sqes == MAP_FAILED) {
            m_fallback_epoll = std::make_unique<EpollMultiplexer>();
            return;
        }

        m_cq_khead = reinterpret_cast<uint32_t*>(static_cast<char*>(m_cq_ptr) + p.cq_off.head);
        m_cq_ktail = reinterpret_cast<uint32_t*>(static_cast<char*>(m_cq_ptr) + p.cq_off.tail);
        m_cqes = reinterpret_cast<struct io_uring_cqe*>(static_cast<char*>(m_cq_ptr) + p.cq_off.cqes);
    }

    ~IoUringMultiplexer() override {
        if (m_sq_ptr && m_sq_ptr != MAP_FAILED) ::munmap(m_sq_ptr, m_sq_size);
        if (m_cq_ptr && m_cq_ptr != MAP_FAILED) ::munmap(m_cq_ptr, m_cq_size);
        if (m_sqes && m_sqes != MAP_FAILED) ::munmap(m_sqes, m_sqes_size);
        if (m_ring_fd >= 0) ::close(m_ring_fd);
    }

    bool add_socket(socket_t sock) override {
        if (m_fallback_epoll) return m_fallback_epoll->add_socket(sock);
        if (m_ring_fd < 0) return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_active_sockets.insert(sock);
        uint32_t tail = *m_sq_ktail;
        uint32_t index = tail & m_sq_mask;
        struct io_uring_sqe* sqe = &m_sqes[index];
        std::memset(sqe, 0, sizeof(*sqe));
        sqe->opcode = IORING_OP_POLL_ADD;
        sqe->fd = sock;
        sqe->poll_events = POLLIN;
        sqe->user_data = static_cast<uint64_t>(sock);

        m_sq_array[index] = index;
        tail++;
        std::atomic_thread_fence(std::memory_order_release);
        *m_sq_ktail = tail;

        io_uring_enter_syscall(m_ring_fd, 1, 0, 0, nullptr);
        return true;
    }

    bool remove_socket(socket_t sock) override {
        if (m_fallback_epoll) return m_fallback_epoll->remove_socket(sock);
        if (m_ring_fd < 0) return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_active_sockets.erase(sock);
        uint32_t tail = *m_sq_ktail;
        uint32_t index = tail & m_sq_mask;
        struct io_uring_sqe* sqe = &m_sqes[index];
        std::memset(sqe, 0, sizeof(*sqe));
        sqe->opcode = IORING_OP_POLL_REMOVE;
        sqe->addr = static_cast<uint64_t>(sock);
        sqe->user_data = 0;

        m_sq_array[index] = index;
        tail++;
        std::atomic_thread_fence(std::memory_order_release);
        *m_sq_ktail = tail;

        io_uring_enter_syscall(m_ring_fd, 1, 0, 0, nullptr);
        return true;
    }

    void poll_events(int timeout_ms, std::function<void(socket_t sock, bool is_read, bool is_write)> callback) override {
        if (m_fallback_epoll) {
            m_fallback_epoll->poll_events(timeout_ms, callback);
            return;
        }
        if (m_ring_fd < 0) return;
        io_uring_enter_syscall(m_ring_fd, 0, 0, 0, nullptr);

        struct ReadyEvent {
            socket_t sock;
            bool is_read;
            bool is_write;
        };
        std::vector<ReadyEvent> events_to_dispatch;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            uint32_t head = *m_cq_khead;
            while (head != *m_cq_ktail) {
                struct io_uring_cqe* cqe = &m_cqes[head & m_cq_mask];
                if (cqe->user_data != 0 && cqe->res > 0) {
                    const socket_t sock = static_cast<socket_t>(cqe->user_data);
                    if (m_active_sockets.find(sock) != m_active_sockets.end()) {
                        const bool is_read = (cqe->res & POLLIN) != 0;
                        const bool is_write = (cqe->res & POLLOUT) != 0;
                        events_to_dispatch.push_back({sock, is_read, is_write});
                    }
                }
                head++;
            }
            std::atomic_thread_fence(std::memory_order_release);
            *m_cq_khead = head;
        }

        // Dispatch callbacks OUTSIDE m_mutex lock to completely avoid recursive mutex deadlock
        for (const auto& ev : events_to_dispatch) {
            callback(ev.sock, ev.is_read, ev.is_write);
            
            // Re-arm active socket poll
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_active_sockets.find(ev.sock) != m_active_sockets.end()) {
                uint32_t tail = *m_sq_ktail;
                uint32_t index = tail & m_sq_mask;
                struct io_uring_sqe* sqe = &m_sqes[index];
                std::memset(sqe, 0, sizeof(*sqe));
                sqe->opcode = IORING_OP_POLL_ADD;
                sqe->fd = ev.sock;
                sqe->poll_events = POLLIN;
                sqe->user_data = static_cast<uint64_t>(ev.sock);

                m_sq_array[index] = index;
                tail++;
                std::atomic_thread_fence(std::memory_order_release);
                *m_sq_ktail = tail;

                io_uring_enter_syscall(m_ring_fd, 1, 0, 0, nullptr);
            }
        }

        if (events_to_dispatch.empty() && timeout_ms > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
};
#endif
#elif defined(HTTPLIB23_PLATFORM_MACOS)
class KqueueMultiplexer : public IOMultiplexer {
private:
    int kq_fd = -1;

public:
    KqueueMultiplexer() {
        kq_fd = ::kqueue();
    }
    ~KqueueMultiplexer() override {
        if (kq_fd != -1) {
            ::close(kq_fd);
        }
    }

    bool add_socket(socket_t sock) override {
        struct kevent ev;
        EV_SET(&ev, sock, EVFILT_READ, EV_ADD | EV_ENABLE, 0, 0, nullptr);
        return ::kevent(kq_fd, &ev, 1, nullptr, 0, nullptr) == 0;
    }

    bool remove_socket(socket_t sock) override {
        struct kevent ev;
        EV_SET(&ev, sock, EVFILT_READ, EV_DELETE, 0, 0, nullptr);
        return ::kevent(kq_fd, &ev, 1, nullptr, 0, nullptr) == 0;
    }

    void poll_events(int timeout_ms, std::function<void(socket_t sock, bool is_read, bool is_write)> callback) override {
        constexpr int MAX_EVENTS = 64;
        struct kevent events[MAX_EVENTS];
        struct timespec ts;
        ts.tv_sec = timeout_ms / 1000;
        ts.tv_nsec = (timeout_ms % 1000) * 1000000;

        const int nev = ::kevent(kq_fd, nullptr, 0, events, MAX_EVENTS, (timeout_ms >= 0 ? &ts : nullptr));
        for (int i = 0; i < nev; ++i) {
            const socket_t sock = static_cast<socket_t>(events[i].ident);
            const bool is_read = (events[i].filter == EVFILT_READ);
            const bool is_write = (events[i].filter == EVFILT_WRITE);
            callback(sock, is_read, is_write);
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
