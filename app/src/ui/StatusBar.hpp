#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — StatusBar.hpp
// 24px info strip: page, zoom, filter mode, file size, encoding.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <cstdint>

#include "Theme.hpp"
#include "../render/D2DContext.hpp"

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

struct StatusBarState {
    int          currentPage   = 0;
    int          totalPages    = 0;
    float        zoomLevel     = 1.0f;
    const wchar_t* filterName  = L"Smart Invert";
    uint64_t     fileSizeBytes = 0;    // 0 = no file
    const wchar_t* encoding    = L"UTF-8";
    double       renderMs      = 0.0;  // last frame time
    float        fps           = 60.0f;
    int          noteCount     = 0;    // Number of notes on current document
};

class StatusBar {
public:
    StatusBar() noexcept  = default;
    ~StatusBar()          { Release(); }

    HRESULT Init(D2DContext* ctx, HWND hwnd) noexcept;
    void    Release() noexcept;
    void    OnResize(float physicalW, float dpr) noexcept;

    // Paint at bottom of window. offsetY = top of status bar in device pixels.
    void Paint(ID2D1DeviceContext* ctx, float offsetY,
               const StatusBarState& state) noexcept;

    [[nodiscard]] float HeightDip() const noexcept { return Theme::STATUSBAR_H; }

private:
    void DrawSegment(ID2D1DeviceContext* ctx,
                     float& x, float maxX, float offsetY,
                     const wchar_t* text, D2D1_COLOR_F color,
                     bool separator = true) noexcept;

    D2DContext*               m_ctx     = nullptr;
    HWND                      m_hwnd    = nullptr;
    ComPtr<IDWriteTextFormat> m_fmt;

    float m_physicalW = 0.0f;
    float m_dpr       = 1.0f;
};

} // namespace Nighthawk
