#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — TitleBar.hpp
// Custom non-client titlebar: app icon + title + window buttons.
// Handles WM_NCCALCSIZE, WM_NCHITTEST, minimize/maximize/close.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>

#include "Theme.hpp"
#include "../render/D2DContext.hpp"
#include "../utils/Math.hpp"

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

class TitleBar {
public:
    TitleBar() noexcept = default;
    ~TitleBar()         { Release(); }

    // Call after D2DContext is created
    HRESULT Init(D2DContext* ctx, HWND hwnd) noexcept;
    void    Release() noexcept;

    // Paint in device pixels
    void Paint(ID2D1DeviceContext* ctx,
               float physicalW,   // full window width in device px
               bool  isActive,    // window activation state
               bool  isMaximized) noexcept;

    // Sizing / DPI
    void OnResize(float physicalW, float dpr) noexcept;

    // Input: return LRESULT or -1 if not handled
    LRESULT HitTest(HWND hwnd, LPARAM lParam, bool isMaximized) noexcept;
    LRESULT OnNcCalcSize(HWND hwnd, WPARAM w, LPARAM l) noexcept;

    // Mouse events (in screen coords)
    bool OnLButtonDown(HWND hwnd, POINT pt) noexcept;
    bool OnLButtonUp  (HWND hwnd, POINT pt) noexcept;
    bool OnMouseMove  (HWND hwnd, POINT pt) noexcept;
    void OnMouseLeave () noexcept;

    // Returns height of custom titlebar in DEVICE pixels
    [[nodiscard]] float HeightPx() const noexcept { return m_heightPx; }

    // Returns height in LOGICAL pixels for layout
    [[nodiscard]] float HeightDip() const noexcept {
        return m_dpr > 0.0f ? m_heightPx / m_dpr : Theme::TITLEBAR_H;
    }

private:
    enum class WinButton { None, Minimize, Maximize, Close };

    // Button layout helpers
    [[nodiscard]] D2D1_RECT_F BtnRect(WinButton btn) const noexcept;
    [[nodiscard]] WinButton   HitButton(POINT screenPt) const noexcept;
    void DrawButton(ID2D1DeviceContext* ctx, WinButton btn,
                    bool hovered, bool pressed) noexcept;

    D2DContext*             m_ctx        = nullptr;
    HWND                    m_hwnd       = nullptr;

    ComPtr<IDWriteTextFormat> m_titleFmt;
    ComPtr<IDWriteTextFormat> m_iconFmt;

    float m_physicalW = 0.0f;
    float m_heightPx  = 0.0f;
    float m_dpr       = 1.0f;

    WinButton m_hoveredBtn = WinButton::None;
    WinButton m_pressedBtn = WinButton::None;

    // Button dimensions (device px)
    static constexpr float BTN_W = 52.0f; // logical 52 * dpr in px
    static constexpr float ICON_SIZE = 18.0f;
    static constexpr float ICON_MARGIN = 14.0f;
};

} // namespace Nighthawk
