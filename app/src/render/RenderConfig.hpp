#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — RenderConfig.hpp
// Defines global constants for ultra-high-definition PDF rendering.
// ═══════════════════════════════════════════════════════════════════════════════

namespace Nighthawk {
namespace RenderConfig {

    // Base density of the tile grid. The viewer selects a raster scale at draw time.
    constexpr float RENDER_DPI = 380.0f;

    // Scale factor to convert 72 DPI points to our 380 DPI rendering surface
    constexpr float POINT_TO_PIXEL = RENDER_DPI / 72.0f;

    constexpr int DEFAULT_RESOLUTION_PERCENT = 100;
    constexpr bool IsResolutionPercent(int percent) noexcept {
        return percent >= 50 && percent <= 150 && percent % 25 == 0;
    }

} // namespace RenderConfig
} // namespace Nighthawk
