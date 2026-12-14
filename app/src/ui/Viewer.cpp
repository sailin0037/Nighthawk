// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Viewer.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "Viewer.hpp"
#include <iterator>
#include "../render/RenderConfig.hpp"
#include "../render/RenderCoordinator.hpp"
#include "../utils/Log.hpp"
#include "../utils/Math.hpp"
#include <windowsx.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>

namespace Nighthawk {

HRESULT Viewer::Init(D2DContext* ctx, HWND hwnd) noexcept {
    m_ctx  = ctx;
    m_hwnd = hwnd;

    ctx->GetTextFormat(Theme::FONT_SIZE_TINY, DWRITE_FONT_WEIGHT_NORMAL,
                       m_pageFmt.GetAddressOf());
    if (m_pageFmt) {
        m_pageFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_pageFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    }

    ctx->GetTextFormat(Theme::FONT_SIZE_TITLE * 1.5f, DWRITE_FONT_WEIGHT_LIGHT,
                       m_largeFmt.GetAddressOf());
    if (m_largeFmt) {
        m_largeFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_largeFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetTextFormat(Theme::FONT_SIZE_BODY, DWRITE_FONT_WEIGHT_NORMAL,
                       m_bodyFmt.GetAddressOf());
    if (m_bodyFmt) {
        m_bodyFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_bodyFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    return S_OK;
}

void Viewer::Release() noexcept {
    m_pageFmt.Reset();
    m_largeFmt.Reset();
    m_bodyFmt.Reset();
    for (auto* bmp : m_pageBitmaps) if (bmp) bmp->Release();
    m_pageBitmaps.clear();
    m_layout.clear();
}

void Viewer::OnResize(D2D1_RECT_F rect, float dpr) noexcept {
    if (rect.left == m_viewRect.left && rect.top == m_viewRect.top &&
        rect.right == m_viewRect.right && rect.bottom == m_viewRect.bottom && dpr == m_dpr) return;

    if (m_zoomTarget) {
        ApplyZoom(*m_zoomTarget);
        m_zoomTarget.reset();
    }
    m_wheelScroll.Reset();
    const bool preservePosition = !m_layout.empty() && Math::RectHeight(m_viewRect) > 0.0f;
    const bool atTop = m_state.scrollY <= 0.5f;
    const bool atBottom = m_state.scrollY >= MaxScrollY() - 0.5f;
    const int page = preservePosition ? FindCurrentPage() : 0;
    float anchor = 0.0f;
    if (preservePosition) {
        const auto& oldPage = m_layout[page].rect;
        const float center = m_state.scrollY + Math::RectHeight(m_viewRect) * 0.5f;
        anchor = (center - oldPage.top) / std::max(1.0f, Math::RectHeight(oldPage));
    }

    m_viewRect = rect;
    m_dpr = dpr;
    if (m_autoFitWidth && m_state.hasDocument && !m_layout.empty() && Math::RectWidth(rect) > 50.0f) {
        FitWidth(rect);
    } else {
        ComputeLayout(rect);
        ClampScroll();
    }

    if (preservePosition) {
        const auto& newPage = m_layout[page].rect;
        float y = newPage.top + anchor * Math::RectHeight(newPage) - Math::RectHeight(rect) * 0.5f;
        if (atTop) y = 0.0f;
        else if (atBottom) y = MaxScrollY();
        SetScrollY(y);
    }
}

ReadingMode Viewer::GetReadingMode() const noexcept {
    if (m_coordinator) return m_coordinator->CurrentReadingMode();
    return m_readingMode;
}

struct HighlightColors {
    D2D1_COLOR_F selFill;
    D2D1_COLOR_F selBorder;
    D2D1_COLOR_F searchMatch;
    D2D1_COLOR_F searchMatchActive;
    D2D1_COLOR_F searchMatchActiveBorder;
};

static HighlightColors GetHighlightColorsForMode(ReadingMode mode) noexcept {
    if (mode >= ReadingMode::Forest && mode <= ReadingMode::Synapse) {
        const BioModeProfile* profile = Profiles::GetProfile(mode);
        D2D1_COLOR_F hl = profile->pageHighlight;
        return {
            hl, // selFill
            { hl.r, hl.g, hl.b, std::min(1.0f, hl.a * 1.5f) }, // selBorder
            hl, // searchMatch
            { hl.r, hl.g, hl.b, std::min(1.0f, hl.a * 1.8f) }, // searchMatchActive
            { hl.r, hl.g, hl.b, 0.90f } // searchMatchActiveBorder
        };
    }

    switch (mode) {
        case ReadingMode::SmartInvert: // Smart Dark Mode (Obsidian / Deep Slate + Crisp White Text)
            return {
                { 0.16f, 0.48f, 0.92f, 0.45f }, // selFill
                { 0.35f, 0.68f, 1.00f, 0.70f }, // selBorder
                { 1.00f, 0.82f, 0.18f, 0.38f }, // searchMatch
                { 1.00f, 0.48f, 0.12f, 0.65f }, // searchMatchActive
                { 1.00f, 0.70f, 0.25f, 0.90f }  // searchMatchActiveBorder
            };

        case ReadingMode::FullInvert: // Classic Invert (True Pitch Black + Stark White Text)
            return {
                { 0.05f, 0.58f, 0.95f, 0.45f }, // selFill
                { 0.25f, 0.80f, 1.00f, 0.75f }, // selBorder
                { 1.00f, 0.85f, 0.20f, 0.40f }, // searchMatch
                { 1.00f, 0.40f, 0.10f, 0.65f }, // searchMatchActive
                { 1.00f, 0.65f, 0.20f, 0.95f }  // searchMatchActiveBorder
            };

        case ReadingMode::Sepia: // Warm Parchment / Amber Book Mode + Dark Espresso Text
            return {
                { 0.95f, 0.70f, 0.16f, 0.42f }, // selFill
                { 0.88f, 0.58f, 0.10f, 0.70f }, // selBorder
                { 0.92f, 0.45f, 0.15f, 0.40f }, // searchMatch
                { 0.85f, 0.25f, 0.10f, 0.65f }, // searchMatchActive
                { 0.75f, 0.18f, 0.08f, 0.90f }  // searchMatchActiveBorder
            };

        case ReadingMode::Original: // Day / Light Mode (White Paper + Black Text)
        default:
            return {
                { 0.18f, 0.54f, 0.96f, 0.35f }, // selFill
                { 0.15f, 0.48f, 0.90f, 0.60f }, // selBorder
                { 1.00f, 0.92f, 0.25f, 0.50f }, // searchMatch
                { 1.00f, 0.55f, 0.10f, 0.65f }, // searchMatchActive
                { 0.95f, 0.40f, 0.05f, 0.90f }  // searchMatchActiveBorder
            };
    }
}

void Viewer::SetPageCount(int count, float widthPt, float heightPt) noexcept {
    m_wheelScroll.Reset();
    m_zoomTarget.reset();
    m_rasterZoom = m_previousRasterZoom = 0.0f;
    m_state.totalPages  = count;
    m_state.hasDocument = (count > 0);

    // Release old bitmaps
    for (auto* b : m_pageBitmaps) if (b) b->Release();
    m_pageBitmaps.assign(count, nullptr);

    // Build layout entries
    m_layout.clear();
    m_layout.reserve(count);
    for (int i = 0; i < count; ++i) {
        PageLayout pl;
        pl.pageNum  = i;
        pl.widthPt  = widthPt;
        pl.heightPt = heightPt;
        m_layout.push_back(pl);
    }

    m_autoFitWidth = true;
    if (Math::RectWidth(m_viewRect) > 50.0f) {
        FitWidth(m_viewRect);
    } else {
        ComputeLayout(m_viewRect);
    }
    m_state.scrollY = 0.0f;
    m_state.scrollX = 0.0f;
    m_state.currentPage = 0;
}

void Viewer::SetPageSizes(const std::vector<PDFPageSize>& sizes) noexcept {
    m_wheelScroll.Reset();
    m_zoomTarget.reset();
    m_rasterZoom = m_previousRasterZoom = 0.0f;
    m_state.totalPages  = static_cast<int>(sizes.size());
    m_state.hasDocument = (!sizes.empty());

    for (auto* b : m_pageBitmaps) if (b) b->Release();
    m_pageBitmaps.assign(m_state.totalPages, nullptr);

    m_layout.clear();
    m_layout.reserve(sizes.size());
    for (const auto& s : sizes) {
        PageLayout pl;
        pl.pageNum  = s.pageIndex;
        pl.widthPt  = s.widthPt;
        pl.heightPt = s.heightPt;
        m_layout.push_back(pl);
    }

    m_autoFitWidth = true;
    if (Math::RectWidth(m_viewRect) > 50.0f) {
        FitWidth(m_viewRect);
    } else {
        ComputeLayout(m_viewRect);
    }
    m_state.scrollY = 0.0f;
    m_state.scrollX = 0.0f;
    m_state.currentPage = 0;
}

void Viewer::SetRenderResolutionPercent(int percent) noexcept {
    if (!RenderConfig::IsResolutionPercent(percent)) return;
    const float scale = static_cast<float>(percent) / 100.0f;
    if (scale == m_resolutionScale) return;

    m_resolutionScale = scale;
    if (m_rasterZoom > 0.0f) m_previousRasterZoom = m_rasterZoom;
    m_rasterZoom = 0.0f;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::ComputeLayout(D2D1_RECT_F viewRect) noexcept {
    if (m_layout.empty()) return;

    float dpr      = m_dpr;
    float zoom     = m_state.zoom;
    float viewW    = Math::RectWidth(viewRect);
    float margin   = Theme::PAGE_MARGIN * dpr;
    float gap      = Theme::PAGE_GAP * dpr;

    float y = margin;
    for (auto& pl : m_layout) {
        // pt → device pixels: 1pt = zoom * (dpr * 96/72) px
        float scale   = zoom * dpr * (96.0f / BASE_DPI);
        float pageW   = pl.widthPt  * scale;
        float pageH   = pl.heightPt * scale;

        // Center horizontally
        float x = (viewW - pageW) * 0.5f;
        if (x < margin) x = margin;

        pl.rect = { x, y, x + pageW, y + pageH };

        y = pl.rect.bottom + gap;
    }
}

float Viewer::TotalContentHeight() const noexcept {
    if (m_layout.empty()) return 0.0f;
    float margin = Theme::PAGE_MARGIN * m_dpr;
    return m_layout.back().rect.bottom + margin;
}

float Viewer::MaxScrollY() const noexcept {
    return std::max(0.0f, TotalContentHeight() - Math::RectHeight(m_viewRect));
}

void Viewer::ClampScroll() noexcept {
    m_state.scrollY = Math::Clamp(m_state.scrollY, 0.0f, MaxScrollY());
    m_state.scrollX = Math::Clamp(m_state.scrollX, 0.0f, 0.0f); // No H scroll for now
}

int Viewer::FindCurrentPage() const noexcept {
    if (m_layout.empty()) return 0;
    return FindPageNear(m_state.scrollY + Math::RectHeight(m_viewRect) * 0.5f);
}

int Viewer::FindPageNear(float viewCenterY) const noexcept {
    auto center = [](const PageLayout& page) { return (page.rect.top + page.rect.bottom) * 0.5f; };
    auto next = std::lower_bound(m_layout.begin(), m_layout.end(), viewCenterY,
        [&](const PageLayout& page, float y) { return center(page) < y; });
    if (next == m_layout.begin()) return next->pageNum;
    auto prev = std::prev(next);
    if (next == m_layout.end() || viewCenterY - center(*prev) <= center(*next) - viewCenterY)
        return prev->pageNum;
    return next->pageNum;
}

// ── Navigation ─────────────────────────────────────────────────────────────────
void Viewer::ZoomBy(float factor, bool animate, std::optional<float> viewY) noexcept {
    if (m_layout.empty()) return;
    const float target = std::clamp(m_zoomTarget.value_or(m_state.zoom) * factor, ZOOM_MIN, ZOOM_MAX);
    if (target == m_zoomTarget.value_or(m_state.zoom)) return;

    m_wheelScroll.Reset();
    m_autoFitWidth = false;
    m_zoomAnchorY = viewY.value_or(Math::RectHeight(m_viewRect) * 0.5f);
    const float documentY = m_state.scrollY + m_zoomAnchorY;
    m_zoomPage = FindPageNear(documentY);
    const auto& page = m_layout[m_zoomPage].rect;
    m_zoomPageFraction = (documentY - page.top) / std::max(1.0f, Math::RectHeight(page));

    if (animate && std::abs(target - m_state.zoom) > 0.0001f) {
        m_zoomTarget = target;
    } else {
        m_zoomTarget.reset();
        ApplyZoom(target);
    }
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::AdvanceZoom(float dt) noexcept {
    if (!m_zoomTarget) return;

    const float target = *m_zoomTarget;
    const float remaining = std::log(target / m_state.zoom);
    const float fraction = -std::expm1(-dt / 0.042f);
    if (std::abs(remaining * (1.0f - fraction)) < 0.0015f) {
        m_zoomTarget.reset();
        ApplyZoom(target);
    } else {
        ApplyZoom(m_state.zoom * std::exp(remaining * fraction));
    }
}

void Viewer::ApplyZoom(float zoom) noexcept {
    m_state.zoom = zoom;
    ComputeLayout(m_viewRect);
    const auto& page = m_layout[m_zoomPage].rect;
    SetScrollY(page.top + m_zoomPageFraction * Math::RectHeight(page) - m_zoomAnchorY);
    if (onZoomChanged) onZoomChanged(zoom);
}

void Viewer::ZoomTo(float absoluteZoom) noexcept {
    m_wheelScroll.Reset();
    m_zoomTarget.reset();
    float newZoom = Math::Clamp(absoluteZoom, ZOOM_MIN, ZOOM_MAX);
    m_state.zoom  = newZoom;
    ComputeLayout(m_viewRect);
    ClampScroll();
    if (onZoomChanged) onZoomChanged(newZoom);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::FitWidth(D2D1_RECT_F viewRect) noexcept {
    if (m_layout.empty()) return;
    float dpr    = m_dpr;
    float viewW  = Math::RectWidth(viewRect);
    if (viewW <= 10.0f) return;
    float margin = Theme::PAGE_MARGIN * dpr * 2.0f;
    float ptW    = m_layout[0].widthPt;
    if (ptW <= 0.0f) return;
    float scale  = dpr * (96.0f / BASE_DPI);
    float fitZ   = (viewW - margin) / (ptW * scale);
    ZoomTo(fitZ);
    m_autoFitWidth = true;
}

void Viewer::ScrollBy(float dx, float dy) noexcept {
    m_wheelScroll.Reset();
    m_state.scrollX = Math::Clamp(m_state.scrollX + dx, 0.0f, 0.0f);
    SetScrollY(m_state.scrollY + dy);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::SetScrollY(float y) noexcept {
    m_state.scrollY = std::clamp(y, 0.0f, MaxScrollY());
    int newPage = FindCurrentPage();
    if (newPage != m_state.currentPage) {
        m_state.currentPage = newPage;
        if (onPageChanged) onPageChanged(newPage);
    }

}

void Viewer::AdvanceScroll(float dt) noexcept {
    if (m_wheelScroll.Active())
        SetScrollY(m_wheelScroll.Advance(m_state.scrollY, MaxScrollY(), dt));
}

void Viewer::ScrollToPage(int page) noexcept {
    if (page < 0 || page >= static_cast<int>(m_layout.size())) return;
    m_wheelScroll.Reset();
    m_zoomTarget.reset();
    m_state.scrollY = m_layout[page].rect.top - Theme::PAGE_MARGIN * m_dpr;
    m_state.scrollY = std::max(0.0f, m_state.scrollY);
    m_state.currentPage = page;
    ClampScroll();
    if (onPageChanged) onPageChanged(page);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::NextPage() noexcept {
    ScrollToPage(std::min(m_state.currentPage + 1, m_state.totalPages - 1));
}

void Viewer::PrevPage() noexcept {
    ScrollToPage(std::max(m_state.currentPage - 1, 0));
}

// ── Rendering ─────────────────────────────────────────────────────────────────
void Viewer::PaintDropShadow(ID2D1DeviceContext* ctx, D2D1_RECT_F r) noexcept {
    auto& brushes = m_ctx->Brushes();
    // Simple multi-step shadow
    for (int i = 4; i >= 1; --i) {
        float off  = static_cast<float>(i) * 1.5f;
        float alpha = 0.06f * (5 - i);
        D2D1_COLOR_F shadowColor = { 0.0f, 0.0f, 0.0f, alpha };
        auto* shadowBr = brushes.Get(shadowColor);
        if (shadowBr) {
            D2D1_RECT_F shadow = { r.left + off, r.top + off,
                                   r.right + off, r.bottom + off };
            D2D1_ROUNDED_RECT rr = { shadow, 3.0f, 3.0f };
            ctx->FillRoundedRectangle(rr, shadowBr);
        }
    }
}

static std::vector<TileInfo> TilesInRect(const PageLayout& layout, D2D1_RECT_F page,
                                         D2D1_RECT_F clip, float rasterZoom) noexcept {
    const float scale = rasterZoom * RenderConfig::POINT_TO_PIXEL;
    const float renderWidth = layout.widthPt * scale;
    const float renderHeight = layout.heightPt * scale;
    if (renderWidth <= 0.0f || renderHeight <= 0.0f) return {};

    const float x = renderWidth / Math::RectWidth(page);
    const float y = renderHeight / Math::RectHeight(page);
    return TileRenderer::GetVisibleTiles(layout.pageNum, renderWidth, renderHeight, rasterZoom, {
        (clip.left - page.left) * x, (clip.top - page.top) * y,
        (clip.right - page.left) * x, (clip.bottom - page.top) * y
    });
}

void Viewer::PaintPage(ID2D1DeviceContext* ctx,
                       const PageLayout& layout, D2D1_RECT_F viewRect,
                       std::vector<TileInfo>& neededTiles) noexcept {
    auto& brushes = m_ctx->Brushes();

    // Transform rect: document space -> view space (screen coordinates)
    D2D1_RECT_F pr = {
        viewRect.left + (layout.rect.left  - m_state.scrollX),
        viewRect.top  + (layout.rect.top   - m_state.scrollY),
        viewRect.left + (layout.rect.right - m_state.scrollX),
        viewRect.top  + (layout.rect.bottom - m_state.scrollY)
    };

    // Cull if not visible
    if (!Math::RectsIntersect(pr, viewRect)) return;

    // Drop shadow
    PaintDropShadow(ctx, pr);

    // Page background paper
    auto* paper = brushes.Get(Theme::PAGE_BG_DARK);
    if (paper) {
        D2D1_ROUNDED_RECT rr = { pr, 3.0f, 3.0f };
        ctx->FillRoundedRectangle(rr, paper);
    }

    // Direct per-page bitmap fallback (if assigned directly)
    ID2D1Bitmap1* wholeBmp = (layout.pageNum < static_cast<int>(m_pageBitmaps.size()))
                             ? m_pageBitmaps[layout.pageNum] : nullptr;

    // Keep resampling within the rendered colors at high-contrast glyph edges.
    constexpr auto interpolation = D2D1_INTERPOLATION_MODE_MULTI_SAMPLE_LINEAR;
    if (wholeBmp) {
        ctx->DrawBitmap(wholeBmp, pr, 1.0f, interpolation);
    } else {
        const auto tiles = TilesInRect(layout, pr, viewRect, m_rasterZoom);
        const bool moving = IsZoomAnimating() || IsScrollAnimating();
        auto tileID = [](const TileInfo& tile) {
            return TileID{ tile.coord.page, tile.coord.col, tile.coord.row, tile.coord.zoom };
        };
        auto drawTile = [&](const TileInfo& tile, ID2D1Bitmap1* bitmap) {
            const float scale = tile.coord.zoom * RenderConfig::POINT_TO_PIXEL;
            const float x = Math::RectWidth(pr) / (layout.widthPt * scale);
            const float y = Math::RectHeight(pr) / (layout.heightPt * scale);
            const auto& r = tile.pageRect;
            D2D1_RECT_F dest = { pr.left + r.left * x, pr.top + r.top * y,
                                  pr.left + r.right * x, pr.top + r.bottom * y };
            if (!moving) {
                dest = { std::round(dest.left), std::round(dest.top),
                         std::round(dest.right), std::round(dest.bottom) };
            }
            ctx->DrawBitmap(bitmap, dest, 1.0f, interpolation);
        };

        const bool needsFallback = m_cache && m_previousRasterZoom > 0.0f &&
            std::any_of(tiles.begin(), tiles.end(), [&](const auto& tile) {
                return !m_cache->Contains(tileID(tile));
            });
        bool drewContent = false;
        if (needsFallback) {
            for (const auto& tile : TilesInRect(layout, pr, viewRect, m_previousRasterZoom)) {
                if (auto* bitmap = m_cache->Acquire(tileID(tile))) {
                    drawTile(tile, bitmap);
                    drewContent = true;
                }
            }
        }

        for (const auto& tile : tiles) {
            const auto id = tileID(tile);
            auto* bitmap = m_cache ? m_cache->Acquire(id) : nullptr;
            if (!bitmap && m_cache) bitmap = m_cache->Promote(id, ctx);
            if (bitmap) {
                drawTile(tile, bitmap);
                drewContent = true;
            } else {
                neededTiles.push_back(tile);
            }
        }

        if (!drewContent && m_pageFmt) {
            if (auto* text = brushes.Get(Theme::TEXT_DISABLED)) {
                wchar_t label[16];
                swprintf_s(label, L"Page %d", layout.pageNum + 1);
                D2D1_RECT_F bounds = { pr.left, pr.top + 24.0f * m_dpr,
                                      pr.right, pr.top + 48.0f * m_dpr };
                ctx->DrawTextW(label, static_cast<UINT32>(wcslen(label)), m_pageFmt.Get(), bounds, text);
            }
        }
    }

    // Draw text selection highlights
    if (m_selection.active && m_selection.page == layout.pageNum && m_document) {
        auto pageText = m_document->GetPageText(layout.pageNum);
        int start = std::min(m_selection.startIndex, m_selection.endIndex);
        int end   = std::max(m_selection.startIndex, m_selection.endIndex);
        float scale = m_state.zoom * m_dpr * (96.0f / BASE_DPI);

        auto hlColors   = GetHighlightColorsForMode(GetReadingMode());
        auto* selBrush  = brushes.Get(hlColors.selFill);
        auto* selBorder = brushes.Get(hlColors.selBorder);

        if (selBrush) {
            std::vector<D2D1_RECT_F> lineRects;
            D2D1_RECT_F currentLine = {};
            bool hasLine = false;

            for (int i = start; i <= end && i < static_cast<int>(pageText.size()); ++i) {
                if (pageText[i].ch == L'\n' || pageText[i].ch == L'\r') {
                    if (hasLine) {
                        lineRects.push_back(currentLine);
                        hasLine = false;
                    }
                    continue;
                }

                const auto& b = pageText[i].bboxPt;
                if (b.right <= b.left || b.bottom <= b.top) continue;

                D2D1_RECT_F charRect = {
                    pr.left + b.left * scale,
                    pr.top  + b.top  * scale,
                    pr.left + b.right * scale,
                    pr.top  + b.bottom * scale
                };

                if (!hasLine) {
                    currentLine = charRect;
                    hasLine = true;
                } else {
                    float lineH = currentLine.bottom - currentLine.top;
                    float charH = charRect.bottom - charRect.top;
                    float vOverlap = std::min(currentLine.bottom, charRect.bottom) - std::max(currentLine.top, charRect.top);
                    bool sameLine = (vOverlap > 0.35f * std::min(lineH, charH));
                    bool adjacent = (charRect.left >= currentLine.left - 2.0f && charRect.left <= currentLine.right + lineH * 1.5f);

                    if (sameLine && adjacent) {
                        currentLine.left   = std::min(currentLine.left, charRect.left);
                        currentLine.right  = std::max(currentLine.right, charRect.right);
                        currentLine.top    = std::min(currentLine.top, charRect.top);
                        currentLine.bottom = std::max(currentLine.bottom, charRect.bottom);
                    } else {
                        lineRects.push_back(currentLine);
                        currentLine = charRect;
                    }
                }
            }
            if (hasLine) {
                lineRects.push_back(currentLine);
            }

            for (const auto& lr : lineRects) {
                // Subtle padding for a sleek continuous ribbon
                D2D1_RECT_F padded = {
                    lr.left  - 1.5f * m_dpr,
                    lr.top   - 0.5f * m_dpr,
                    lr.right + 1.5f * m_dpr,
                    lr.bottom + 0.5f * m_dpr
                };
                D2D1_ROUNDED_RECT rr = { padded, 2.5f * m_dpr, 2.5f * m_dpr };
                ctx->FillRoundedRectangle(rr, selBrush);
                if (selBorder) {
                    ctx->DrawRoundedRectangle(rr, selBorder, 0.75f * m_dpr);
                }
            }
        }
    }

    // Draw search highlights
    if (!m_searchMatches.empty()) {
        float scale = m_state.zoom * m_dpr * (96.0f / BASE_DPI);
        auto hlColors       = GetHighlightColorsForMode(GetReadingMode());
        auto* hlBrush       = brushes.Get(hlColors.searchMatch);
        auto* activeHlBrush = brushes.Get(hlColors.searchMatchActive);
        auto* activeBorder  = brushes.Get(hlColors.searchMatchActiveBorder);

        for (int i = 0; i < static_cast<int>(m_searchMatches.size()); ++i) {
            const auto& sm = m_searchMatches[i];
            if (sm.pageIndex != layout.pageNum) continue;

            D2D1_RECT_F r = {
                pr.left + sm.rectPt.left * scale,
                pr.top  + sm.rectPt.top  * scale,
                pr.left + sm.rectPt.right * scale,
                pr.top  + sm.rectPt.bottom * scale
            };

            bool isActive = (i == m_activeMatchIndex);
            if (isActive) {
                D2D1_ROUNDED_RECT rr = { Math::Inflate(r, 2.0f * m_dpr), 3.0f * m_dpr, 3.0f * m_dpr };
                if (activeHlBrush) ctx->FillRoundedRectangle(rr, activeHlBrush);
                if (activeBorder)  ctx->DrawRoundedRectangle(rr, activeBorder, 1.5f * m_dpr);
            } else {
                D2D1_ROUNDED_RECT rr = { r, 2.0f, 2.0f };
                if (hlBrush) ctx->FillRoundedRectangle(rr, hlBrush);
            }
        }
    }

    // Draw note badges if notes exist on this page
    int noteCount = 0;
    for (const auto& n : m_notes) {
        if (n.page == layout.pageNum) ++noteCount;
    }
    if (noteCount > 0) {
        float badgeW = 76.0f * m_dpr;
        float badgeH = 22.0f * m_dpr;
        D2D1_RECT_F badgeR = {
            pr.right - badgeW - 8.0f * m_dpr,
            pr.top + 8.0f * m_dpr,
            pr.right - 8.0f * m_dpr,
            pr.top + 8.0f * m_dpr + badgeH
        };
        auto* txtBr = brushes.Get(Theme::TEXT_SECONDARY);
        if (m_pageFmt && txtBr) {
            wchar_t noteBuf[32];
            swprintf_s(noteBuf, L"\uE70B %d Note%s", noteCount, noteCount > 1 ? L"s" : L"");
            ctx->DrawTextW(noteBuf, static_cast<UINT32>(wcslen(noteBuf)),
                           m_pageFmt.Get(), badgeR, txtBr);
        }
    }

    // Page border
    auto* borderBr = brushes.Get(Theme::BORDER);
    if (borderBr) {
        D2D1_ROUNDED_RECT rr = { pr, 3.0f, 3.0f };
        ctx->DrawRoundedRectangle(rr, borderBr, 0.75f);
    }
}

void Viewer::PaintScrollbar(ID2D1DeviceContext* ctx, D2D1_RECT_F viewRect) noexcept {
    float totalH = TotalContentHeight();
    if (totalH <= Math::RectHeight(viewRect)) return; // No scrollbar needed

    auto& brushes = m_ctx->Brushes();
    float dpr  = m_dpr;
    float sbW  = SCROLLBAR_W * dpr;
    float viewH = Math::RectHeight(viewRect);

    // Track
    D2D1_RECT_F track = { viewRect.right - sbW, viewRect.top,
                           viewRect.right,       viewRect.bottom };
    auto* trackBr = brushes.Get(Theme::SCROLLBAR_TRACK);
    if (trackBr) ctx->FillRectangle(track, trackBr);

    // Thumb
    float thumbRatio = viewH / totalH;
    float thumbH     = std::max(24.0f * dpr, thumbRatio * viewH);
    float scrollRatio = m_state.scrollY / (totalH - viewH);
    float thumbY      = viewRect.top + scrollRatio * (viewH - thumbH);

    D2D1_RECT_F thumb = { track.left + 1.5f * dpr, thumbY,
                           track.right - 1.5f * dpr, thumbY + thumbH };
    D2D1_COLOR_F thumbCol = m_scrollHovered ? Theme::SCROLLBAR_HOVER : Theme::SCROLLBAR_THUMB;
    auto* thumbBr = brushes.Get(thumbCol);
    if (thumbBr) {
        D2D1_ROUNDED_RECT rr = { thumb, sbW * 0.4f, sbW * 0.4f };
        ctx->FillRoundedRectangle(rr, thumbBr);
    }
}

void Viewer::PaintWelcomeScreen(ID2D1DeviceContext* ctx, D2D1_RECT_F viewRect) noexcept {
    auto& brushes = m_ctx->Brushes();
    float cx = (viewRect.left + viewRect.right)  * 0.5f;
    float cy = (viewRect.top  + viewRect.bottom) * 0.5f;
    float dpr = m_dpr;

    float viewW = Math::RectWidth(viewRect);
    float viewH = Math::RectHeight(viewRect);

    // Dynamic responsive radius: scales gracefully with viewport size
    float rad = std::clamp(std::min(viewW, viewH) * 0.08f, 52.0f * dpr, 96.0f * dpr);
    float ecy = cy - rad * 1.5f;

    // Large nighthawk symbol (geometric vector drawing)
    auto* accBr = brushes.Get(Theme::ACCENT);
    auto* bgViewerBr = brushes.Get(Theme::BG_VIEWER);
    if (accBr && bgViewerBr) {
        D2D1_ELLIPSE sun = { { cx, ecy }, rad, rad };
        ctx->FillEllipse(sun, accBr);
        D2D1_ELLIPSE moon = { { cx + rad * 0.40f, ecy - rad * 0.12f }, rad * 0.86f, rad * 0.86f };
        ctx->FillEllipse(moon, bgViewerBr);
    }

    // Title: use m_largeFmt with prominent dimensions
    float titleH = 48.0f * dpr;
    float titleW = std::clamp(viewW * 0.5f, 300.0f * dpr, 600.0f * dpr);
    if (m_largeFmt) {
        D2D1_RECT_F titleR = { cx - titleW * 0.5f, ecy + rad + 18.0f * dpr,
                               cx + titleW * 0.5f, ecy + rad + 18.0f * dpr + titleH };
        auto* titleBr = brushes.Get(Theme::TEXT_PRIMARY);
        if (titleBr)
            ctx->DrawTextW(L"Nighthawk PDF Reader", 20, m_largeFmt.Get(), titleR, titleBr);
    }

    // Subtitle Hint: use m_bodyFmt
    float hintTop = ecy + rad + 18.0f * dpr + titleH + 2.0f * dpr;
    float hintH   = 30.0f * dpr;
    float hintW   = std::clamp(viewW * 0.7f, 400.0f * dpr, 800.0f * dpr);
    if (m_bodyFmt) {
        D2D1_RECT_F hintR = { cx - hintW * 0.5f, hintTop,
                              cx + hintW * 0.5f, hintTop + hintH };
        auto* hintBr = brushes.Get(Theme::TEXT_DISABLED);
        if (hintBr)
            ctx->DrawTextW(L"Press Ctrl+O to open a PDF, or drag & drop here",
                           48, m_bodyFmt.Get(), hintR, hintBr);
    }

    // Keyboard shortcuts cards
    static constexpr struct { const wchar_t* key; const wchar_t* desc; } hints[] = {
        { L"Ctrl+O",  L"Open file"      },
        { L"Ctrl+D",  L"Dark mode"      },
        { L"Ctrl+K",  L"Command palette"},
        { L"Ctrl+0",  L"Fit width"      },
    };

    float cardStartY = hintTop + hintH + 24.0f * dpr;
    float cardW      = std::clamp(viewW * 0.34f, 340.0f * dpr, 460.0f * dpr);
    float pillW      = 100.0f * dpr;
    float rowH       = 38.0f * dpr;
    float gapY       = 10.0f * dpr;

    ComPtr<IDWriteTextFormat> descFmt;
    m_ctx->GetTextFormat(Theme::FONT_SIZE_BODY, DWRITE_FONT_WEIGHT_NORMAL, descFmt.GetAddressOf());
    if (descFmt) {
        descFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        descFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    for (size_t i = 0; i < sizeof(hints) / sizeof(hints[0]); ++i) {
        float y = cardStartY + static_cast<float>(i) * (rowH + gapY);
        float cardLeft = cx - cardW * 0.5f;
        float cardRight = cx + cardW * 0.5f;

        D2D1_RECT_F keyR  = { cardLeft + 12.0f * dpr, y + 4.0f * dpr,
                              cardLeft + 12.0f * dpr + pillW, y + rowH - 4.0f * dpr };
        D2D1_RECT_F descR = { cardLeft + 24.0f * dpr + pillW, y,
                              cardRight - 16.0f * dpr, y + rowH };

        // Card background
        auto* cardBg = brushes.Get(Theme::BG_ELEVATED);
        if (cardBg) {
            D2D1_ROUNDED_RECT cr = { { cardLeft, y, cardRight, y + rowH }, 8.0f * dpr, 8.0f * dpr };
            ctx->FillRoundedRectangle(cr, cardBg);
        }

        // Key pill background
        auto* pillBg = brushes.Get(Theme::BG_ACTIVE);
        if (pillBg) {
            D2D1_ROUNDED_RECT rr = { keyR, 5.0f * dpr, 5.0f * dpr };
            ctx->FillRoundedRectangle(rr, pillBg);
            auto* bdr = brushes.Get(Theme::BORDER);
            if (bdr) ctx->DrawRoundedRectangle(rr, bdr, 1.0f);
        }

        auto* keyBr = brushes.Get(Theme::TEXT_PRIMARY);
        auto* descBr = brushes.Get(Theme::TEXT_SECONDARY);
        if (keyBr && m_bodyFmt) {
            ctx->DrawTextW(hints[i].key, static_cast<UINT32>(wcslen(hints[i].key)),
                           m_bodyFmt.Get(), keyR, keyBr);
        }
        if (descBr && descFmt) {
            ctx->DrawTextW(hints[i].desc, static_cast<UINT32>(wcslen(hints[i].desc)),
                           descFmt.Get(), descR, descBr);
        }
    }
}

void Viewer::Paint(ID2D1DeviceContext* ctx) noexcept {
    if (!m_ctx) return;
    const auto rect = m_viewRect;
    auto& brushes = m_ctx->Brushes();

    // Background
    auto* bg = brushes.Get(Theme::BG_VIEWER);
    if (bg) ctx->FillRectangle(rect, bg);

    if (!m_state.hasDocument || m_layout.empty()) {
        PaintWelcomeScreen(ctx, rect);
        return;
    }

    // Clip to viewer rect with anti-aliased edges for smooth page borders
    ctx->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // Share tiles across neighboring zoom levels. Include the resolution scale
    // in the raster zoom so the cache distinguishes tiles with different densities.
    const float raster = std::exp2(std::ceil(std::log2(m_state.zoom * m_dpr / 2.5f))) * m_resolutionScale;
    if (!IsZoomAnimating() || m_rasterZoom == 0.0f || m_rasterZoom > raster * 2.0f) {
        if (raster != m_rasterZoom) {
            if (m_rasterZoom > 0.0f) m_previousRasterZoom = m_rasterZoom;
            m_rasterZoom = raster;
        }
    }

    auto firstPage = [&](float top) {
        return std::lower_bound(m_layout.begin(), m_layout.end(), top,
            [](const PageLayout& layout, float y) { return layout.rect.bottom < y; });
    };
    std::vector<TileInfo> neededTiles;
    const float height = Math::RectHeight(rect);
    const float bottom = m_state.scrollY + height;
    for (auto page = firstPage(m_state.scrollY); page != m_layout.end() && page->rect.top < bottom; ++page) {
        PaintPage(ctx, *page, rect, neededTiles);
    }

    if (m_coordinator) {
        if (!IsZoomAnimating()) {
            const float pending = m_wheelScroll.Pending(m_state.scrollY);
            const float above = height * (pending < 0.0f ? 0.5f : 0.16f);
            const float below = height * (pending > 0.0f ? 0.5f : 0.16f);
            D2D1_RECT_F ahead = { rect.left, rect.top - above, rect.right, rect.bottom + below };
            for (auto page = firstPage(m_state.scrollY - above);
                 page != m_layout.end() && page->rect.top < bottom + below; ++page) {
                D2D1_RECT_F bounds = {
                    rect.left + page->rect.left - m_state.scrollX,
                    rect.top + page->rect.top - m_state.scrollY,
                    rect.left + page->rect.right - m_state.scrollX,
                    rect.top + page->rect.bottom - m_state.scrollY
                };
                if (!Math::RectsIntersect(bounds, ahead)) continue;
                auto tiles = TilesInRect(*page, bounds, ahead, m_rasterZoom);
                neededTiles.insert(neededTiles.end(), tiles.begin(), tiles.end());
            }
        }
        m_coordinator->RequestTiles(neededTiles, m_dpr);
    }

    // Scrollbar
    PaintScrollbar(ctx, rect);

    ctx->PopAxisAlignedClip();
}

// ── Helpers ───────────────────────────────────────────────────────────────────
bool Viewer::HitTestPage(D2D1_POINT_2F viewPx, int& outPage, D2D1_POINT_2F& outPt) const noexcept {
    for (const auto& pl : m_layout) {
        D2D1_RECT_F pr = {
            m_viewRect.left + (pl.rect.left  - m_state.scrollX),
            m_viewRect.top  + (pl.rect.top   - m_state.scrollY),
            m_viewRect.left + (pl.rect.right - m_state.scrollX),
            m_viewRect.top  + (pl.rect.bottom - m_state.scrollY)
        };
        if (Math::RectContains(pr, viewPx)) {
            outPage = pl.pageNum;
            float scale = m_state.zoom * m_dpr * (96.0f / BASE_DPI);
            if (scale > 0.001f) {
                outPt.x = (viewPx.x - pr.left) / scale;
                outPt.y = (viewPx.y - pr.top) / scale;
                return true;
            }
        }
    }
    return false;
}

static int FindCharIndexAt(const std::vector<TextQuad>& text, D2D1_POINT_2F pt, float maxDistSq = 1e9f) {
    if (text.empty()) return -1;
    int bestIdx = -1;
    float bestDist = 1e9f;
    for (int i = 0; i < static_cast<int>(text.size()); ++i) {
        if (text[i].ch == L'\n') continue;
        const auto& r = text[i].bboxPt;
        if (pt.x >= r.left && pt.x <= r.right && pt.y >= r.top && pt.y <= r.bottom) {
            return i;
        }
        float cx = (r.left + r.right) * 0.5f;
        float cy = (r.top + r.bottom) * 0.5f;
        float dist = (cx - pt.x) * (cx - pt.x) + (cy - pt.y) * (cy - pt.y);
        if (dist < bestDist) {
            bestDist = dist;
            bestIdx = i;
        }
    }
    if (bestDist < maxDistSq) return bestIdx;
    return -1;
}

void Viewer::SetNotes(const std::vector<NoteItem>& notes) noexcept {
    m_notes = notes;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::ClearSelection() noexcept {
    m_selection.active = false;
    m_selection.text.clear();
    m_selection.startIndex = -1;
    m_selection.endIndex = -1;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::CopySelectionToClipboard() noexcept {
    if (m_selection.text.empty() || !m_hwnd) return;

    if (!OpenClipboard(m_hwnd)) return;
    EmptyClipboard();

    size_t bytes = (m_selection.text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* pMem = GlobalLock(hMem);
        if (pMem) {
            memcpy(pMem, m_selection.text.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
    }
    CloseClipboard();
}

void Viewer::SetSearchHighlights(const std::vector<SearchMatch>& matches, int activeIndex) noexcept {
    m_searchMatches = matches;
    m_activeMatchIndex = activeIndex;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::ClearSearchHighlights() noexcept {
    m_searchMatches.clear();
    m_activeMatchIndex = -1;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Viewer::ScrollToMatch(int index) noexcept {
    if (index < 0 || index >= static_cast<int>(m_searchMatches.size())) return;
    m_activeMatchIndex = index;
    const auto& m = m_searchMatches[index];
    if (m.pageIndex < 0 || m.pageIndex >= static_cast<int>(m_layout.size())) return;
    m_wheelScroll.Reset();
    m_zoomTarget.reset();

    float scale = m_state.zoom * m_dpr * (96.0f / BASE_DPI);
    float matchPageY = m_layout[m.pageIndex].rect.top + m.rectPt.top * scale;
    float viewHeight = Math::RectHeight(m_viewRect);
    float viewCenterY = viewHeight > 0 ? viewHeight * 0.4f : 200.0f;

    m_state.scrollY = matchPageY - viewCenterY;
    m_state.scrollY = std::max(0.0f, m_state.scrollY);
    m_state.currentPage = m.pageIndex;
    ClampScroll();

    if (onPageChanged) onPageChanged(m.pageIndex);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

// ── Input handlers ─────────────────────────────────────────────────────────────
bool Viewer::OnLButtonDown(HWND hwnd, POINT lp) noexcept {
    float px = static_cast<float>(lp.x);
    float py = static_cast<float>(lp.y);
    m_dragStart = { px, py };

    if (!Math::RectContains(m_viewRect, { px, py })) return false;

    // 1. Check note badge click on page
    for (const auto& pl : m_layout) {
        D2D1_RECT_F pr = {
            m_viewRect.left + (pl.rect.left  - m_state.scrollX),
            m_viewRect.top  + (pl.rect.top   - m_state.scrollY),
            m_viewRect.left + (pl.rect.right - m_state.scrollX),
            m_viewRect.top  + (pl.rect.bottom - m_state.scrollY)
        };
        float badgeW = 76.0f * m_dpr, badgeH = 22.0f * m_dpr;
        D2D1_RECT_F badgeR = {
            pr.right - badgeW - 8.0f * m_dpr, pr.top + 8.0f * m_dpr,
            pr.right - 8.0f * m_dpr, pr.top + 8.0f * m_dpr + badgeH
        };
        if (Math::RectContains(badgeR, { px, py })) {
            if (onNoteClicked) onNoteClicked(pl.pageNum);
            return true;
        }
    }

    // 2. Hyperlink click activation is handled in OnLButtonUp.

    // 3. Check text selection
    int page = -1;
    D2D1_POINT_2F pt = {};
    if (m_document && HitTestPage({ px, py }, page, pt)) {
        auto text = m_document->GetPageText(page);
        int charIdx = FindCharIndexAt(text, pt);
        if (charIdx >= 0) {
            m_isSelecting = true;
            m_selection.active = true;
            m_selection.page = page;
            m_selection.startIndex = charIdx;
            m_selection.endIndex = charIdx;
            m_selection.text.clear();
            m_selection.text.push_back(text[charIdx].ch);
            SetCapture(hwnd);
            return true;
        }

        // If they click on an image link or empty space link where there is no text:
        if (m_isOverLink) {
            m_isClickingLink = true;
            SetCapture(hwnd);
            return true;
        }

        // Absorb empty click on page to clear selection
        ClearSelection();
        return true;
    }

    // 4. Background click: clear selection (pan drag has been disabled)
    ClearSelection();

    return true;
}

bool Viewer::OnLButtonUp(HWND /*hwnd*/, POINT lp) noexcept {
    float px = static_cast<float>(lp.x);
    float py = static_cast<float>(lp.y);
    float dx = px - m_dragStart.x;
    float dy = py - m_dragStart.y;
    float distSq = dx * dx + dy * dy;

    if (m_isSelecting) {
        m_isSelecting = false;
        ReleaseCapture();
        // Text selection must NEVER trigger page navigation or link jumps!
        return true;
    }
    if (m_isClickingLink) {
        m_isClickingLink = false;
        ReleaseCapture();
        // Only trigger link if mouse didn't drag (click threshold: 5.0f * m_dpr)
        float maxClickDist = 5.0f * m_dpr;
        if (distSq < (maxClickDist * maxClickDist) && m_isOverLink) {
            if (!m_hoveredLink.uri.empty()) {
                if (onExternalLink) onExternalLink(m_hoveredLink.uri);
                else ShellExecuteW(nullptr, L"open", m_hoveredLink.uri.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            } else if (m_hoveredLink.targetPage >= 0) {
                if (onInternalLink) onInternalLink(m_hoveredLink.targetPage);
                else ScrollToPage(m_hoveredLink.targetPage);
            }
        }
        return true;
    }
    return false;
}

bool Viewer::OnMouseMove(HWND /*hwnd*/, POINT lp) noexcept {
    float px = static_cast<float>(lp.x);
    float py = static_cast<float>(lp.y);

    if (m_isSelecting && m_document) {
        if (m_selection.page >= 0 && m_selection.page < static_cast<int>(m_layout.size())) {
            const auto& pl = m_layout[m_selection.page];
            D2D1_RECT_F pr = {
                m_viewRect.left + (pl.rect.left  - m_state.scrollX),
                m_viewRect.top  + (pl.rect.top   - m_state.scrollY),
                m_viewRect.left + (pl.rect.right - m_state.scrollX),
                m_viewRect.top  + (pl.rect.bottom - m_state.scrollY)
            };
            float scale = m_state.zoom * m_dpr * (96.0f / BASE_DPI);
            if (scale > 0.001f) {
                // Clamp px, py to page rect so dragging into margins smoothly selects text to boundary
                float clampedPx = std::clamp(px, pr.left, pr.right);
                float clampedPy = std::clamp(py, pr.top, pr.bottom);
                D2D1_POINT_2F pt = {
                    (clampedPx - pr.left) / scale,
                    (clampedPy - pr.top) / scale
                };
                auto pageText = m_document->GetPageText(m_selection.page);
                int charIdx = FindCharIndexAt(pageText, pt);
                if (charIdx >= 0) {
                    m_selection.endIndex = charIdx;
                    int start = std::min(m_selection.startIndex, m_selection.endIndex);
                    int end   = std::max(m_selection.startIndex, m_selection.endIndex);
                    m_selection.text.clear();
                    for (int i = start; i <= end && i < static_cast<int>(pageText.size()); ++i) {
                        m_selection.text.push_back(pageText[i].ch);
                    }
                    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
                }
            }
        }
        return true;
    }

    // Check link and text hover
    int hoverPage = -1;
    D2D1_POINT_2F hoverPt = {};
    bool wasOverLink = m_isOverLink;
    m_isOverLink = false;

    if (m_document && HitTestPage({ px, py }, hoverPage, hoverPt)) {
        auto links = m_document->GetPageLinks(hoverPage);
        for (const auto& l : links) {
            if (hoverPt.x >= l.rectPt.left && hoverPt.x <= l.rectPt.right &&
                hoverPt.y >= l.rectPt.top  && hoverPt.y <= l.rectPt.bottom) {
                m_isOverLink = true;
                m_hoveredLink = l;
                break;
            }
        }

        if (m_isOverLink) {
            SetCursor(LoadCursor(nullptr, IDC_HAND));
        } else {
            auto text = m_document->GetPageText(hoverPage);
            int charIdx = FindCharIndexAt(text, hoverPt, 600.0f);
            if (charIdx >= 0) {
                SetCursor(LoadCursor(nullptr, IDC_IBEAM));
            } else {
                SetCursor(LoadCursor(nullptr, IDC_ARROW));
            }
        }
    } else {
        SetCursor(LoadCursor(nullptr, IDC_ARROW));
    }

    if (m_isOverLink != wasOverLink && m_hwnd) {
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    // Scrollbar hover detection
    float sbW = SCROLLBAR_W * m_dpr;
    bool onScrollbar = (px >= m_viewRect.right - sbW);
    if (onScrollbar != m_scrollHovered) {
        m_scrollHovered = onScrollbar;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    return false;
}

bool Viewer::OnMouseWheel(POINT lp, int delta, UINT flags,
                          const WheelScrollSettings& settings) noexcept {
    float px = static_cast<float>(lp.x);
    float py = static_cast<float>(lp.y);

    if (!Math::RectContains(m_viewRect, { px, py })) return false;

    if (delta == 0) return true;
    if (flags & MK_CONTROL) {
        const float factor = std::pow(1.15f, static_cast<float>(delta) / WHEEL_DELTA);
        ZoomBy(factor, settings.animate, py - m_viewRect.top);
    } else {
        const float viewport = Math::RectHeight(m_viewRect);
        const float amount = settings.Distance(delta, viewport, m_dpr);
        if (amount == 0.0f) return true;
        if (settings.animate) {
            m_wheelScroll.Queue(m_state.scrollY, MaxScrollY(), amount, viewport, delta);
        } else {
            ScrollBy(0.0f, amount);
        }
    }
    return true;
}

void Viewer::SetPageBitmap(int pageNum, ID2D1Bitmap1* bitmap) noexcept {
    if (pageNum < 0 || pageNum >= static_cast<int>(m_pageBitmaps.size())) return;
    if (m_pageBitmaps[pageNum]) m_pageBitmaps[pageNum]->Release();
    m_pageBitmaps[pageNum] = bitmap;
    if (bitmap) bitmap->AddRef();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

} // namespace Nighthawk
