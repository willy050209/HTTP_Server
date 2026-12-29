// filepath: src/detail/io_uring_proactor.hpp
/**
 * @file io_uring_proactor.hpp
 * @brief Zero-dependency Linux io_uring Proactor engine featuring multishot accept,
 *        provided buffer ring (with legacy IORING_OP_PROVIDE_BUFFERS and per-session fallbacks),
 *        async send/writev, eventfd wakeup, and IORING_ENTER_GETEVENTS blocking wait.
 *        零外部相依之 Linux io_uring Proactor 引擎，支援 multishot accept、Provided Buffer Ring
 *        （含舊核心回退機制）、非同步 send/writev、eventfd 喚醒與 IORING_ENTER_GETEVENTS 阻塞等待。
 */
#pragma once

#include "platform.hpp"
#include "compat.hpp"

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
