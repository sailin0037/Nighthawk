#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — ReadingMode.hpp
// Defines the biological reading modes, legacy modes, and the UI color profiles.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <cstdint>

namespace Nighthawk {

enum class ReadingMode : uint8_t {
    // ── Biological Modes ─────────────────────────
    Forest     = 0,   // 🌿 Deep Focus
    Campfire   = 1,   // 🔥 Night Reading
    Hunter     = 2,   // 🩸 Maximum Alertness
    Savanna    = 3,   // ☀️ Memory Retention
    Ocean      = 4,   // 🌊 Creative Thinking
    Predator   = 5,   // 🌑 Night Vision
    Autumn     = 6,   // 🍂 Warm Comfort
    Glacier    = 7,   // 🧊 Clinical Clarity
    Twilight   = 8,   // 🌅 Evening Transition
    Synapse    = 9,   // 🧠 Max Cognitive Load

    // ── Legacy / Utility ─────────────────────────
    SmartInvert = 10,
    FullInvert  = 11,
    Sepia       = 12,
    Original    = 13,

    COUNT       = 14
};

struct BioModeProfile {
    // ── Identity ─────────────────────────────────
    const wchar_t*  name;           // "Forest", "Campfire", etc.
    const wchar_t*  icon;           // Segoe MDL2 icon codepoint
    const wchar_t*  description;    // Short subtitle description

    // ── Document Colors (page content filtering) ─
    D2D1_COLOR_F    pageBg;         // Replaces white paper
    D2D1_COLOR_F    pageText;       // Replaces black text
    D2D1_COLOR_F    pageHighlight;  // Text selection / search highlight

    // ── App Chrome Colors ────────────────────────
    D2D1_COLOR_F    chromeBg;       // Toolbar, titlebar, statusbar background
    D2D1_COLOR_F    chromeBorder;   // Separator lines, borders
    D2D1_COLOR_F    chromeText;     // Toolbar icons, labels
    D2D1_COLOR_F    chromeHover;    // Button hover state
    D2D1_COLOR_F    chromeActive;   // Toggle-on state

    // ── Viewer Area ──────────────────────────────
    D2D1_COLOR_F    viewerBg;       // Canvas background around pages

    // ── Metadata ─────────────────────────────────
    bool            isDark;         // Is this a dark-background mode?
    bool            isLegacy;       // Is this a classic rendering mode?
};

namespace Profiles {

    // Helper to construct colors from hex quickly
    constexpr D2D1_COLOR_F Hex(uint32_t rgb, float a = 1.0f) {
        return {
            ((rgb >> 16) & 0xFF) / 255.0f,
            ((rgb >> 8) & 0xFF) / 255.0f,
            (rgb & 0xFF) / 255.0f,
            a
        };
    }

    // ── The 10 Biological Modes ──────────────────────────────────────────────────

    inline constexpr BioModeProfile Forest = {
        L"Forest", L"\uE8B1", L"Deep focus reading",
        Hex(0xE8F0E4), Hex(0x1A2E1A), Hex(0xFFD700, 0.35f), // Page
        Hex(0x1A2E1A), Hex(0x2A402A), Hex(0xC8DCC0), Hex(0x284228), Hex(0x355435), // Chrome
        Hex(0x2A3E2A), // Viewer
        false, false
    };

    inline constexpr BioModeProfile Campfire = {
        L"Campfire", L"\uEA15", L"Night reading (zero blue light)",
        Hex(0x1C1410), Hex(0xD4A96A), Hex(0xE8803A, 0.30f),
        Hex(0x0E0A08), Hex(0x2A1C14), Hex(0xD4A96A), Hex(0x1F150F), Hex(0x2F2016),
        Hex(0x100C08),
        true, false
    };

    inline constexpr BioModeProfile Hunter = {
        L"Hunter", L"\uE7B3", L"Maximum alertness and detail",
        Hex(0xF5F0EB), Hex(0x2D0A0A), Hex(0xE53935, 0.25f),
        Hex(0x2D0A0A), Hex(0x4D1818), Hex(0xE8C8C0), Hex(0x3D1212), Hex(0x501C1C),
        Hex(0x3D1A1A),
        false, false
    };

    inline constexpr BioModeProfile Savanna = {
        L"Savanna", L"\uE706", L"Memory retention and active study",
        Hex(0xFDF6E3), Hex(0x3B2F1E), Hex(0xFFE135, 0.40f),
        Hex(0x3B2F1E), Hex(0x5A4A33), Hex(0xF0E0C0), Hex(0x4D3F2A), Hex(0x604F38),
        Hex(0x4B3F2E),
        false, false
    };

    inline constexpr BioModeProfile Ocean = {
        L"Ocean", L"\uE81D", L"Creative and divergent thinking",
        Hex(0xE8EEF2), Hex(0x1A2744), Hex(0x26A69A, 0.30f),
        Hex(0x1A2744), Hex(0x2E4166), Hex(0xB8D0E8), Hex(0x263859), Hex(0x334B75),
        Hex(0x2A3754),
        false, false
    };

    inline constexpr BioModeProfile Predator = {
        L"Predator", L"\uE793", L"Total darkness (preserves night vision)",
        Hex(0x000000), Hex(0xCC3333), Hex(0x8B0000, 0.35f),
        Hex(0x000000), Hex(0x220000), Hex(0xCC3333), Hex(0x1A0000), Hex(0x330000),
        Hex(0x000000),
        true, false
    };

    inline constexpr BioModeProfile Autumn = {
        L"Autumn", L"\uE8B7", L"Warm comfort (book-like feel)",
        Hex(0xF5E6D3), Hex(0x2C1810), Hex(0xE07B39, 0.30f),
        Hex(0x2C1810), Hex(0x4A2C20), Hex(0xE8D0B8), Hex(0x3D2418), Hex(0x543224),
        Hex(0x3C2820),
        false, false
    };

    inline constexpr BioModeProfile Glacier = {
        L"Glacier", L"\uE9C8", L"Clinical precision and clarity",
        Hex(0xF0F4F8), Hex(0x1A1A2E), Hex(0x4FC3F7, 0.25f),
        Hex(0x1A1A2E), Hex(0x2C2C4A), Hex(0xC0D0E8), Hex(0x262640), Hex(0x343455),
        Hex(0x2A2A3E),
        false, false
    };

    inline constexpr BioModeProfile Twilight = {
        L"Twilight", L"\uE7E8", L"Evening wind-down",
        Hex(0x1E2A3A), Hex(0xF0D9B5), Hex(0xDAA520, 0.30f),
        Hex(0x141E28), Hex(0x26384A), Hex(0xF0D9B5), Hex(0x1A2836), Hex(0x223548),
        Hex(0x1A2430),
        true, false
    };

    inline constexpr BioModeProfile Synapse = {
        L"Synapse", L"\uEA80", L"Peak cognitive load capacity",
        Hex(0x2A2520), Hex(0xF5F0E8), Hex(0xC6FF00, 0.25f),
        Hex(0x1A1510), Hex(0x3D342C), Hex(0xF5F0E8), Hex(0x261F1A), Hex(0x332B25),
        Hex(0x201B18),
        true, false
    };

    // ── The 4 Legacy Modes ───────────────────────────────────────────────────────
    // These profiles map to the classic rendering logic but provide chrome colors.

    inline constexpr BioModeProfile SmartInvert = {
        L"Smart Invert", L"\uE793", L"Intelligent dark mode",
        Hex(0x0D0D0F), Hex(0xE0E0E6), Hex(0x4FC3F7, 0.45f),
        Hex(0x000000), Hex(0x3A3A3F), Hex(0xFFFFFF), Hex(0x141414), Hex(0x1F1F1F),
        Hex(0x000000),
        true, true
    };

    inline constexpr BioModeProfile FullInvert = {
        L"Full Invert", L"\uE7E5", L"Classic mathematical invert",
        Hex(0x000000), Hex(0xFFFFFF), Hex(0xFFFFFF, 0.30f),
        Hex(0x000000), Hex(0x3A3A3F), Hex(0xFFFFFF), Hex(0x141414), Hex(0x1F1F1F),
        Hex(0x000000),
        true, true
    };

    inline constexpr BioModeProfile Sepia = {
        L"Sepia", L"\uE703", L"Warm photo filter",
        Hex(0xF4ECD8), Hex(0x433422), Hex(0xE07B39, 0.30f),
        Hex(0x2C1810), Hex(0x4A2C20), Hex(0xE8D0B8), Hex(0x3D2418), Hex(0x543224),
        Hex(0x3C2820),
        false, true
    };

    inline constexpr BioModeProfile Original = {
        L"Original", L"\uE706", L"Unmodified document",
        Hex(0xFFFFFF), Hex(0x000000), Hex(0xFFD700, 0.40f),
        Hex(0xF0F0F0), Hex(0xD0D0D0), Hex(0x111111), Hex(0xE0E0E0), Hex(0xD0D0D0),
        Hex(0xE0E0E0),
        false, true
    };

    inline const BioModeProfile* GetProfile(ReadingMode mode) {
        switch (mode) {
            case ReadingMode::Forest:      return &Forest;
            case ReadingMode::Campfire:    return &Campfire;
            case ReadingMode::Hunter:      return &Hunter;
            case ReadingMode::Savanna:     return &Savanna;
            case ReadingMode::Ocean:       return &Ocean;
            case ReadingMode::Predator:    return &Predator;
            case ReadingMode::Autumn:      return &Autumn;
            case ReadingMode::Glacier:     return &Glacier;
            case ReadingMode::Twilight:    return &Twilight;
            case ReadingMode::Synapse:     return &Synapse;
            case ReadingMode::SmartInvert: return &SmartInvert;
            case ReadingMode::FullInvert:  return &FullInvert;
            case ReadingMode::Sepia:       return &Sepia;
            case ReadingMode::Original:    return &Original;
            default:                       return &SmartInvert;
        }
    }

} // namespace Profiles
} // namespace Nighthawk
