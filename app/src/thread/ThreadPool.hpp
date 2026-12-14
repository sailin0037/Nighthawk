#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — ThreadPool.hpp
// Priority thread pool. Workers sleep until work arrives.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "Task.hpp"
#include "../utils/Log.hpp"

#include <algorithm>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <deque>

namespace Nighthawk {

// ── Work item ─────────────────────────────────────────────────────────────────
struct WorkItem {
    std::function<void()>        work;
    std::shared_ptr<TaskControl> ctrl;  // May be null for fire-and-forget
};


class ThreadPool {
public:
    enum class Priority { High, Normal };

    explicit ThreadPool(size_t numThreads = 0) {
        if (numThreads == 0)
            numThreads = std::min<size_t>(std::thread::hardware_concurrency(), 4);
        numThreads = std::max<size_t>(numThreads, 2);

        LOG_INFO("ThreadPool: starting %zu workers", numThreads);
        m_workers.reserve(numThreads);
        try {
            for (size_t i = 0; i < numThreads; ++i) {
                m_workers.emplace_back([this] { WorkerLoop(); });
            }
        } catch (...) {
            StopAndJoin();
            throw;
        }
    }

    ~ThreadPool() { StopAndJoin(); }

    // Wait for both queued and running tasks before destroying captured objects.
    void WaitIdle() noexcept {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_idleCV.wait(lock, [this] { return m_outstanding == 0; });
    }

    [[nodiscard]] TaskHandle Submit(std::function<void()> work,
                                    Priority prio = Priority::Normal) {
        auto ctrl = std::make_shared<TaskControl>();
        Enqueue({ std::move(work), ctrl }, prio);
        return TaskHandle{ ctrl };
    }

    void Post(std::function<void()> work, Priority prio = Priority::Normal) {
        Enqueue({ std::move(work), nullptr }, prio);
    }

    [[nodiscard]] size_t WorkerCount() const noexcept { return m_workers.size(); }

private:
    void Enqueue(WorkItem item, Priority prio) {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            auto& queue = (prio == Priority::High) ? m_highQueue : m_normalQueue;
            queue.push_back(std::move(item));
            ++m_outstanding;
        }
        m_workCV.notify_one();
    }

    void StopAndJoin() noexcept {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_stopping = true;
        }
        m_workCV.notify_all();
        for (auto& worker : m_workers) worker.join();
    }

    void WorkerLoop() noexcept {
        SetThreadDescription(GetCurrentThread(), L"Nighthawk-Worker");

        for (;;) {
            {
                WorkItem item;
                {
                    std::unique_lock<std::mutex> lock(m_mutex);
                    m_workCV.wait(lock, [this] {
                        return m_stopping || !m_highQueue.empty() || !m_normalQueue.empty();
                    });
                    auto& queue = m_highQueue.empty() ? m_normalQueue : m_highQueue;
                    if (queue.empty()) return;
                    item = std::move(queue.front());
                    queue.pop_front();
                }

                if (!item.ctrl || !item.ctrl->IsCancelled()) {
                    if (item.ctrl)
                        item.ctrl->state.store(TaskState::Running, std::memory_order_release);
                    try {
                        item.work();
                        if (item.ctrl) {
                            item.ctrl->state.store(TaskState::Completed, std::memory_order_release);
                            if (item.ctrl->onComplete) item.ctrl->onComplete(true);
                        }
                    } catch (...) {
                        if (item.ctrl) {
                            item.ctrl->state.store(TaskState::Failed, std::memory_order_release);
                            if (item.ctrl->onComplete) {
                                try { item.ctrl->onComplete(false); } catch (...) {}
                            }
                        }
                    }
                } else {
                    if (item.ctrl)
                        item.ctrl->state.store(TaskState::Cancelled, std::memory_order_release);
                }
            }

            {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (--m_outstanding == 0) m_idleCV.notify_all();
            }
        }
    }

    std::mutex m_mutex;
    std::condition_variable m_workCV;
    std::condition_variable m_idleCV;
    std::deque<WorkItem> m_highQueue;
    std::deque<WorkItem> m_normalQueue;
    std::vector<std::thread> m_workers;
    size_t m_outstanding = 0;
    bool m_stopping = false;
};

} // namespace Nighthawk
