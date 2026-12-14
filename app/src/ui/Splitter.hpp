#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Splitter.hpp
// Draggable vertical divider between panels.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d2d1_1.h>
#include <functional>
#include "Theme.hpp"
#include "../render/D2DContext.hpp"
#include "../utils/Math.hpp"

namespace Nighthawk {

class Splitter {
public:
    Splitter() noexcept = default;

    // Paint the splitter strip
    void Paint(ID2D1DeviceContext* ctx, D2DContext& d2d,
               D2D1_RECT_F rect, bool hovered) noexcept {
        auto* br = d2d.Brushes().Get(hovered ? Theme::ACCENT_DIM : Theme::BORDER);
        if (br) ctx->FillRectangle(rect, br);
    }

    // Hit testing: is a logical point within splitter grab area?
    [[nodiscard]] bool HitTest(D2D1_POINT_2F pt, D2D1_RECT_F rect) const noexcept {
        return Math::RectContains(Math::Inflate(rect, 3.0f), pt);
    }

    std::function<void(float delta)> onDrag; // Called with drag delta in logical px
};

} // namespace Nighthawk
