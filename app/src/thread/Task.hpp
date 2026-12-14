#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Task.hpp
// Cancelable async task handle. Lightweight reference-counted wrapper.
// ═══════════════════════════════════════════════════════════════════════════════
#include <atomic>
#include <functional>
#include <memory>
#include <cstdint>

namespace Nighthawk {

// ── Task state ────────────────────────────────────────────────────────────────
enum class TaskState : uint8_t {
    Pending   = 0,
    Running   = 1,
    Completed = 2,
    Cancelled = 3,
    Failed    = 4
};

// ── Task control block (shared between submitter and worker) ──────────────────
struct TaskControl {
    std::atomic<TaskState> state  { TaskState::Pending };
    std::atomic<bool>      cancel { false };

    // Optional completion callback (called on worker thread!)
    std::function<void(bool /*succeeded*/)> onComplete;

    void Cancel() noexcept {
        cancel.store(true, std::memory_order_relaxed);
    }

    [[nodiscard]] bool IsCancelled() const noexcept {
        return cancel.load(std::memory_order_relaxed);
    }

    [[nodiscard]] bool IsFinished() const noexcept {
        auto s = state.load(std::memory_order_acquire);
        return s == TaskState::Completed ||
               s == TaskState::Cancelled ||
               s == TaskState::Failed;
    }
};

// ── Task handle (caller holds this) ──────────────────────────────────────────
class TaskHandle {
public:
    TaskHandle() noexcept = default;

    explicit TaskHandle(std::shared_ptr<TaskControl> ctrl) noexcept
        : m_ctrl(std::move(ctrl)) {}

    void Cancel() noexcept {
        if (m_ctrl) m_ctrl->Cancel();
    }

    [[nodiscard]] bool IsValid()     const noexcept { return m_ctrl != nullptr; }
    [[nodiscard]] bool IsCancelled() const noexcept { return m_ctrl && m_ctrl->IsCancelled(); }
    [[nodiscard]] bool IsFinished()  const noexcept { return !m_ctrl || m_ctrl->IsFinished(); }

    [[nodiscard]] TaskState State() const noexcept {
        return m_ctrl ? m_ctrl->state.load(std::memory_order_acquire) : TaskState::Cancelled;
    }

    [[nodiscard]] TaskControl* Ctrl() const noexcept { return m_ctrl.get(); }

private:
    std::shared_ptr<TaskControl> m_ctrl;
};

} // namespace Nighthawk
