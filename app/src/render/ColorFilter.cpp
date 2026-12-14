// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — ColorFilter.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "ColorFilter.hpp"

namespace Nighthawk {

void ColorFilter::FilterBGRA(uint8_t* pixels, int width, int height, int stride, const BioModeProfile* profile, ReadingMode mode) noexcept {
    if (!profile || mode == ReadingMode::Original || !pixels) return;

    // Direct-mapped cache for recently computed colors (highly effective for PDFs which are mostly solid bg/text)
    struct CacheEntry {
        uint32_t inColor;
        uint32_t outColor;
    };
    constexpr int CACHE_SIZE = 4096;
    constexpr int CACHE_MASK = CACHE_SIZE - 1;
    // Zero is a valid initial entry: transparent black maps to transparent black.
    // Opaque white must go through the filter even on the first lookup.
    CacheEntry cache[CACHE_SIZE] = {};

    for (int y = 0; y < height; ++y) {
        uint32_t* row32 = reinterpret_cast<uint32_t*>(pixels + y * stride);
        for (int x = 0; x < width; ++x) {
            uint32_t c32 = row32[x];

            // Simple hash for cache key
            uint32_t key = (c32 ^ (c32 >> 16) ^ (c32 >> 8)) & CACHE_MASK;

            if (cache[key].inColor == c32) {
                row32[x] = cache[key].outColor;
            } else {
                uint8_t b = (c32 >> 0) & 0xFF;
                uint8_t g = (c32 >> 8) & 0xFF;
                uint8_t r = (c32 >> 16) & 0xFF;
                uint8_t a = (c32 >> 24) & 0xFF;

                float alpha = a / 255.0f;
                float invA = (alpha > 0.0f) ? 1.0f / alpha : 0.0f;

                D2D1_COLOR_F in = { (r / 255.0f) * invA, (g / 255.0f) * invA, (b / 255.0f) * invA, alpha };
                D2D1_COLOR_F out = ApplyBioMode(in, profile, mode);

                float out_a = out.a * 255.0f;
                uint8_t outB = static_cast<uint8_t>(std::clamp(out.b * out_a, 0.0f, 255.0f) + 0.5f);
                uint8_t outG = static_cast<uint8_t>(std::clamp(out.g * out_a, 0.0f, 255.0f) + 0.5f);
                uint8_t outR = static_cast<uint8_t>(std::clamp(out.r * out_a, 0.0f, 255.0f) + 0.5f);

                uint32_t outC32 = (static_cast<uint32_t>(a) << 24) | (outR << 16) | (outG << 8) | outB;
                row32[x] = outC32;

                cache[key].inColor = c32;
                cache[key].outColor = outC32;
            }
        }
    }
}

} // namespace Nighthawk
