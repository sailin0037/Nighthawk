#pragma once

#include <cmath>
#include "ColorTypes.hpp"

namespace Nighthawk::Math {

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

[[nodiscard]] inline RgbaColor LerpColor(RgbaColor a, RgbaColor b, float t) noexcept {
    return {
        Lerp(a.r, b.r, t),
        Lerp(a.g, b.g, t),
        Lerp(a.b, b.b, t),
        Lerp(a.a, b.a, t)
    };
}

[[nodiscard]] inline RgbaColor Lerp(RgbaColor a, RgbaColor b, float t) noexcept {
    return LerpColor(a, b, t);
}

[[nodiscard]] inline RgbaColor WithAlpha(RgbaColor c, float a) noexcept {
    return { c.r, c.g, c.b, a };
}

[[nodiscard]] inline float SRGBToLinear(float c) noexcept {
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

[[nodiscard]] inline float LinearToSRGB(float c) noexcept {
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

} // namespace Nighthawk::Math
