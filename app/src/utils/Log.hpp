#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Log.hpp
// Ring-buffer debug logger. In Release builds all macros are no-ops.
// Thread-safe: OutputDebugStringA is safe across threads.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <atomic>
#include <cstdint>

namespace Nighthawk::Log {

enum class Level : uint8_t {
    Trace = 0,
    Info,
    Warn,
    Error
};

namespace Detail {

// ── Ring buffer: 512 entries × 256 chars ─────────────────────────────────────
static constexpr int   RING_CAPACITY = 512;
static constexpr int   ENTRY_SIZE    = 256;

struct RingEntry {
    char     msg[ENTRY_SIZE];
    uint64_t timestamp;
    Level    level;
};

extern RingEntry g_ring[RING_CAPACITY];
extern std::atomic<uint32_t> g_writeIdx;

void WriteEntry(Level lvl, const char* fmt, va_list args) noexcept;

} // namespace Detail

// ── Public API ────────────────────────────────────────────────────────────────
inline void Trace(const char* fmt, ...) noexcept {
#ifdef NIGHTHAWK_DEBUG
    va_list args; va_start(args, fmt);
    Detail::WriteEntry(Level::Trace, fmt, args);
    va_end(args);
#else
    (void)fmt;
#endif
}

inline void Info(const char* fmt, ...) noexcept {
    va_list args; va_start(args, fmt);
    Detail::WriteEntry(Level::Info, fmt, args);
    va_end(args);
}

inline void Warn(const char* fmt, ...) noexcept {
    va_list args; va_start(args, fmt);
    Detail::WriteEntry(Level::Warn, fmt, args);
    va_end(args);
}

inline void Error(const char* fmt, ...) noexcept {
    va_list args; va_start(args, fmt);
    Detail::WriteEntry(Level::Error, fmt, args);
    va_end(args);
}

// Dump ring buffer to OutputDebugString (call from crash handler)
void DumpRing() noexcept;

} // namespace Nighthawk::Log

// ── Convenience macros ────────────────────────────────────────────────────────
#define LOG_TRACE(...)  ::Nighthawk::Log::Trace(__VA_ARGS__)
#define LOG_INFO(...)   ::Nighthawk::Log::Info(__VA_ARGS__)
#define LOG_WARN(...)   ::Nighthawk::Log::Warn(__VA_ARGS__)
#define LOG_ERROR(...)  ::Nighthawk::Log::Error(__VA_ARGS__)
