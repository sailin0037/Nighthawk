// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — TitleBar.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "TitleBar.hpp"
#include "../utils/Log.hpp"
#include "../utils/Math.hpp"
#include <windowsx.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")

namespace Nighthawk {

HRESULT TitleBar::Init(D2DContext* ctx, HWND hwnd) noexcept {
    m_ctx  = ctx;
    m_hwnd = hwnd;

    HRESULT hr = ctx->GetTextFormat(Theme::FONT_SIZE_BODY,
                                    DWRITE_FONT_WEIGHT_SEMI_BOLD,
                                    m_titleFmt.GetAddressOf());
    if (SUCCEEDED(hr) && m_titleFmt) {
        m_titleFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_titleFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    hr = ctx->GetTextFormat(Theme::FONT_SIZE_BODY,
                             DWRITE_FONT_WEIGHT_NORMAL,
                             m_iconFmt.GetAddressOf());
    if (SUCCEEDED(hr) && m_iconFmt) {
        m_iconFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_iconFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    float dpr      = ctx->Metrics().dpr;
    m_dpr          = dpr;
    m_heightPx     = Theme::TITLEBAR_H * dpr;

    RECT rc = {};
    GetClientRect(hwnd, &rc);
    m_physicalW = static_cast<float>(rc.right);

    return S_OK;
}

void TitleBar::Release() noexcept {
    m_titleFmt.Reset();
    m_iconFmt.Reset();
    m_ctx  = nullptr;
    m_hwnd = nullptr;
}

void TitleBar::OnResize(float physicalW, float dpr) noexcept {
    m_physicalW = physicalW;
    m_dpr       = dpr;
    m_heightPx  = Theme::TITLEBAR_H * dpr;
}

D2D1_RECT_F TitleBar::BtnRect(WinButton btn) const noexcept {
    float w = BTN_W * m_dpr;
    float h = m_heightPx;

    switch (btn) {
        case WinButton::Close:    return { m_physicalW - w,       0.0f, m_physicalW,       h };
        case WinButton::Maximize: return { m_physicalW - w*2.0f,  0.0f, m_physicalW - w,   h };
        case WinButton::Minimize: return { m_physicalW - w*3.0f,  0.0f, m_physicalW - w*2, h };
        default: return {};
    }
}

void TitleBar::DrawButton(ID2D1DeviceContext* ctx,
                          WinButton btn, bool hovered, bool pressed) noexcept {
    D2D1_RECT_F r = BtnRect(btn);
    auto& brushes = m_ctx->Brushes();

    // Background
    D2D1_COLOR_F bgColor = {};
    if (pressed) {
        bgColor = (btn == WinButton::Close) ? Theme::CLOSE_PRESS : Theme::BG_ACTIVE;
    } else if (hovered) {
        bgColor = (btn == WinButton::Close) ? Theme::CLOSE_HOVER : Theme::WIN_BTN_HOVER;
    }

    if (hovered || pressed) {
        auto* bg = brushes.Get(bgColor);
        if (bg) ctx->FillRectangle(r, bg);
    }

    auto* fg = brushes.Get(hovered ? Theme::TEXT_PRIMARY : Theme::TEXT_SECONDARY);
    if (!fg) return;

    float cx = (r.left + r.right) * 0.5f;
    float cy = (r.top + r.bottom) * 0.5f;
    float sz = 4.5f * m_dpr;

    switch (btn) {
        case WinButton::Minimize:
            ctx->DrawLine({ cx - sz, cy }, { cx + sz, cy }, fg, 1.2f * m_dpr);
            break;
        case WinButton::Maximize:
            ctx->DrawRectangle({ cx - sz, cy - sz, cx + sz, cy + sz }, fg, 1.2f * m_dpr);
            break;
        case WinButton::Close:
            ctx->DrawLine({ cx - sz, cy - sz }, { cx + sz, cy + sz }, fg, 1.2f * m_dpr);
            ctx->DrawLine({ cx - sz, cy + sz }, { cx + sz, cy - sz }, fg, 1.2f * m_dpr);
            break;
        default:
            break;
    }
}

void TitleBar::Paint(ID2D1DeviceContext* ctx,
                     float physicalW, bool isActive, bool /*isMaximized*/) noexcept {
    m_physicalW = physicalW;
    auto& brushes = m_ctx->Brushes();

    // Background
    D2D1_RECT_F barRect = { 0.0f, 0.0f, physicalW, m_heightPx };
    D2D1_COLOR_F bgColor = isActive ? Theme::TITLEBAR_BG : Theme::TITLEBAR_INACTIVE;
    auto* bgBrush = brushes.Get(bgColor);
    if (bgBrush) ctx->FillRectangle(barRect, bgBrush);

    // Separator line at bottom
    auto* borderBrush = brushes.Get(Theme::BORDER);
    if (borderBrush) {
        ctx->DrawLine(
            D2D1_POINT_2F{ 0.0f, m_heightPx - 1.0f },
            D2D1_POINT_2F{ physicalW, m_heightPx - 1.0f },
            borderBrush, 1.0f);
    }

    // App icon (Nighthawk logo: outer glow circle + inner crescent)
    float iconCx = (ICON_MARGIN + ICON_SIZE * 0.5f) * m_dpr;
    float iconCy = m_heightPx * 0.5f;
    float iconRadius = (ICON_SIZE * 0.5f) * m_dpr;

    auto* accentBrush = brushes.Get(Theme::ACCENT);
    if (accentBrush && bgBrush) {
        D2D1_ELLIPSE sun = { { iconCx, iconCy }, iconRadius, iconRadius };
        ctx->FillEllipse(sun, accentBrush);
        D2D1_ELLIPSE moon = { { iconCx + iconRadius * 0.4f, iconCy - iconRadius * 0.1f },
                              iconRadius * 0.85f, iconRadius * 0.85f };
        ctx->FillEllipse(moon, bgBrush);
    }

    // App name
    if (m_titleFmt) {
        auto* titleBrush = brushes.Get(isActive ? Theme::TEXT_TITLE : Theme::TEXT_SECONDARY);
        if (titleBrush) {
            float btnAreaW = BTN_W * 3.0f * m_dpr;
            D2D1_RECT_F titleRect = {
                (ICON_MARGIN * 2.0f + ICON_SIZE) * m_dpr,
                0.0f,
                physicalW - btnAreaW,
                m_heightPx
            };
            ctx->DrawTextW(L"Nighthawk PDF Reader", 20, m_titleFmt.Get(),
                           titleRect, titleBrush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }

    // Window buttons
    DrawButton(ctx, WinButton::Minimize,
               m_hoveredBtn == WinButton::Minimize,
               m_pressedBtn == WinButton::Minimize);
    DrawButton(ctx, WinButton::Maximize,
               m_hoveredBtn == WinButton::Maximize,
               m_pressedBtn == WinButton::Maximize);
    DrawButton(ctx, WinButton::Close,
               m_hoveredBtn == WinButton::Close,
               m_pressedBtn == WinButton::Close);
}

LRESULT TitleBar::OnNcCalcSize(HWND hwnd, WPARAM w, LPARAM l) noexcept {
    if (w) {
        // When maximized, adjust for monitor border overhand
        if (IsZoomed(hwnd)) {
            auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(l);
            int frameX = GetSystemMetrics(SM_CXFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
            int frameY = GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
            params->rgrc[0].left   += frameX;
            params->rgrc[0].right  -= frameX;
            params->rgrc[0].top    += frameY;
            params->rgrc[0].bottom -= frameY;
        }
        // Entire window is client area — removes native title bar
        return 0;
    }
    return DefWindowProcW(hwnd, WM_NCCALCSIZE, w, l);
}

TitleBar::WinButton TitleBar::HitButton(POINT screenPt) const noexcept {
    POINT client = screenPt;
    ScreenToClient(m_hwnd, &client);
    float cx = static_cast<float>(client.x);
    float cy = static_cast<float>(client.y);

    if (cy < 0 || cy >= m_heightPx) return WinButton::None;

    D2D1_POINT_2F pt = { cx, cy };
    for (auto btn : { WinButton::Close, WinButton::Maximize, WinButton::Minimize }) {
        if (Math::RectContains(BtnRect(btn), pt)) return btn;
    }
    return WinButton::None;
}

LRESULT TitleBar::HitTest(HWND hwnd, LPARAM lParam, bool isMaximized) noexcept {
    POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
    POINT client = pt;
    ScreenToClient(hwnd, &client);

    RECT rc = {};
    GetClientRect(hwnd, &rc);

    int borderSz = static_cast<int>(6.0f * m_dpr);

    // Resize borders
    if (!isMaximized) {
        if (client.y < borderSz) {
            if (client.x < borderSz) return HTTOPLEFT;
            if (client.x >= rc.right - borderSz) return HTTOPRIGHT;
            return HTTOP;
        }
        if (client.y >= rc.bottom - borderSz) {
            if (client.x < borderSz) return HTBOTTOMLEFT;
            if (client.x >= rc.right - borderSz) return HTBOTTOMRIGHT;
            return HTBOTTOM;
        }
        if (client.x < borderSz) return HTLEFT;
        if (client.x >= rc.right - borderSz) return HTRIGHT;
    }

    // Window button hits -> Return HTCLIENT so our window receives mouse messages
    // and paints hover/press/close state cleanly!
    WinButton btn = HitButton(pt);
    if (btn != WinButton::None) {
        return HTCLIENT;
    }

    // Titlebar area -> draggable!
    if (client.y < static_cast<int>(m_heightPx)) {
        return HTCAPTION;
    }

    return HTCLIENT;
}

bool TitleBar::OnLButtonDown(HWND hwnd, POINT pt) noexcept {
    m_pressedBtn = HitButton(pt);
    if (m_pressedBtn != WinButton::None) {
        SetCapture(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return true;
    }
    return false;
}

bool TitleBar::OnLButtonUp(HWND hwnd, POINT pt) noexcept {
    ReleaseCapture();
    if (m_pressedBtn == WinButton::None) return false;

    WinButton btn = HitButton(pt);
    if (btn == m_pressedBtn) {
        switch (btn) {
            case WinButton::Minimize: ShowWindow(hwnd, SW_MINIMIZE); break;
            case WinButton::Maximize:
                ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
                break;
            case WinButton::Close:
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
                break;
            default: break;
        }
    }
    m_pressedBtn = WinButton::None;
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
}

bool TitleBar::OnMouseMove(HWND hwnd, POINT pt) noexcept {
    WinButton prev = m_hoveredBtn;
    m_hoveredBtn = HitButton(pt);
    if (m_hoveredBtn != prev) {
        InvalidateRect(hwnd, nullptr, FALSE);
    }
    return m_hoveredBtn != WinButton::None;
}

void TitleBar::OnMouseLeave() noexcept {
    if (m_hoveredBtn != WinButton::None) {
        m_hoveredBtn = WinButton::None;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

} // namespace Nighthawk
