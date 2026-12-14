#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Math.hpp
// Fixed-point helpers, rect/point utilities, lerp, coordinate conversions.
// NO STL allocations. All inline / constexpr.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Nighthawk::Math {

// ── Scalar helpers ────────────────────────────────────────────────────────────
template<typename T>
[[nodiscard]] constexpr T Clamp(T v, T lo, T hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

template<typename T>
[[nodiscard]] constexpr T Lerp(T a, T b, float t) noexcept {
    return static_cast<T>(a + (b - a) * t);
}

[[nodiscard]] inline float Lerp(float a, float b, float t) noexcept {
    return a + (b - a) * t;
}

[[nodiscard]] constexpr float Saturate(float v) noexcept {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// ── D2D1 point helpers ────────────────────────────────────────────────────────
[[nodiscard]] inline D2D1_POINT_2F LerpPt(D2D1_POINT_2F a, D2D1_POINT_2F b, float t) noexcept {
    return { Lerp(a.x, b.x, t), Lerp(a.y, b.y, t) };
}

[[nodiscard]] inline float Distance(D2D1_POINT_2F a, D2D1_POINT_2F b) noexcept {
    float dx = b.x - a.x, dy = b.y - a.y;
    return std::sqrtf(dx * dx + dy * dy);
}

// ── D2D1_COLOR_F helpers ──────────────────────────────────────────────────────
[[nodiscard]] inline D2D1_COLOR_F LerpColor(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) noexcept {
    return {
        Lerp(a.r, b.r, t),
        Lerp(a.g, b.g, t),
        Lerp(a.b, b.b, t),
        Lerp(a.a, b.a, t)
    };
}

[[nodiscard]] inline D2D1_COLOR_F Lerp(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) noexcept {
    return LerpColor(a, b, t);
}

[[nodiscard]] inline D2D1_COLOR_F WithAlpha(D2D1_COLOR_F c, float a) noexcept {
    return { c.r, c.g, c.b, a };
}

[[nodiscard]] inline float SRGBToLinear(float c) noexcept {
    return c <= 0.04045f ? c / 12.92f : std::powf((c + 0.055f) / 1.055f, 2.4f);
}

[[nodiscard]] inline float LinearToSRGB(float c) noexcept {
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::powf(c, 1.0f / 2.4f) - 0.055f;
}

// ── Rect helpers ──────────────────────────────────────────────────────────────
[[nodiscard]] inline D2D1_RECT_F MakeRect(float x, float y, float w, float h) noexcept {
    return { x, y, x + w, y + h };
}

[[nodiscard]] inline float RectWidth(D2D1_RECT_F r) noexcept  { return r.right - r.left; }
[[nodiscard]] inline float RectHeight(D2D1_RECT_F r) noexcept { return r.bottom - r.top; }

[[nodiscard]] inline bool RectContains(D2D1_RECT_F r, D2D1_POINT_2F p) noexcept {
    return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom;
}

[[nodiscard]] inline bool RectsIntersect(D2D1_RECT_F a, D2D1_RECT_F b) noexcept {
    return !(a.right <= b.left || b.right <= a.left ||
             a.bottom <= b.top || b.bottom <= a.top);
}

[[nodiscard]] inline D2D1_RECT_F Intersect(D2D1_RECT_F a, D2D1_RECT_F b) noexcept {
    return {
        std::max(a.left,   b.left),
        std::max(a.top,    b.top),
        std::min(a.right,  b.right),
        std::min(a.bottom, b.bottom)
    };
}

[[nodiscard]] inline D2D1_RECT_F Inflate(D2D1_RECT_F r, float d) noexcept {
    return { r.left - d, r.top - d, r.right + d, r.bottom + d };
}

[[nodiscard]] inline D2D1_RECT_F Offset(D2D1_RECT_F r, float dx, float dy) noexcept {
    return { r.left + dx, r.top + dy, r.right + dx, r.bottom + dy };
}

// ── DPI / Coordinate conversion ───────────────────────────────────────────────
[[nodiscard]] inline D2D1_POINT_2F DipToPhysical(D2D1_POINT_2F pt, float dpr) noexcept {
    return { pt.x * dpr, pt.y * dpr };
}

[[nodiscard]] inline D2D1_POINT_2F PhysicalToDip(D2D1_POINT_2F pt, float dpr) noexcept {
    return { pt.x / dpr, pt.y / dpr };
}

// ── Easing functions ──────────────────────────────────────────────────────────
[[nodiscard]] inline float EaseInOutCubic(float t) noexcept {
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::powf(-2.0f * t + 2.0f, 3.0f) * 0.5f;
}

[[nodiscard]] inline float EaseOutCubic(float t) noexcept {
    float t1 = 1.0f - t;
    return 1.0f - t1 * t1 * t1;
}

// ── Tile math ─────────────────────────────────────────────────────────────────
static constexpr int TILE_SIZE = 256; // device pixels

[[nodiscard]] constexpr int TileCount(int dimension) noexcept {
    return (dimension + TILE_SIZE - 1) / TILE_SIZE;
}

} // namespace Nighthawk::Math
