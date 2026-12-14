#pragma once

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <optional>

namespace Nighthawk {

struct WheelScrollSettings {
    UINT lines = 3;
    BOOL animate = TRUE;

    void Refresh() noexcept {
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
    }

    float Distance(int delta, float viewport, float pixelsPerDip) const noexcept {
        const float perNotch = lines == WHEEL_PAGESCROLL ? viewport
            : std::min(160.0f, 24.0f * static_cast<float>(lines)) * pixelsPerDip;
        return -static_cast<float>(delta) / WHEEL_DELTA * perNotch;
    }
};

class ScrollMotion {
public:
    bool Active() const noexcept { return m_target.has_value(); }
    float Pending(float current) const noexcept { return m_target.value_or(current) - current; }
    void Reset() noexcept {
        m_target.reset();
        m_velocity = 0.0f;
    }

    void Queue(float current, float limit, float amount, float viewport, int delta) noexcept {
        if (amount == 0.0f) return;
        const float pending = m_target.value_or(current) - current;
        const float lead = std::max(viewport, std::abs(amount));
        // Restart from the displayed position on reversal and limit the coast after a burst.
        const bool sameDirection = pending * amount > 0.0f;
        const float total = std::clamp((sameDirection ? pending : 0.0f) + amount, -lead, lead);
        const float target = std::clamp(current + total, 0.0f, limit);
        if (!sameDirection) m_velocity = 0.0f;
        m_response = std::abs(delta) < WHEEL_DELTA ? 0.012f : 0.034f;
        if (target == current) Reset();
        else m_target = target;
    }

    float Advance(float current, float limit, float dt) noexcept {
        if (!m_target) return current;
        const float target = std::clamp(*m_target, 0.0f, limit);
        const float offset = current - target;
        const float decay = std::exp(-dt / m_response);
        // Critically damped motion retains velocity between input events.
        const float slope = m_velocity + offset / m_response;
        const float remaining = (offset + slope * dt) * decay;
        m_velocity = (m_velocity - slope * dt / m_response) * decay;
        if (std::abs(remaining) <= 0.25f || remaining * offset <= 0.0f) {
            Reset();
            return target;
        }
        const float next = std::clamp(target + remaining, 0.0f, limit);
        return next == current ? std::nextafter(current, target) : next;
    }

private:
    std::optional<float> m_target;
    float m_response = 0.034f;
    float m_velocity = 0.0f;
};

} // namespace Nighthawk
