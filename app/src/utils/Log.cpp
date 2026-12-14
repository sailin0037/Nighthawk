// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Log.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "Log.hpp"
#include <algorithm>
#include "Timer.hpp"
#include <cstring>

namespace Nighthawk::Log::Detail {

RingEntry              g_ring[RING_CAPACITY] = {};
std::atomic<uint32_t>  g_writeIdx{ 0 };

static const char* LevelStr(Level l) noexcept {
    switch (l) {
        case Level::Trace: return "TRACE";
        case Level::Info:  return "INFO ";
        case Level::Warn:  return "WARN ";
        case Level::Error: return "ERROR";
        default:           return "?????";
    }
}

void WriteEntry(Level lvl, const char* fmt, va_list args) noexcept {
    uint32_t idx  = g_writeIdx.fetch_add(1, std::memory_order_relaxed) % RING_CAPACITY;
    RingEntry& e  = g_ring[idx];
    e.timestamp   = QPCNow();
    e.level       = lvl;

    // Format into ring slot
    char tmp[ENTRY_SIZE - 16];
    vsnprintf(tmp, sizeof(tmp), fmt, args);
    snprintf(e.msg, sizeof(e.msg), "[%s] %s\n", LevelStr(lvl), tmp);

    // Mirror to debugger immediately (thread-safe on Win32)
    OutputDebugStringA(e.msg);

    // Also write to log file and stderr
    static FILE* s_logFile = fopen("nighthawk.log", "w");
    if (s_logFile) {
        fputs(e.msg, s_logFile);
        fflush(s_logFile);
    }
    fputs(e.msg, stderr);
}

} // namespace Nighthawk::Log::Detail

namespace Nighthawk::Log {

void DumpRing() noexcept {
    uint32_t writeIdx = Detail::g_writeIdx.load(std::memory_order_relaxed);
    uint32_t start    = (writeIdx > Detail::RING_CAPACITY)
                        ? (writeIdx % Detail::RING_CAPACITY)
                        : 0;
    uint32_t count    = std::min(writeIdx, static_cast<uint32_t>(Detail::RING_CAPACITY));

    OutputDebugStringA("=== Nighthawk PDF Reader Ring Log Dump ===\n");
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t slot = (start + i) % Detail::RING_CAPACITY;
        OutputDebugStringA(Detail::g_ring[slot].msg);
    }
    OutputDebugStringA("=== End Ring Log Dump ===\n");
}

} // namespace Nighthawk::Log
