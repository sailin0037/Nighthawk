// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Toolbar.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "Toolbar.hpp"
#include "../utils/Log.hpp"
#include "../utils/Math.hpp"
#include <windowsx.h>

namespace Nighthawk {

HRESULT Toolbar::Init(D2DContext* ctx, HWND hwnd) noexcept {
    m_ctx  = ctx;
    m_hwnd = hwnd;
    m_dpr  = ctx->Metrics().dpr;

    HRESULT hr = ctx->GetIconFormat(Theme::FONT_SIZE_MEDIUM,
                                    m_iconFmt.GetAddressOf());
    if (SUCCEEDED(hr) && m_iconFmt) {
        m_iconFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_iconFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    hr = ctx->GetTextFormat(Theme::FONT_SIZE_TINY,
                             DWRITE_FONT_WEIGHT_NORMAL,
                             m_tooltipFmt.GetAddressOf());
    if (SUCCEEDED(hr) && m_tooltipFmt) {
        m_tooltipFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_tooltipFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    RECT rc = {};
    GetClientRect(hwnd, &rc);
    m_physicalW = static_cast<float>(rc.right);
    return S_OK;
}

void Toolbar::Release() noexcept {
    m_iconFmt.Reset();
    m_tooltipFmt.Reset();
}

void Toolbar::OnResize(float physicalW, float dpr) noexcept {
    m_physicalW = physicalW;
    m_dpr       = dpr;
}

static constexpr float BTN_SZ_DIP = 42.0f;
static constexpr float BTN_PAD    =  4.0f;
static constexpr float SEP_W      =  1.0f;
static constexpr float SEP_PAD    =  6.0f;

D2D1_RECT_F Toolbar::ButtonRect(int idx, float /*physW*/, float offsetY) const noexcept {
    float dpr = m_dpr;
    float btnSz = BTN_SZ_DIP * dpr;
    float padV  = (Theme::TOOLBAR_H * dpr - btnSz) * 0.5f;

    float x = BTN_PAD * dpr;
    for (int i = 0; i < idx; ++i) {
        if (s_buttons[i].separator && i > 0) x += (SEP_W + SEP_PAD * 2) * dpr;
        x += btnSz + BTN_PAD * dpr;
    }
    if (s_buttons[idx].separator) x += (SEP_W + SEP_PAD * 2) * dpr;

    return { x, offsetY + padV, x + btnSz, offsetY + padV + btnSz };
}

int Toolbar::HitButton(POINT logPt) const noexcept {
    float px = static_cast<float>(logPt.x);
    float py = static_cast<float>(logPt.y);
    D2D1_POINT_2F pt = { px, py };

    for (int i = 0; i < BTN_COUNT; ++i) {
        D2D1_RECT_F r = ButtonRect(i, m_physicalW, m_offsetY);
        if (Math::RectContains(r, pt)) return i;
    }
    return -1;
}

void Toolbar::DrawBtn(ID2D1DeviceContext* ctx, int idx,
                      bool hovered, bool active, float offsetY) noexcept {
    auto& brushes = m_ctx->Brushes();
    D2D1_RECT_F r = ButtonRect(idx, m_physicalW, offsetY);

    // Background
    if (hovered || active) {
        D2D1_COLOR_F bg = active ? Theme::ActiveProfile->chromeActive : Theme::ActiveProfile->chromeHover;
        auto* bgBr = brushes.Get(bg);
        if (bgBr) {
            D2D1_ROUNDED_RECT rr = { Math::Inflate(r, -1.0f * m_dpr), 4.0f * m_dpr, 4.0f * m_dpr };
            ctx->FillRoundedRectangle(rr, bgBr);
        }
    }

    // Accent indicator for active toggle buttons
    if (active) {
        auto* accBr = brushes.Get(Theme::ActiveProfile->chromeText);
        if (accBr) {
            float indicH = 3.0f * m_dpr;
            D2D1_RECT_F indicR = { r.left + 4.0f * m_dpr, r.bottom - indicH,
                                   r.right - 4.0f * m_dpr, r.bottom };
            D2D1_ROUNDED_RECT rr = { indicR, indicH * 0.5f, indicH * 0.5f };
            ctx->FillRoundedRectangle(rr, accBr);
        }
    }

    // Icon glyph (using Segoe MDL2 / Fluent system icons)
    auto* iconBr = brushes.Get(D2D1::ColorF(Theme::ActiveProfile->chromeText.r,
                                            Theme::ActiveProfile->chromeText.g,
                                            Theme::ActiveProfile->chromeText.b,
                                            (active || hovered) ? 1.0f : 0.6f));

    if (iconBr && m_iconFmt && s_buttons[idx].icon) {
        const wchar_t* glyph = (idx == BTN_DARK_MODE) ? Theme::ActiveProfile->icon : s_buttons[idx].icon;
        ctx->DrawTextW(glyph,
                       static_cast<UINT32>(wcslen(glyph)),
                       m_iconFmt.Get(), r, iconBr,
                       D2D1_DRAW_TEXT_OPTIONS_NONE);
    }
}

void Toolbar::Paint(ID2D1DeviceContext* ctx, float offsetY, bool /*isActive*/,
                    const ToolbarState& state) noexcept {
    m_offsetY = offsetY;
    auto& brushes = m_ctx->Brushes();

    float h = Theme::TOOLBAR_H * m_dpr;

    // Background
    D2D1_RECT_F barRect = { 0.0f, offsetY, m_physicalW, offsetY + h };
    auto* bg = brushes.Get(Theme::ActiveProfile->chromeBg);
    if (bg) ctx->FillRectangle(barRect, bg);

    // Bottom border
    auto* border = brushes.Get(Theme::ActiveProfile->chromeBorder);
    if (border) {
        ctx->DrawLine({ 0.0f, offsetY + h - 1.0f },
                      { m_physicalW, offsetY + h - 1.0f },
                      border, 1.0f);
    }

    // Separators + buttons
    float dpr = m_dpr;
    float btnSz = BTN_SZ_DIP * dpr;
    float padV  = (Theme::TOOLBAR_H * dpr - btnSz) * 0.5f;
    float x     = BTN_PAD * dpr;

    for (int i = 0; i < BTN_COUNT; ++i) {
        if (s_buttons[i].separator && i > 0) {
            float sx = x + SEP_PAD * dpr;
            if (border) {
                ctx->DrawLine({ sx, offsetY + padV + 4.0f * dpr },
                              { sx, offsetY + h - padV - 4.0f * dpr },
                              border, 1.0f);
            }
            x += (SEP_W + SEP_PAD * 2) * dpr;
        }

        bool active = false;
        if (i == BTN_DARK_MODE && state.readingMode != ReadingMode::Original) active = true;
        if (i == BTN_SIDEBAR   && state.sidebarVisible)                        active = true;
        if (i == BTN_NOTES     && state.notesVisible)                          active = true;
        if (i == BTN_PREV      && (!state.hasDocument || state.currentPage <= 0))  active = false;
        if (i == BTN_NEXT      && (!state.hasDocument || state.currentPage >= state.totalPages - 1)) active = false;

        DrawBtn(ctx, i, m_hoveredBtn == i, active, offsetY);
        x += btnSz + BTN_PAD * dpr;
    }

    // Zoom label (center area)
    if (state.hasDocument && m_tooltipFmt) {
        wchar_t zoomBuf[16];
        swprintf_s(zoomBuf, L"%d%%", static_cast<int>(state.zoomLevel * 100.0f));
        auto* txtBr = brushes.Get(D2D1::ColorF(Theme::ActiveProfile->chromeText.r,
                                               Theme::ActiveProfile->chromeText.g,
                                               Theme::ActiveProfile->chromeText.b, 0.6f));
        if (txtBr) {
            float mid = m_physicalW * 0.5f;
            D2D1_RECT_F zoomRect = { mid - 50.0f * dpr, offsetY,
                                     mid + 50.0f * dpr, offsetY + h };
            ctx->DrawTextW(zoomBuf, static_cast<UINT32>(wcslen(zoomBuf)),
                           m_tooltipFmt.Get(), zoomRect, txtBr);
        }
    }
}

bool Toolbar::OnLButtonDown(POINT lp, ToolbarState& /*state*/) noexcept {
    m_pressedBtn = HitButton(lp);
    return m_pressedBtn >= 0;
}

bool Toolbar::OnLButtonUp(POINT lp, ToolbarState& /*state*/) noexcept {
    int released = HitButton(lp);
    bool handled = (m_pressedBtn >= 0 && released == m_pressedBtn);
    m_pressedBtn = -1;

    if (handled) {
        switch (released) {
            case BTN_OPEN:      if (onOpenFile)   onOpenFile();                    break;
            case BTN_ZOOM_IN:   if (onZoom)       onZoom(1.25f); break;
            case BTN_ZOOM_OUT:  if (onZoom)       onZoom(0.80f); break;
            case BTN_FIT_WIDTH: if (onZoom)       onZoom(-1.0f);                  break; // -1 = fit width signal
            case BTN_DARK_MODE:
                if (onModePickerToggle) onModePickerToggle(ButtonRect(BTN_DARK_MODE, m_physicalW, m_offsetY));
                break;
            case BTN_SIDEBAR: if (onToggleSidebar) onToggleSidebar(); break;
            case BTN_NOTES:   if (onToggleNotes)   onToggleNotes();   break;
            case BTN_SETTINGS:if (onSettings)       onSettings();      break;
            default: break;
        }
    }
    return handled;
}

bool Toolbar::OnMouseMove(POINT lp, ToolbarState& /*state*/) noexcept {
    int prev = m_hoveredBtn;
    m_hoveredBtn = HitButton(lp);
    if (m_hoveredBtn != prev && m_hwnd)
        InvalidateRect(m_hwnd, nullptr, FALSE);
    return m_hoveredBtn >= 0;
}

void Toolbar::OnMouseLeave() noexcept {
    if (m_hoveredBtn >= 0) {
        m_hoveredBtn = -1;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

} // namespace Nighthawk
