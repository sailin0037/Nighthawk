#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — ModePicker.hpp
// Dropdown UI for selecting the biological reading modes.
// ═══════════════════════════════════════════════════════════════════════════════
#include <windows.h>
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <functional>
#include <vector>
#include <string>

#include "ReadingMode.hpp"
#include "../render/D2DContext.hpp"

namespace Nighthawk {

using Microsoft::WRL::ComPtr;

class ModePicker {
public:
    HRESULT Init(D2DContext* ctx, HWND hwnd) noexcept;
    void    Release() noexcept;

    // Show/hide anchored to a toolbar button rect
    void    Show(D2D1_RECT_F anchorRect, float dpr) noexcept;
    void    Hide() noexcept;
    bool    IsVisible() const noexcept { return m_visible; }

    // Check if point is inside the dropdown bounds (for click-away dismissal)
    bool    Contains(POINT pt) const noexcept;

    // Paint (called from Window::OnPaint when visible)
    void    Paint(ID2D1DeviceContext* ctx) noexcept;

    // Input handling (returns true if handled)
    bool    OnLButtonDown(POINT pt) noexcept;
    bool    OnMouseMove(POINT pt) noexcept;
    bool    OnMouseWheel(int delta) noexcept;
    bool    OnKeyDown(UINT vk) noexcept;

    // Callbacks
    std::function<void(ReadingMode)> onModeSelected;

private:
    struct RowLayout {
        D2D1_RECT_F rect;
        ReadingMode mode;
        bool isHeader;
    };

    void    UpdateLayout() noexcept;
    int     HitRow(POINT pt) const noexcept;
    void    PaintRow(ID2D1DeviceContext* ctx, const RowLayout& row, bool hovered, bool active) noexcept;
    void    PaintHeader(ID2D1DeviceContext* ctx, const RowLayout& row, bool hovered) noexcept;
    void    PaintColorSwatch(ID2D1DeviceContext* ctx, D2D1_RECT_F rect, const BioModeProfile* profile) noexcept;

    D2DContext*  m_ctx     = nullptr;
    HWND         m_hwnd    = nullptr;
    bool         m_visible = false;

    D2D1_RECT_F  m_rect    = {};
    float        m_dpr     = 1.0f;
    float        m_scrollY = 0.0f;
    float        m_contentHeight = 0.0f;
    int          m_hovered = -1;
    bool         m_classicExpanded = false;

    std::vector<RowLayout> m_rows;

    ComPtr<IDWriteTextFormat> m_nameFmt;
    ComPtr<IDWriteTextFormat> m_descFmt;
    ComPtr<IDWriteTextFormat> m_iconFmt;
    ComPtr<IDWriteTextFormat> m_headerFmt;
    ComPtr<ID2D1SolidColorBrush> m_brush;

    // Layout constants
    static constexpr float DROPDOWN_WIDTH = 340.0f;
    static constexpr float ROW_HEIGHT_BIO = 52.0f;
    static constexpr float ROW_HEIGHT_CLASSIC = 36.0f;
    static constexpr float HEADER_HEIGHT = 40.0f;
};

} // namespace Nighthawk
