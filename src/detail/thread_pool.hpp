// filepath: src/detail/thread_pool.hpp
/**
 * @file thread_pool.hpp
 * @brief Bounded-queue worker thread pool for background task execution.
 *        具佇列上限保護之背景工作執行緒池。
 */
#pragma once

#include "compat.hpp"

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
