#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Theme.hpp
// Entire Nighthawk color palette, fonts, and brush factory.
// All values are constexpr — zero runtime cost.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <cstdint>
#include "ReadingMode.hpp"

namespace Nighthawk::Theme {

// ── Active Mode Profile ───────────────────────────────────────────────────────
// This pointer determines the current biological reading mode.
inline const BioModeProfile* ActiveProfile = &Profiles::SmartInvert;


// ── Dynamic Color Helper ────────────────────────────────────────────────────────
struct DynamicColor {
    D2D1_COLOR_F (*getter)();
    operator D2D1_COLOR_F() const { return getter(); }
};

// ── Backgrounds ───────────────────────────────────────────────────────────────
inline constexpr DynamicColor BG_APP       = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBg; } };
inline constexpr DynamicColor BG_PANEL     = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBg; } };
inline constexpr DynamicColor BG_ELEVATED  = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBg; } };
inline constexpr DynamicColor BG_HOVER     = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeHover; } };
inline constexpr DynamicColor BG_ACTIVE    = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeActive; } };
inline constexpr DynamicColor BG_TOOLTIP   = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBg; } };
inline constexpr DynamicColor BG_VIEWER    = { []()->D2D1_COLOR_F{ return ActiveProfile->viewerBg; } };

// ── Titlebar ──────────────────────────────────────────────────────────────────
inline constexpr DynamicColor TITLEBAR_BG        = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBg; } };
inline constexpr DynamicColor TITLEBAR_INACTIVE  = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBg; } };
inline constexpr DynamicColor CLOSE_HOVER        = { []()->D2D1_COLOR_F{ return {0.8f, 0.2f, 0.2f, 1.0f}; } };
inline constexpr DynamicColor CLOSE_PRESS        = { []()->D2D1_COLOR_F{ return {0.6f, 0.1f, 0.1f, 1.0f}; } };
inline constexpr DynamicColor WIN_BTN_HOVER      = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeHover; } };

// ── Text ──────────────────────────────────────────────────────────────────────
inline constexpr DynamicColor TEXT_PRIMARY   = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeText; } };
inline constexpr DynamicColor TEXT_SECONDARY = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeText; } };
inline constexpr DynamicColor TEXT_DISABLED  = { []()->D2D1_COLOR_F{ D2D1_COLOR_F c = ActiveProfile->chromeText; c.a = 0.5f; return c; } };
inline constexpr DynamicColor TEXT_TITLE     = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeText; } };

// ── Accent ────────────────────────────────────────────────────────────────────
inline constexpr DynamicColor ACCENT        = { []()->D2D1_COLOR_F{ return ActiveProfile->pageHighlight; } };
inline constexpr DynamicColor ACCENT_HOVER  = { []()->D2D1_COLOR_F{ return ActiveProfile->pageHighlight; } };
inline constexpr DynamicColor ACCENT_ACTIVE = { []()->D2D1_COLOR_F{ return ActiveProfile->pageHighlight; } };
inline constexpr DynamicColor ACCENT_DIM    = { []()->D2D1_COLOR_F{ D2D1_COLOR_F c = ActiveProfile->pageHighlight; c.a = 0.2f; return c; } };

// ── Highlights ────────────────────────────────────────────────────────────────
static constexpr D2D1_COLOR_F HIGHLIGHT_YELLOW = {1.0f, 1.0f, 1.0f, 0.15f};
static constexpr D2D1_COLOR_F HIGHLIGHT_PINK   = {1.0f, 1.0f, 1.0f, 0.30f};
static constexpr D2D1_COLOR_F HIGHLIGHT_CYAN   = {1.0f, 1.0f, 1.0f, 0.45f};
static constexpr D2D1_COLOR_F HIGHLIGHT_GREEN  = {1.0f, 1.0f, 1.0f, 0.60f};

// ── Borders ───────────────────────────────────────────────────────────────────
inline constexpr DynamicColor BORDER        = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBorder; } };
inline constexpr DynamicColor BORDER_ACTIVE = { []()->D2D1_COLOR_F{ return ActiveProfile->pageHighlight; } };
inline constexpr DynamicColor BORDER_SUBTLE = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBorder; } };

// ── Scrollbar ─────────────────────────────────────────────────────────────────
inline constexpr DynamicColor SCROLLBAR_TRACK = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBg; } };
inline constexpr DynamicColor SCROLLBAR_THUMB = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeBorder; } };
inline constexpr DynamicColor SCROLLBAR_HOVER = { []()->D2D1_COLOR_F{ return ActiveProfile->chromeHover; } };

// ── Page shadow / document drop shadow ───────────────────────────────────────
static constexpr D2D1_COLOR_F PAGE_SHADOW   = {0.0f, 0.0f, 0.0f, 0.50f};
inline constexpr DynamicColor PAGE_BG_DARK  = { []()->D2D1_COLOR_F{ return ActiveProfile->pageBg; } };
static constexpr D2D1_COLOR_F PAGE_BG_LIGHT = {1.000f, 1.000f, 1.000f, 1.0f};

// ── Annotations ──────────────────────────────────────────────────────────────
static constexpr D2D1_COLOR_F INK_DEFAULT    = {1.0f, 1.0f, 1.0f, 0.80f};
static constexpr D2D1_COLOR_F STICKY_BG      = {0.0f, 0.0f, 0.0f, 0.95f};
static constexpr D2D1_COLOR_F STICKY_BORDER  = {1.0f, 1.0f, 1.0f, 0.60f};

// ══════════════════════════════════════════════════════════════════════════════
// LAYOUT METRICS (logical pixels, DPI-independent)
// ══════════════════════════════════════════════════════════════════════════════
static constexpr float TITLEBAR_H    = 40.0f;
static constexpr float TOOLBAR_H     = 52.0f;
static constexpr float STATUSBAR_H   = 30.0f;
static constexpr float SIDEBAR_W     = 280.0f;
static constexpr float NOTES_W       = 340.0f;
static constexpr float SPLITTER_W    = 5.0f;
static constexpr float TAB_H         = 36.0f;
static constexpr float SIDEBAR_TAB_H = 44.0f;
static constexpr float CORNER_R      = 6.0f;  // Border radius for buttons/cards
static constexpr float PAGE_GAP      = 20.0f; // Gap between pages in continuous scroll
static constexpr float PAGE_MARGIN   = 28.0f; // Outer margin around page stack

// ══════════════════════════════════════════════════════════════════════════════
// FONT DEFINITIONS
// ══════════════════════════════════════════════════════════════════════════════
static constexpr float FONT_SIZE_TINY   = 11.0f; // Status, tooltips
static constexpr float FONT_SIZE_SMALL  = 13.0f; // Labels
static constexpr float FONT_SIZE_BODY   = 15.0f; // Normal text
static constexpr float FONT_SIZE_MEDIUM = 18.0f; // Headings, toolbar
static constexpr float FONT_SIZE_LARGE  = 22.0f; // Panel titles
static constexpr float FONT_SIZE_TITLE  = 28.0f; // Splash / dialogs

static constexpr const wchar_t* FONT_FAMILY_PRIMARY   = L"D-DIN";
static constexpr const wchar_t* FONT_FAMILY_FALLBACK  = L"Arial";
static constexpr const wchar_t* FONT_FAMILY_MONO      = L"D-DIN";
static constexpr const wchar_t* FONT_FAMILY_MONO_FB   = L"Arial";
static constexpr const wchar_t* FONT_FAMILY_ICON      = L"Segoe MDL2 Assets";
static constexpr const wchar_t* FONT_FAMILY_ICON_FB   = L"Segoe Fluent Icons";

// ══════════════════════════════════════════════════════════════════════════════
// ANIMATION TIMINGS (seconds)
// ══════════════════════════════════════════════════════════════════════════════
static constexpr float ANIM_HOVER        = 0.10f; // Hover highlight fade
static constexpr float ANIM_PANEL_SLIDE  = 0.22f; // Panel slide in/out
static constexpr float ANIM_DARK_MODE    = 0.20f; // Dark mode transition
static constexpr float ANIM_PAGE_FLIP    = 0.15f; // Zoom level change fade
static constexpr float ANIM_SCROLL       = 0.08f; // Inertia decay

// ══════════════════════════════════════════════════════════════════════════════
// HELPER — Make transparent version
// ══════════════════════════════════════════════════════════════════════════════
[[nodiscard]] static constexpr D2D1_COLOR_F WithAlpha(D2D1_COLOR_F c, float a) noexcept {
    return { c.r, c.g, c.b, a };
}

} // namespace Nighthawk::Theme
