// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Timer.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "Timer.hpp"
#include "Log.hpp"

namespace Nighthawk {

ProfileScope::~ProfileScope() noexcept {
    uint64_t end = QPCNow();
    Log::Trace("[PROF] %s: %.3f ms", m_name, QPCToMs(end - m_start));
}

} // namespace Nighthawk
