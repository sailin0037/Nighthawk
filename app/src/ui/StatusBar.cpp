// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — StatusBar.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "StatusBar.hpp"
#include "../utils/Math.hpp"

namespace Nighthawk {

HRESULT StatusBar::Init(D2DContext* ctx, HWND hwnd) noexcept {
    m_ctx  = ctx;
    m_hwnd = hwnd;
    m_dpr  = ctx->Metrics().dpr;

    HRESULT hr = ctx->GetTextFormat(Theme::FONT_SIZE_TINY,
                                    DWRITE_FONT_WEIGHT_NORMAL,
                                    m_fmt.GetAddressOf());
    if (SUCCEEDED(hr) && m_fmt) {
        m_fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    RECT rc = {};
    GetClientRect(hwnd, &rc);
    m_physicalW = static_cast<float>(rc.right) * m_dpr;
    return hr;
}

void StatusBar::Release() noexcept {
    m_fmt.Reset();
}

void StatusBar::OnResize(float physicalW, float dpr) noexcept {
    m_physicalW = physicalW;
    m_dpr       = dpr;
}

void StatusBar::DrawSegment(ID2D1DeviceContext* ctx,
                            float& x, float maxX, float offsetY,
                            const wchar_t* text, D2D1_COLOR_F color,
                            bool separator) noexcept {
    if (!text || !m_fmt) return;

    auto& brushes = m_ctx->Brushes();
    float dpr = m_dpr;
    float h   = Theme::STATUSBAR_H * dpr;
    float pad = 12.0f * dpr;

    // Separator
    if (separator && x > 0.0f) {
        auto* sepBr = brushes.Get(Theme::BORDER);
        if (sepBr) {
            float sy = offsetY + h * 0.2f;
            ctx->DrawLine({ x, sy }, { x, offsetY + h * 0.8f }, sepBr, 1.0f);
        }
        x += 1.0f;
    }
    x += pad;

    // Measure text width approximately (expanded estimate for legible font size)
    float textW = static_cast<float>(wcslen(text)) * 9.0f * dpr;
    if (x + textW > maxX - pad) return; // Clip

    D2D1_RECT_F r = { x, offsetY, x + textW + pad, offsetY + h };

    auto* br = brushes.Get(color);
    if (br) {
        ctx->DrawTextW(text, static_cast<UINT32>(wcslen(text)),
                       m_fmt.Get(), r, br, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    x += textW + pad;
}

void StatusBar::Paint(ID2D1DeviceContext* ctx, float offsetY,
                      const StatusBarState& state) noexcept {
    if (!m_ctx) return;

    auto& brushes = m_ctx->Brushes();
    float dpr = m_dpr;
    float h   = Theme::STATUSBAR_H * dpr;

    // Background
    D2D1_RECT_F barRect = { 0.0f, offsetY, m_physicalW, offsetY + h };
    auto* bg = brushes.Get(Theme::BG_PANEL);
    if (bg) ctx->FillRectangle(barRect, bg);

    // Top border
    auto* border = brushes.Get(Theme::BORDER);
    if (border) {
        ctx->DrawLine({ 0.0f, offsetY }, { m_physicalW, offsetY }, border, 1.0f);
    }

    float x = 8.0f * dpr;
    float maxX = m_physicalW - 8.0f * dpr;

    if (state.totalPages > 0) {
        wchar_t pageBuf[64];
        swprintf_s(pageBuf, L"Page %d / %d", state.currentPage + 1, state.totalPages);
        DrawSegment(ctx, x, maxX, offsetY, pageBuf, Theme::TEXT_PRIMARY, false);

        wchar_t zoomBuf[32];
        swprintf_s(zoomBuf, L"%.0f%%", state.zoomLevel * 100.0f);
        DrawSegment(ctx, x, maxX, offsetY, zoomBuf, Theme::TEXT_SECONDARY);

        if (state.filterName)
            DrawSegment(ctx, x, maxX, offsetY, state.filterName, Theme::TEXT_PRIMARY);

        if (state.noteCount > 0) {
            wchar_t noteBuf[32];
            swprintf_s(noteBuf, L"\u270E %d Note%s", state.noteCount, state.noteCount > 1 ? L"s" : L"");
            DrawSegment(ctx, x, maxX, offsetY, noteBuf, Theme::TEXT_PRIMARY);
        }

        if (state.fileSizeBytes > 0) {
            wchar_t sizeBuf[32];
            if (state.fileSizeBytes > 1024 * 1024)
                swprintf_s(sizeBuf, L"%.1f MB", state.fileSizeBytes / (1024.0 * 1024.0));
            else
                swprintf_s(sizeBuf, L"%.0f KB", state.fileSizeBytes / 1024.0);
            DrawSegment(ctx, x, maxX, offsetY, sizeBuf, Theme::TEXT_SECONDARY);
        }

        if (state.encoding)
            DrawSegment(ctx, x, maxX, offsetY, state.encoding, Theme::TEXT_DISABLED);
    } else {
        DrawSegment(ctx, x, maxX, offsetY, L"No document open", Theme::TEXT_DISABLED, false);
    }

    // FPS counter (right-aligned, debug)
#ifdef NIGHTHAWK_DEBUG
    wchar_t fpsBuf[32];
    swprintf_s(fpsBuf, L"%.0f fps  %.1f ms", state.fps, state.renderMs);
    auto* fpsBr = brushes.Get(Theme::TEXT_DISABLED);
    if (fpsBr && m_fmt) {
        float fpsW = 100.0f * dpr;
        D2D1_RECT_F r = { m_physicalW - fpsW - 8.0f * dpr, offsetY,
                          m_physicalW - 8.0f * dpr,         offsetY + h };
        ctx->DrawTextW(fpsBuf, static_cast<UINT32>(wcslen(fpsBuf)),
                       m_fmt.Get(), r, fpsBr, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
#endif
}

} // namespace Nighthawk
