#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Timer.hpp
// QueryPerformanceCounter-based profiling. Zero overhead in Release builds.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <algorithm>

namespace Nighthawk {

// ── Raw QPC helpers ───────────────────────────────────────────────────────────
[[nodiscard]] inline uint64_t QPCNow() noexcept {
    LARGE_INTEGER li;
    QueryPerformanceCounter(&li);
    return static_cast<uint64_t>(li.QuadPart);
}

[[nodiscard]] inline uint64_t QPCFrequency() noexcept {
    static const uint64_t freq = []() -> uint64_t {
        LARGE_INTEGER li;
        QueryPerformanceFrequency(&li);
        return static_cast<uint64_t>(li.QuadPart);
    }();
    return freq;
}

[[nodiscard]] inline double QPCToMs(uint64_t ticks) noexcept {
    return static_cast<double>(ticks) * 1000.0 / static_cast<double>(QPCFrequency());
}

[[nodiscard]] inline double QPCToUs(uint64_t ticks) noexcept {
    return static_cast<double>(ticks) * 1'000'000.0 / static_cast<double>(QPCFrequency());
}

// ── RAII profile scope ────────────────────────────────────────────────────────
// In Release builds the destructor still runs but Log::Trace is a no-op,
// so the overhead collapses to two QPCs and a function call.
class ProfileScope {
public:
    explicit ProfileScope(const char* name) noexcept
        : m_name(name), m_start(QPCNow()) {}

    ~ProfileScope() noexcept;  // defined in Timer.cpp (calls Log)

    // Non-copyable
    ProfileScope(const ProfileScope&)            = delete;
    ProfileScope& operator=(const ProfileScope&) = delete;

private:
    const char* m_name;
    uint64_t    m_start;
};

// ── Simple stopwatch ──────────────────────────────────────────────────────────
class Stopwatch {
public:
    void   Start()                       noexcept { m_start = QPCNow(); }
    void   Stop()                        noexcept { m_end   = QPCNow(); }
    double ElapsedMs()             const noexcept { return QPCToMs(m_end - m_start); }
    double ElapsedUs()             const noexcept { return QPCToUs(m_end - m_start); }
    double ElapsedMsSinceStart()   const noexcept { return QPCToMs(QPCNow() - m_start); }

private:
    uint64_t m_start = 0;
    uint64_t m_end   = 0;
};

// ── Frame-rate tracker ────────────────────────────────────────────────────────
class FPSCounter {
    static constexpr int HISTORY = 60;

public:
    void OnFrame() noexcept {
        uint64_t now  = QPCNow();
        uint64_t delta = now - m_last;
        m_last = now;

        m_deltas[m_idx % HISTORY] = delta;
        ++m_idx;
    }

    [[nodiscard]] float AverageFPS() const noexcept {
        int count = static_cast<int>((m_idx < HISTORY) ? m_idx : HISTORY);
        if (count == 0) return 0.0f;

        uint64_t sum = 0;
        for (int i = 0; i < count; ++i) sum += m_deltas[i];
        double avgMs = QPCToMs(sum / count);
        return avgMs > 0.0 ? static_cast<float>(1000.0 / avgMs) : 0.0f;
    }

private:
    uint64_t m_last     = QPCNow();
    uint64_t m_deltas[HISTORY] = {};
    uint64_t m_idx      = 0;
};

} // namespace Nighthawk

// ── Convenience macro ─────────────────────────────────────────────────────────
#ifdef NIGHTHAWK_DEBUG
  #define NIGHTHAWK_PROFILE(name) ::Nighthawk::ProfileScope _profile_##__LINE__(name)
#else
  #define NIGHTHAWK_PROFILE(name) ((void)0)
#endif
