#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Toolbar.hpp
// 40px icon-command bar. Stateless rendering from external state.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <functional>
#include <vector>
#include <string>

#include "Theme.hpp"
#include "ReadingMode.hpp"
#include "../render/D2DContext.hpp"

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

// ── Filter / dark mode state (exposed to toolbar) ────────────────────────────
// Removed DarkModeFilter enum

struct ToolbarState {
    bool  hasDocument    = false;
    int   currentPage    = 0;
    int   totalPages     = 0;
    float zoomLevel      = 1.0f;  // 1.0 = 100%
    bool  sidebarVisible = true;
    bool  notesVisible   = false;
    ReadingMode readingMode = ReadingMode::SmartInvert;
};

class Toolbar {
public:
    Toolbar() noexcept = default;
    ~Toolbar()         { Release(); }

    HRESULT Init(D2DContext* ctx, HWND hwnd) noexcept;
    void    Release() noexcept;
    void    OnResize(float physicalW, float dpr) noexcept;

    // Paint in device pixels. offsetY = top of toolbar (below titlebar) in device px.
    void Paint(ID2D1DeviceContext* ctx, float offsetY, bool /*isActive*/,
               const ToolbarState& state) noexcept;

    // Input (logical coords from WM_LBUTTONDOWN)
    bool OnLButtonDown(POINT logicalPt, ToolbarState& state) noexcept;
    bool OnLButtonUp  (POINT logicalPt, ToolbarState& state) noexcept;
    bool OnMouseMove  (POINT logicalPt, ToolbarState& state) noexcept;
    void OnMouseLeave () noexcept;

    // Callbacks
    std::function<void()>           onOpenFile;
    std::function<void(float)>      onZoom;         // new zoom level
    std::function<void(D2D1_RECT_F)> onModePickerToggle;
    std::function<void()>           onToggleSidebar;
    std::function<void()>           onToggleNotes;
    std::function<void()>           onSettings;

    [[nodiscard]] float HeightDip() const noexcept { return Theme::TOOLBAR_H; }

private:
    struct Button {
        const wchar_t* icon;
        const wchar_t* tooltip;
        bool           isToggle;
        bool           separator; // draw separator before this button
    };

    static constexpr Button s_buttons[] = {
        { L"\uE8E5", L"Open File (Ctrl+O)",        false, false }, // 📂
        { L"\uE76B", L"Previous Page",              false, true  }, // ←
        { L"\uE76C", L"Next Page",                  false, false }, // →
        { L"\uE71F", L"Zoom Out (Ctrl+-)",          false, true  }, // 🔍-
        { L"\uE8A3", L"Zoom In (Ctrl++)",           false, false }, // 🔍+
        { L"\uE73F", L"Fit Width (Ctrl+0)",         false, false }, // ⤢
        { L"\uE793", L"Reading Modes",              false, true  }, // Current mode icon
        { L"\uE70B", L"Toggle Sidebar",             true,  true  }, // ☰
        { L"\uE7C3", L"Notes Panel",                true,  false }, // 📝
        { L"\uE713", L"Settings",                   false, true  }, // ⚙
    };
    static constexpr int BTN_COUNT = static_cast<int>(sizeof(s_buttons) / sizeof(s_buttons[0]));

    enum BtnIdx {
        BTN_OPEN = 0, BTN_PREV, BTN_NEXT,
        BTN_ZOOM_OUT, BTN_ZOOM_IN, BTN_FIT_WIDTH,
        BTN_DARK_MODE, BTN_SIDEBAR, BTN_NOTES, BTN_SETTINGS
    };

    [[nodiscard]] D2D1_RECT_F ButtonRect(int idx, float physW, float offsetY) const noexcept;
    [[nodiscard]] int HitButton(POINT logicalPt) const noexcept;
    void DrawBtn(ID2D1DeviceContext* ctx, int idx,
                 bool hovered, bool active, float offsetY) noexcept;

    D2DContext*               m_ctx       = nullptr;
    HWND                      m_hwnd      = nullptr;
    ComPtr<IDWriteTextFormat> m_iconFmt;
    ComPtr<IDWriteTextFormat> m_tooltipFmt;

    float m_physicalW = 0.0f;
    float m_dpr       = 1.0f;
    float m_offsetY   = 0.0f;  // in device px, set at paint time

    int   m_hoveredBtn = -1;
    int   m_pressedBtn = -1;
};

} // namespace Nighthawk
