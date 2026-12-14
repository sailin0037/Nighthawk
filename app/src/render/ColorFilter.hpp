#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — ColorFilter.hpp
// High-performance dark-mode filter implementation.
// Supports 10 BioModes and 4 legacy modes.
// Provides both CPU raster filtering and GPU shader integration.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include "../ui/Theme.hpp"
#include "../utils/Math.hpp"

namespace Nighthawk {

class ColorFilter {
public:
    static constexpr float LUMINANCE_THRESHOLD = 0.65f;
    static constexpr float IMAGE_PRESERVE      = 0.85f;

    static constexpr D2D1_COLOR_F BG_DARK     = Profiles::SmartInvert.pageBg;
    static constexpr D2D1_COLOR_F BG_PAPER    = { 0.120f, 0.120f, 0.140f, 1.0f }; // #1F1F24
    static constexpr D2D1_COLOR_F TEXT_DIM    = { 0.450f, 0.450f, 0.480f, 1.0f };
    static constexpr D2D1_COLOR_F TEXT_BRIGHT = { 0.880f, 0.880f, 0.900f, 1.0f }; // #E0E0E6

    // Transforms an sRGB color (0-1 range) based on a BioModeProfile
    [[nodiscard]] static D2D1_COLOR_F ApplyBioMode(D2D1_COLOR_F in, const BioModeProfile* profile, ReadingMode mode) noexcept {
        if (!profile || mode == ReadingMode::Original) return in;

        // Linear light
        float lr = Math::SRGBToLinear(in.r);
        float lg = Math::SRGBToLinear(in.g);
        float lb = Math::SRGBToLinear(in.b);
        float lum = 0.2126f * lr + 0.7152f * lg + 0.0722f * lb;

        // Neutral antialiasing pixels have equal sRGB channels. Keep color
        // preservation out of that ramp so glyph edges stay in the mode's palette.
        const float chroma = std::max({ in.r, in.g, in.b }) - std::min({ in.r, in.g, in.b });
        const float preserve = Math::Saturate((chroma - 0.05f) * 3.0f);

        if (profile->isLegacy) {
            D2D1_COLOR_F outLinear = in;

            if (mode == ReadingMode::SmartInvert) {
                if (lum > LUMINANCE_THRESHOLD) {
                    float t = Math::Clamp((lum - LUMINANCE_THRESHOLD) / (1.0f - LUMINANCE_THRESHOLD), 0.0f, 1.0f);
                    D2D1_COLOR_F linPaper = { Math::SRGBToLinear(BG_PAPER.r), Math::SRGBToLinear(BG_PAPER.g), Math::SRGBToLinear(BG_PAPER.b), 1.0f };
                    D2D1_COLOR_F linDark  = { Math::SRGBToLinear(BG_DARK.r), Math::SRGBToLinear(BG_DARK.g), Math::SRGBToLinear(BG_DARK.b), 1.0f };
                    outLinear = Math::Lerp(linPaper, linDark, t);
                } else {
                    float t = Math::Clamp(lum / LUMINANCE_THRESHOLD, 0.0f, 1.0f);
                    D2D1_COLOR_F linBright = { Math::SRGBToLinear(TEXT_BRIGHT.r), Math::SRGBToLinear(TEXT_BRIGHT.g), Math::SRGBToLinear(TEXT_BRIGHT.b), 1.0f };
                    D2D1_COLOR_F linDim    = { Math::SRGBToLinear(TEXT_DIM.r), Math::SRGBToLinear(TEXT_DIM.g), Math::SRGBToLinear(TEXT_DIM.b), 1.0f };
                    outLinear = Math::Lerp(linBright, linDim, t);
                }

                if (preserve > 0.0f) {
                    outLinear = Math::Lerp(outLinear, { lr, lg, lb, in.a }, preserve * IMAGE_PRESERVE);
                }
            }
            else if (mode == ReadingMode::FullInvert) {
                outLinear.r = 1.0f - lr;
                outLinear.g = 1.0f - lg;
                outLinear.b = 1.0f - lb;
            }
            else if (mode == ReadingMode::Sepia) {
                D2D1_COLOR_F linSepiaBg   = { Math::SRGBToLinear(0.957f), Math::SRGBToLinear(0.925f), Math::SRGBToLinear(0.847f), 1.0f }; // #F4ECD8
                D2D1_COLOR_F linSepiaText = { Math::SRGBToLinear(0.263f), Math::SRGBToLinear(0.204f), Math::SRGBToLinear(0.133f), 1.0f }; // #433422

                float t = Math::Clamp(lum, 0.0f, 1.0f);
                outLinear.r = Math::Lerp(linSepiaText.r, linSepiaBg.r, t);
                outLinear.g = Math::Lerp(linSepiaText.g, linSepiaBg.g, t);
                outLinear.b = Math::Lerp(linSepiaText.b, linSepiaBg.b, t);

                if (preserve > 0.0f) {
                    outLinear = Math::Lerp(outLinear,
                        { lr * linSepiaBg.r, lg * linSepiaBg.g, lb * linSepiaBg.b, in.a }, preserve);
                }
            }

            return {
                Math::LinearToSRGB(Math::Clamp(outLinear.r, 0.0f, 1.0f)),
                Math::LinearToSRGB(Math::Clamp(outLinear.g, 0.0f, 1.0f)),
                Math::LinearToSRGB(Math::Clamp(outLinear.b, 0.0f, 1.0f)),
                in.a
            };
        }

        // BioMode logic (lum map from pageText to pageBg)
        D2D1_COLOR_F linText = { Math::SRGBToLinear(profile->pageText.r), Math::SRGBToLinear(profile->pageText.g), Math::SRGBToLinear(profile->pageText.b), 1.0f };
        D2D1_COLOR_F linBg   = { Math::SRGBToLinear(profile->pageBg.r), Math::SRGBToLinear(profile->pageBg.g), Math::SRGBToLinear(profile->pageBg.b), 1.0f };

        D2D1_COLOR_F outLinear = Math::Lerp(linText, linBg, Math::Clamp(lum, 0.0f, 1.0f));

        // Preserve saturation for colored elements (charts, images)
        if (preserve > 0.0f) {
            outLinear = Math::Lerp(outLinear, { lr, lg, lb, in.a }, preserve * IMAGE_PRESERVE);
        }

        return {
            Math::LinearToSRGB(Math::Clamp(outLinear.r, 0.0f, 1.0f)),
            Math::LinearToSRGB(Math::Clamp(outLinear.g, 0.0f, 1.0f)),
            Math::LinearToSRGB(Math::Clamp(outLinear.b, 0.0f, 1.0f)),
            in.a
        };
    }

    // High-throughput    // Applies the given biological mode profile to an entire BGRA pixel buffer.
    static void FilterBGRA(uint8_t* pixels, int width, int height, int stride, const BioModeProfile* profile, ReadingMode mode) noexcept;
};

} // namespace Nighthawk
