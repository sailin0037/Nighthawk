// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Sidebar.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "Sidebar.hpp"
#include "../render/RenderCoordinator.hpp"
#include "../utils/Log.hpp"
#include "../utils/Math.hpp"
#include <windowsx.h>

namespace Nighthawk {

HRESULT Sidebar::Init(D2DContext* ctx, HWND hwnd) noexcept {
    m_ctx  = ctx;
    m_hwnd = hwnd;
    m_dpr  = ctx->Metrics().dpr;

    ctx->GetTextFormat(Theme::FONT_SIZE_SMALL, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                       m_tabFmt.GetAddressOf());
    if (m_tabFmt) {
        m_tabFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_tabFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetTextFormat(Theme::FONT_SIZE_SMALL, DWRITE_FONT_WEIGHT_NORMAL,
                       m_bodyFmt.GetAddressOf());
    if (m_bodyFmt) {
        m_bodyFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_bodyFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetIconFormat(Theme::FONT_SIZE_MEDIUM,
                       m_iconFmt.GetAddressOf());
    if (m_iconFmt) {
        m_iconFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_iconFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    RECT rc = {};
    GetClientRect(hwnd, &rc);
    m_physicalH = static_cast<float>(rc.bottom);
    return S_OK;
}

void Sidebar::Release() noexcept {
    m_tabFmt.Reset();
    m_bodyFmt.Reset();
    m_iconFmt.Reset();
    m_thumbnails.clear();
    m_outline.clear();
    m_searchResults.clear();
    m_searchQuery.clear();
}

void Sidebar::OnResize(float physicalH, float dpr) noexcept {
    m_physicalH = physicalH;
    m_dpr       = dpr;
}

// ── Tab bar ────────────────────────────────────────────────────────────────────
D2D1_RECT_F Sidebar::TabRect(int idx, D2D1_RECT_F barRect) const noexcept {
    int count = static_cast<int>(SidebarTab::TabCount);
    float w   = Math::RectWidth(barRect) / count;
    return { barRect.left + w * idx, barRect.top,
             barRect.left + w * (idx + 1), barRect.bottom };
}

SidebarTab Sidebar::HitTab(POINT lp, D2D1_RECT_F rect) const noexcept {
    D2D1_POINT_2F pt = { static_cast<float>(lp.x), static_cast<float>(lp.y) };
    float tabH = Theme::SIDEBAR_TAB_H * m_dpr;
    D2D1_RECT_F barRect = { rect.left, rect.top, rect.right, rect.top + tabH };
    for (int i = 0; i < static_cast<int>(SidebarTab::TabCount); ++i) {
        if (Math::RectContains(TabRect(i, barRect), pt))
            return static_cast<SidebarTab>(i);
    }
    return SidebarTab::TabCount; // None
}

void Sidebar::PaintTabBar(ID2D1DeviceContext* ctx, D2D1_RECT_F rect) noexcept {
    auto& brushes = m_ctx->Brushes();
    float dpr     = m_dpr;

    // Background
    auto* bg = brushes.Get(Theme::BG_ELEVATED);
    if (bg) ctx->FillRectangle(rect, bg);

    // Bottom border
    auto* border = brushes.Get(Theme::BORDER);
    if (border)
        ctx->DrawLine({ rect.left, rect.bottom - 1.0f },
                      { rect.right, rect.bottom - 1.0f }, border, 1.0f);

    int tabCount = static_cast<int>(SidebarTab::TabCount);
    for (int i = 0; i < tabCount; ++i) {
        D2D1_RECT_F r = TabRect(i, rect);
        bool active   = (m_activeTab == static_cast<SidebarTab>(i));
        bool hovered  = (m_hoveredTab == i);

        if (active) {
            auto* activeBg = brushes.Get(Theme::BG_ACTIVE);
            if (activeBg) ctx->FillRectangle(r, activeBg);

            // Accent underline
            auto* accBr = brushes.Get(Theme::ACCENT);
            if (accBr) {
                D2D1_RECT_F line = { r.left + 6.0f * dpr, r.bottom - 2.5f * dpr,
                                     r.right - 6.0f * dpr, r.bottom - 0.5f * dpr };
                D2D1_ROUNDED_RECT rr = { line, 1.5f * dpr, 1.5f * dpr };
                ctx->FillRoundedRectangle(rr, accBr);
            }
        } else if (hovered) {
            auto* hoverBg = brushes.Get(Theme::BG_HOVER);
            if (hoverBg) ctx->FillRectangle(r, hoverBg);
        }

        if (m_iconFmt && s_tabs[i].icon) {
            D2D1_COLOR_F col = active ? Theme::ACCENT : (hovered ? Theme::TEXT_PRIMARY : Theme::TEXT_SECONDARY);
            auto* txtBr = brushes.Get(col);
            if (txtBr) {
                // Icon row
                D2D1_RECT_F iconR = { r.left, r.top, r.right, r.top + (r.bottom - r.top) * 0.58f };
                ctx->DrawTextW(s_tabs[i].icon, 1, m_iconFmt.Get(), iconR, txtBr);
            }
        }

        if (m_tabFmt && s_tabs[i].label) {
            D2D1_COLOR_F col = active ? Theme::TEXT_PRIMARY : Theme::TEXT_DISABLED;
            auto* txtBr = brushes.Get(col);
            if (txtBr) {
                D2D1_RECT_F lblR = { r.left, r.top + (r.bottom - r.top) * 0.55f, r.right, r.bottom };
                ctx->DrawTextW(s_tabs[i].label,
                               static_cast<UINT32>(wcslen(s_tabs[i].label)),
                               m_tabFmt.Get(), lblR, txtBr);
            }
        }
    }
}

void Sidebar::PaintPlaceholderThumb(ID2D1DeviceContext* ctx, D2D1_RECT_F r, int pageNum) noexcept {
    auto& brushes = m_ctx->Brushes();

    // Paper rect
    auto* paper = brushes.Get(Theme::PAGE_BG_DARK);
    if (paper) {
        D2D1_ROUNDED_RECT rr = { Math::Inflate(r, -2.0f * m_dpr), 3.0f * m_dpr, 3.0f * m_dpr };
        ctx->FillRoundedRectangle(rr, paper);
        auto* b = brushes.Get(Theme::BORDER_SUBTLE);
        if (b) ctx->DrawRoundedRectangle(rr, b, 1.0f);
    }

    // Page number text
    if (m_tabFmt) {
        wchar_t buf[8];
        swprintf_s(buf, L"%d", pageNum + 1);
        auto* txtBr = brushes.Get(Theme::TEXT_DISABLED);
        if (txtBr)
            ctx->DrawTextW(buf, static_cast<UINT32>(wcslen(buf)),
                           m_tabFmt.Get(), r, txtBr);
    }
}

void Sidebar::PaintEmptyState(ID2D1DeviceContext* ctx, D2D1_RECT_F r,
                              const wchar_t* icon, const wchar_t* msg) noexcept {
    auto& brushes = m_ctx->Brushes();
    float cy = (r.top + r.bottom) * 0.5f;
    float cx = (r.left + r.right) * 0.5f;
    float dpr = m_dpr;

    if (m_iconFmt && icon) {
        D2D1_RECT_F iconR = { cx - 30.0f * dpr, cy - 40.0f * dpr,
                              cx + 30.0f * dpr, cy };
        auto* br = brushes.Get(Theme::TEXT_DISABLED);
        if (br) ctx->DrawTextW(icon, 1, m_iconFmt.Get(), iconR, br);
    }
    if (m_bodyFmt && msg) {
        D2D1_RECT_F txtR = { r.left + 8.0f * dpr, cy + 4.0f * dpr,
                             r.right - 8.0f * dpr, cy + 40.0f * dpr };
        auto* br = brushes.Get(Theme::TEXT_DISABLED);
        if (br) {
            ComPtr<IDWriteTextFormat> centFmt;
            // create a centered fmt copy
            m_ctx->GetTextFormat(Theme::FONT_SIZE_SMALL, DWRITE_FONT_WEIGHT_NORMAL,
                                 centFmt.GetAddressOf());
            if (centFmt) {
                centFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                centFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
                ctx->DrawTextW(msg, static_cast<UINT32>(wcslen(msg)),
                               centFmt.Get(), txtR, br);
            }
        }
    }
}

D2D1_RECT_F Sidebar::ThumbnailSlot(D2D1_RECT_F content, int page) const noexcept {
    const float pad = 8.0f * m_dpr;
    const float width = std::max(0.0f, Math::RectWidth(content) - 2.0f * pad);
    const float height = width * 1.414f;
    const float y = content.top + pad + page * (height + pad) - m_scrollY * m_dpr;
    return { content.left + pad, y, content.right - pad, y + height };
}

void Sidebar::PaintPages(ID2D1DeviceContext* ctx, D2D1_RECT_F content) noexcept {
    if (m_thumbnails.empty()) {
        PaintEmptyState(ctx, content, L"\uE7C4", L"Open a PDF to\nsee page thumbnails");
        return;
    }

    const auto firstSlot = ThumbnailSlot(content, 0);
    if (Math::RectWidth(firstSlot) <= 0.0f || Math::RectHeight(content) <= 0.0f) return;

    const float stride = Math::RectHeight(firstSlot) + 8.0f * m_dpr;
    const int count = static_cast<int>(m_thumbnails.size());
    const int first = std::clamp(static_cast<int>((content.top - firstSlot.top) / stride), 0, count - 1);
    const int end = std::min(count, static_cast<int>(std::ceil((content.bottom - firstSlot.top) / stride)));
    const int requestFirst = std::max(0, first - 1);
    const int requestEnd = std::min(count, end + 1);
    const int cacheFirst = std::max(0, first - 3);
    const int cacheEnd = std::min(count, end + 3);
    for (int page = m_cacheFirst; page < m_cacheEnd; ++page) {
        if (page < cacheFirst || page >= cacheEnd) m_thumbnails[page].bitmap.Reset();
    }
    m_cacheFirst = cacheFirst;
    m_cacheEnd = cacheEnd;
    if (m_coordinator) m_coordinator->SetThumbnailRange(requestFirst, requestEnd);

    ctx->PushAxisAlignedClip(content, D2D1_ANTIALIAS_MODE_ALIASED);
    for (int page = requestFirst; page < requestEnd; ++page) {
        auto& thumb = m_thumbnails[page];
        const auto slot = ThumbnailSlot(content, page);
        const float width = std::min(Math::RectWidth(slot), Math::RectHeight(slot) * thumb.aspect);
        const float height = width / thumb.aspect;
        const float left = std::round((slot.left + slot.right - width) * 0.5f);
        const float top = std::round((slot.top + slot.bottom - height) * 0.5f);
        const D2D1_RECT_F dest = { left, top, left + std::round(width), top + std::round(height) };

        const float size = std::min(2048.0f, std::max(width, height));
        const auto cached = thumb.bitmap ? thumb.bitmap->GetPixelSize() : D2D1_SIZE_U{};
        if (m_coordinator && std::max(cached.width, cached.height) + 1.0f < size) {
            // Allocate at destination resolution and use small size buckets during resizing.
            m_coordinator->RequestThumbnail(page, std::ceil(size / 64.0f) * 64.0f);
        }

        if (page < first || page >= end) continue;
        if (page == m_currentPage) {
            auto* accent = m_ctx->Brushes().Get(Theme::ACCENT_DIM);
            if (accent) {
                const float radius = 4.0f * m_dpr;
                ctx->FillRoundedRectangle({ Math::Inflate(dest, 3.0f * m_dpr), radius, radius }, accent);
            }
        }

        if (thumb.bitmap) {
            ctx->DrawBitmap(thumb.bitmap.Get(), dest, 1.0f, D2D1_INTERPOLATION_MODE_MULTI_SAMPLE_LINEAR);
        } else {
            PaintPlaceholderThumb(ctx, dest, page);
        }
    }
    ctx->PopAxisAlignedClip();
}

void Sidebar::PaintOutline(ID2D1DeviceContext* ctx, D2D1_RECT_F content) noexcept {
    if (m_outline.empty()) {
        PaintEmptyState(ctx, content, L"\uE840", L"No outline available");
        return;
    }

    ctx->PushAxisAlignedClip(content, D2D1_ANTIALIAS_MODE_ALIASED);

    float dpr  = m_dpr;
    float rowH = 28.0f * dpr;
    float y    = content.top - m_scrollY * dpr;
    float pad  = 8.0f * dpr;

    for (auto& node : m_outline) {
        if (y + rowH < content.top) { y += rowH; continue; }
        if (y > content.bottom)      break;

        D2D1_RECT_F r = { content.left + pad + node.depth * 16.0f * dpr,
                           y, content.right - pad, y + rowH };

        bool isActive = (node.page == m_currentPage);
        if (isActive) {
            auto* bg = m_ctx->Brushes().Get(Theme::BG_ACTIVE);
            if (bg) ctx->FillRectangle(
                { content.left, y, content.right, y + rowH }, bg);
        }

        D2D1_COLOR_F col = isActive ? Theme::ACCENT : Theme::TEXT_PRIMARY;
        auto* br = m_ctx->Brushes().Get(col);
        if (br && m_bodyFmt) {
            ctx->DrawTextW(node.label.c_str(),
                           static_cast<UINT32>(node.label.size()),
                           m_bodyFmt.Get(), r, br, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }

        y += rowH;
    }

    ctx->PopAxisAlignedClip();
}

void Sidebar::PaintSearch(ID2D1DeviceContext* ctx, D2D1_RECT_F content) noexcept {
    float dpr = m_dpr;
    float pad = 8.0f * dpr;
    auto& brushes = m_ctx->Brushes();

    // Search box
    D2D1_RECT_F boxR = { content.left + pad, content.top + pad,
                         content.right - pad, content.top + pad + 28.0f * dpr };
    auto* boxBg = brushes.Get(Theme::BG_APP);
    if (boxBg) {
        D2D1_ROUNDED_RECT rr = { boxR, 4.0f * dpr, 4.0f * dpr };
        ctx->FillRoundedRectangle(rr, boxBg);
    }
    auto* border = brushes.Get(m_searchFocused ? Theme::BORDER_ACTIVE : Theme::BORDER);
    if (border) {
        D2D1_ROUNDED_RECT rr = { boxR, 4.0f * dpr, 4.0f * dpr };
        ctx->DrawRoundedRectangle(rr, border, 1.0f);
    }

    // Text in search box
    D2D1_RECT_F textR = Math::Inflate(boxR, -4.0f * dpr);
    if (!m_searchQuery.empty()) {
        auto* txtBr = brushes.Get(Theme::TEXT_PRIMARY);
        if (txtBr && m_bodyFmt) {
            std::wstring display = m_searchQuery + (m_searchFocused ? L"|" : L"");
            ctx->DrawTextW(display.c_str(), static_cast<UINT32>(display.size()),
                           m_bodyFmt.Get(), textR, txtBr, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    } else if (m_bodyFmt) {
        auto* hint = brushes.Get(Theme::TEXT_DISABLED);
        if (hint) {
            const wchar_t* placeholder = m_searchFocused ? L"|" : L"Search document...";
            ctx->DrawTextW(placeholder, static_cast<UINT32>(wcslen(placeholder)),
                           m_bodyFmt.Get(), textR, hint, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }

    D2D1_RECT_F results = { content.left, content.top + 44.0f * dpr,
                             content.right, content.bottom };
    if (m_searchResults.empty()) {
        PaintEmptyState(ctx, results, L"\uE721",
                        m_searchQuery.empty() ? L"Type to search" : L"No matches found");
    } else {
        ctx->PushAxisAlignedClip(results, D2D1_ANTIALIAS_MODE_ALIASED);
        float y    = results.top - m_scrollY * dpr;
        float rowH = 48.0f * dpr;
        for (auto& res : m_searchResults) {
            if (y + rowH < results.top) { y += rowH; continue; }
            if (y > results.bottom)      break;

            D2D1_RECT_F cardR = { content.left + pad, y, content.right - pad, y + rowH - 4.0f * dpr };
            auto* cardBg = brushes.Get(Theme::BG_ELEVATED);
            if (cardBg) {
                D2D1_ROUNDED_RECT rr = { cardR, 4.0f * dpr, 4.0f * dpr };
                ctx->FillRoundedRectangle(rr, cardBg);
            }

            // Page badge
            wchar_t pageStr[32];
            swprintf_s(pageStr, L"Page %d", res.page + 1);
            D2D1_RECT_F pageR = { cardR.left + 6.0f * dpr, cardR.top + 4.0f * dpr,
                                  cardR.right - 6.0f * dpr, cardR.top + 18.0f * dpr };
            auto* accBr = brushes.Get(Theme::ACCENT);
            if (accBr && m_tabFmt) {
                ctx->DrawTextW(pageStr, static_cast<UINT32>(wcslen(pageStr)),
                               m_tabFmt.Get(), pageR, accBr, D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }

            // Snippet
            D2D1_RECT_F snipR = { cardR.left + 6.0f * dpr, cardR.top + 18.0f * dpr,
                                  cardR.right - 6.0f * dpr, cardR.bottom - 4.0f * dpr };
            auto* br = brushes.Get(Theme::TEXT_PRIMARY);
            if (br && m_bodyFmt) {
                ctx->DrawTextW(res.snippet.c_str(), static_cast<UINT32>(res.snippet.size()),
                               m_bodyFmt.Get(), snipR, br, D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }

            y += rowH;
        }
        ctx->PopAxisAlignedClip();
    }
}

void Sidebar::PaintBookmarks(ID2D1DeviceContext* ctx, D2D1_RECT_F content) noexcept {
    float dpr = m_dpr;
    float pad = 8.0f * dpr;
    auto& brushes = m_ctx->Brushes();

    // "+ Add Bookmark" button
    D2D1_RECT_F btnR = { content.left + pad, content.top + 6.0f * dpr,
                         content.right - pad, content.top + 34.0f * dpr };
    bool currentBookmarked = HasBookmark(m_currentPage);
    auto* btnBg = brushes.Get(currentBookmarked ? Theme::BG_ACTIVE : Theme::BG_ELEVATED);
    if (btnBg) {
        D2D1_ROUNDED_RECT rr = { btnR, 4.0f * dpr, 4.0f * dpr };
        ctx->FillRoundedRectangle(rr, btnBg);
    }
    auto* btnBorder = brushes.Get(currentBookmarked ? Theme::ACCENT : Theme::BORDER);
    if (btnBorder) {
        D2D1_ROUNDED_RECT rr = { btnR, 4.0f * dpr, 4.0f * dpr };
        ctx->DrawRoundedRectangle(rr, btnBorder, 1.0f);
    }
    if (m_tabFmt) {
        auto* txtBr = brushes.Get(currentBookmarked ? Theme::ACCENT : Theme::TEXT_PRIMARY);
        if (txtBr) {
            std::wstring label = currentBookmarked ? L"★ Page Bookmarked" : L"+ Bookmark Current Page";
            ctx->DrawTextW(label.c_str(), static_cast<UINT32>(label.size()),
                           m_tabFmt.Get(), btnR, txtBr);
        }
    }

    D2D1_RECT_F listRect = { content.left, content.top + 40.0f * dpr,
                             content.right, content.bottom };

    if (m_bookmarks.empty()) {
        PaintEmptyState(ctx, listRect, L"\uE734", L"No bookmarks yet\nPress Ctrl+Shift+B or click above");
        return;
    }

    ctx->PushAxisAlignedClip(listRect, D2D1_ANTIALIAS_MODE_ALIASED);
    float y    = listRect.top - m_scrollY * dpr;
    float rowH = 46.0f * dpr;

    for (const auto& bm : m_bookmarks) {
        if (y + rowH < listRect.top) { y += rowH; continue; }
        if (y > listRect.bottom)      break;

        D2D1_RECT_F cardR = { content.left + pad, y,
                              content.right - pad, y + rowH - 4.0f * dpr };
        bool isCurrent = (bm.page == m_currentPage);

        auto* cardBg = brushes.Get(isCurrent ? Theme::BG_ACTIVE : Theme::BG_ELEVATED);
        if (cardBg) {
            D2D1_ROUNDED_RECT rr = { cardR, 4.0f * dpr, 4.0f * dpr };
            ctx->FillRoundedRectangle(rr, cardBg);
        }

        // Left accent strip
        auto* stripBr = brushes.Get(Theme::ACCENT);
        if (stripBr) {
            D2D1_RECT_F strip = { cardR.left, cardR.top + 4.0f * dpr,
                                  cardR.left + 3.0f * dpr, cardR.bottom - 4.0f * dpr };
            D2D1_ROUNDED_RECT rr = { strip, 1.5f, 1.5f };
            ctx->FillRoundedRectangle(rr, stripBr);
        }

        // Page text
        if (m_bodyFmt) {
            wchar_t pageStr[32];
            swprintf_s(pageStr, L"Page %d", bm.page + 1);
            D2D1_RECT_F pageR = { cardR.left + 10.0f * dpr, cardR.top + 4.0f * dpr,
                                  cardR.right - 28.0f * dpr, cardR.top + 20.0f * dpr };
            auto* pBr = brushes.Get(Theme::ACCENT);
            if (pBr) ctx->DrawTextW(pageStr, static_cast<UINT32>(wcslen(pageStr)),
                                    m_bodyFmt.Get(), pageR, pBr, D2D1_DRAW_TEXT_OPTIONS_CLIP);

            D2D1_RECT_F labelR = { cardR.left + 10.0f * dpr, cardR.top + 20.0f * dpr,
                                   cardR.right - 28.0f * dpr, cardR.bottom - 2.0f * dpr };
            auto* tBr = brushes.Get(Theme::TEXT_SECONDARY);
            if (tBr && !bm.label.empty()) {
                ctx->DrawTextW(bm.label.c_str(), static_cast<UINT32>(bm.label.size()),
                               m_bodyFmt.Get(), labelR, tBr, D2D1_DRAW_TEXT_OPTIONS_CLIP);
            }
        }

        // Delete '✕' button
        if (m_bodyFmt) {
            D2D1_RECT_F delR = { cardR.right - 24.0f * dpr, cardR.top + 4.0f * dpr,
                                 cardR.right - 4.0f * dpr, cardR.top + 24.0f * dpr };
            auto* delBr = brushes.Get(Theme::TEXT_DISABLED);
            if (delBr) ctx->DrawTextW(L"✕", 1, m_bodyFmt.Get(), delR, delBr);
        }

        y += rowH;
    }

    ctx->PopAxisAlignedClip();
}

void Sidebar::Paint(ID2D1DeviceContext* ctx, D2D1_RECT_F rect) noexcept {
    if (!m_ctx) return;
    auto& brushes = m_ctx->Brushes();
    float dpr = m_dpr;

    // Panel background
    auto* bg = brushes.Get(Theme::BG_PANEL);
    if (bg) ctx->FillRectangle(rect, bg);

    // Right border
    auto* border = brushes.Get(Theme::BORDER);
    if (border)
        ctx->DrawLine({ rect.right - 1.0f, rect.top },
                      { rect.right - 1.0f, rect.bottom }, border, 1.0f);

    // Tab bar
    float tabH = Theme::SIDEBAR_TAB_H * dpr;
    D2D1_RECT_F tabRect = { rect.left, rect.top, rect.right, rect.top + tabH };
    PaintTabBar(ctx, tabRect);

    // Content area
    D2D1_RECT_F content = { rect.left, rect.top + tabH, rect.right - 1.0f, rect.bottom };
    m_contentRect = content;
    m_scrollY = std::min(m_scrollY, MaxScrollY());
    if (m_activeTab != SidebarTab::Pages && m_coordinator)
        m_coordinator->SetThumbnailRange(0, 0);

    switch (m_activeTab) {
        case SidebarTab::Pages:     PaintPages   (ctx, content); break;
        case SidebarTab::Outline:   PaintOutline (ctx, content); break;
        case SidebarTab::Search:    PaintSearch  (ctx, content); break;
        case SidebarTab::Bookmarks: PaintBookmarks(ctx, content); break;
        default: break;
    }
}

// ── Input ─────────────────────────────────────────────────────────────────────
bool Sidebar::OnLButtonDown(POINT lp, D2D1_RECT_F rect) noexcept {
    D2D1_POINT_2F pt = { static_cast<float>(lp.x), static_cast<float>(lp.y) };
    if (!Math::RectContains(rect, pt)) return false;

    SidebarTab hit = HitTab(lp, rect);
    LOG_TRACE("Sidebar::OnLButtonDown lp=(%ld, %ld) hitTab=%d activeTab=%d rect=[%.1f, %.1f, %.1f, %.1f]",
             lp.x, lp.y, static_cast<int>(hit), static_cast<int>(m_activeTab),
             rect.left, rect.top, rect.right, rect.bottom);
    if (hit != SidebarTab::TabCount && hit != m_activeTab) {
        SetActiveTab(hit);
        m_searchFocused = false;
        if (m_hwnd) {
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return true;
    }

    float tabH = Theme::SIDEBAR_TAB_H * m_dpr;
    float contentTop = rect.top + tabH;
    float ptX = static_cast<float>(lp.x);
    float ptY = static_cast<float>(lp.y);
    if (ptY < contentTop || ptY > rect.bottom || ptX < rect.left || ptX > rect.right) return false;

    if (m_activeTab == SidebarTab::Pages) {
        D2D1_RECT_F content = { rect.left, contentTop, rect.right - 1.0f, rect.bottom };
        const auto first = ThumbnailSlot(content, 0);
        const float stride = Math::RectHeight(first) + 8.0f * m_dpr;
        const int page = static_cast<int>((ptY - first.top) / stride);
        if (page >= 0 && page < static_cast<int>(m_thumbnails.size()) &&
            Math::RectContains(ThumbnailSlot(content, page), pt)) {
            if (onPageJump) onPageJump(page);
            return true;
        }
    } else if (m_activeTab == SidebarTab::Outline) {
        float rowH = 28.0f * m_dpr;
        float relY = (ptY - contentTop) + m_scrollY * m_dpr;
        int idx = static_cast<int>(relY / rowH);
        if (idx >= 0 && idx < static_cast<int>(m_outline.size())) {
            if (onPageJump) onPageJump(m_outline[idx].page);
            return true;
        }
    } else if (m_activeTab == SidebarTab::Search) {
        D2D1_RECT_F boxR = { rect.left + 8.0f * m_dpr, contentTop + 8.0f * m_dpr,
                             rect.right - 8.0f * m_dpr, contentTop + 36.0f * m_dpr };
        if (Math::RectContains(boxR, { ptX, ptY })) {
            m_searchFocused = true;
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
            return true;
        }
        m_searchFocused = false;

        float resultsTop = contentTop + 44.0f * m_dpr;
        if (ptY >= resultsTop) {
            float relY = (ptY - resultsTop) + m_scrollY * m_dpr;
            float rowH = 48.0f * m_dpr;
            int idx = static_cast<int>(relY / rowH);
            if (idx >= 0 && idx < static_cast<int>(m_searchResults.size())) {
                if (onSearchHitJump) {
                    onSearchHitJump(idx, m_searchResults[idx].page, m_searchResults[idx].rectPt);
                } else if (onPageJump) {
                    onPageJump(m_searchResults[idx].page);
                }
                return true;
            }
        }
    } else if (m_activeTab == SidebarTab::Bookmarks) {
        D2D1_RECT_F btnR = { rect.left + 8.0f * m_dpr, contentTop + 6.0f * m_dpr,
                             rect.right - 8.0f * m_dpr, contentTop + 34.0f * m_dpr };
        if (Math::RectContains(btnR, { ptX, ptY })) {
            ToggleBookmark(m_currentPage);
            return true;
        }

        float listTop = contentTop + 40.0f * m_dpr;
        if (ptY >= listTop) {
            float relY = (ptY - listTop) + m_scrollY * m_dpr;
            float rowH = 46.0f * m_dpr;
            int idx = static_cast<int>(relY / rowH);
            if (idx >= 0 && idx < static_cast<int>(m_bookmarks.size())) {
                float cardTop = listTop + idx * rowH - m_scrollY * m_dpr;
                D2D1_RECT_F cardR = { rect.left + 8.0f * m_dpr, cardTop,
                                      rect.right - 8.0f * m_dpr, cardTop + rowH - 4.0f * m_dpr };
                D2D1_RECT_F delR = { cardR.right - 24.0f * m_dpr, cardR.top + 4.0f * m_dpr,
                                     cardR.right - 4.0f * m_dpr, cardR.top + 24.0f * m_dpr };
                if (Math::RectContains(delR, { ptX, ptY })) {
                    RemoveBookmark(m_bookmarks[idx].page);
                    return true;
                }
                if (onPageJump) onPageJump(m_bookmarks[idx].page);
                return true;
            }
        }
    }

    return false;
}

bool Sidebar::OnMouseMove(POINT lp, D2D1_RECT_F rect) noexcept {
    D2D1_POINT_2F pt = { static_cast<float>(lp.x), static_cast<float>(lp.y) };
    if (!Math::RectContains(rect, pt)) {
        if (m_hoveredTab >= 0) {
            m_hoveredTab = -1;
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return false;
    }

    SidebarTab hit = HitTab(lp, rect);
    int newHov = (hit != SidebarTab::TabCount) ? static_cast<int>(hit) : -1;
    if (newHov != m_hoveredTab) {
        m_hoveredTab = newHov;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }
    return false;
}

void Sidebar::OnMouseLeave() noexcept {
    if (m_hoveredTab >= 0) {
        m_hoveredTab = -1;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

float Sidebar::MaxScrollY() const noexcept {
    float dpr  = m_dpr;
    float gap  = 8.0f * dpr;
    float pad  = 8.0f * dpr;
    float viewportH = m_contentRect.bottom - m_contentRect.top;
    float contentPx = 0.0f;

    switch (m_activeTab) {
        case SidebarTab::Pages: {
            const float height = Math::RectHeight(ThumbnailSlot(m_contentRect, 0));
            contentPx = gap + static_cast<float>(m_thumbnails.size()) * (height + gap);
            break;
        }
        case SidebarTab::Outline:
            contentPx = m_outline.size() * 28.0f * dpr;
            break;
        case SidebarTab::Search: {
            float head = pad + 28.0f * dpr + 8.0f * dpr;   // search box + divider
            contentPx = head + m_searchResults.size() * 48.0f * dpr;
            break;
        }
        case SidebarTab::Bookmarks: {
            float btn = 40.0f * dpr;                        // "+ Add Bookmark" button + margin
            contentPx = btn + m_bookmarks.size() * 46.0f * dpr;
            break;
        }
        default:
            break;
    }

    return std::max(0.0f, (contentPx - viewportH) / dpr);
}

void Sidebar::OnScroll(int delta, const WheelScrollSettings& settings) noexcept {
    const float viewport = Math::RectHeight(m_contentRect) / m_dpr;
    const float amount = settings.Distance(delta, viewport, 1.0f);
    if (amount == 0.0f) return;

    if (settings.animate) {
        m_wheelScroll.Queue(m_scrollY, MaxScrollY(), amount, viewport, delta);
    } else {
        m_wheelScroll.Reset();
        m_scrollY = std::clamp(m_scrollY + amount, 0.0f, MaxScrollY());
    }

    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Sidebar::AdvanceScroll(float dt) noexcept {
    if (m_wheelScroll.Active())
        m_scrollY = m_wheelScroll.Advance(m_scrollY, MaxScrollY(), dt);
}

bool Sidebar::OnChar(wchar_t ch) noexcept {
    if (m_activeTab != SidebarTab::Search || !m_searchFocused) return false;
    if (ch >= 32) {
        m_searchQuery.push_back(ch);
        if (onSearch) onSearch(m_searchQuery);
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        return true;
    }
    return false;
}

bool Sidebar::OnKeyDown(WPARAM key) noexcept {
    if (m_activeTab != SidebarTab::Search || !m_searchFocused) return false;
    if (key == VK_BACK) {
        if (!m_searchQuery.empty()) {
            m_searchQuery.pop_back();
            if (onSearch) onSearch(m_searchQuery);
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return true;
    }
    if (key == VK_ESCAPE) {
        m_searchQuery.clear();
        m_searchResults.clear();
        m_searchFocused = false;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        return true;
    }
    if (key == VK_RETURN) {
        // Enter jumps to the first result (latest delivered set)
        if (!m_searchResults.empty() && onSearchHitJump) {
            const auto& first = m_searchResults[0];
            onSearchHitJump(0, first.page, first.rectPt);
        }
        return true;
    }
    return false;
}

bool Sidebar::OnPaste(const std::wstring& text) noexcept {
    if (m_activeTab != SidebarTab::Search || !m_searchFocused) return false;
    if (text.empty()) return false;

    m_searchQuery += text;
    if (onSearch) onSearch(m_searchQuery);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    return true;
}

// ── Data setters ──────────────────────────────────────────────────────────────
void Sidebar::SetThumbnails(const std::vector<PDFPageSize>& sizes) noexcept {
    m_thumbnails.clear();
    m_thumbnails.resize(sizes.size());
    for (size_t i = 0; i < sizes.size(); ++i) {
        if (sizes[i].widthPt > 0.0f && sizes[i].heightPt > 0.0f)
            m_thumbnails[i].aspect = sizes[i].widthPt / sizes[i].heightPt;
    }
    m_cacheFirst = m_cacheEnd = 0;
    m_scrollY = 0.0f;
    m_wheelScroll.Reset();
    m_currentPage = 0;
}

void Sidebar::ClearThumbnailBitmaps() noexcept {
    for (int page = m_cacheFirst; page < m_cacheEnd; ++page) m_thumbnails[page].bitmap.Reset();
}

void Sidebar::SetThumbnailBitmap(int page, ComPtr<ID2D1Bitmap1> bmp) noexcept {
    if (page < m_cacheFirst || page >= m_cacheEnd) return;
    m_thumbnails[page].bitmap = std::move(bmp);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Sidebar::SetOutline(std::vector<OutlineNode>&& outline) noexcept {
    m_outline = std::move(outline);
}

void Sidebar::SetSearchResults(std::vector<SearchResultItem>&& results) noexcept {
    m_searchResults = std::move(results);
    if (m_activeTab == SidebarTab::Search) {
        m_scrollY = 0.0f;
        m_wheelScroll.Reset();
    }
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Sidebar::SetCurrentPage(int pageNum) noexcept {
    m_currentPage = pageNum;
}

void Sidebar::SetBookmarks(std::vector<BookmarkItem>&& bookmarks) noexcept {
    m_bookmarks = std::move(bookmarks);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Sidebar::AddBookmark(int page, const std::wstring& label) noexcept {
    if (HasBookmark(page)) return;
    BookmarkItem bm;
    bm.page = page;
    bm.label = label.empty() ? (L"Page " + std::to_wstring(page + 1)) : label;
    bm.createdAt = GetTickCount64();
    m_bookmarks.push_back(std::move(bm));
    std::sort(m_bookmarks.begin(), m_bookmarks.end(), [](const BookmarkItem& a, const BookmarkItem& b) {
        return a.page < b.page;
    });
    if (onBookmarksChanged) onBookmarksChanged();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Sidebar::RemoveBookmark(int page) noexcept {
    auto it = std::remove_if(m_bookmarks.begin(), m_bookmarks.end(), [page](const BookmarkItem& b) {
        return b.page == page;
    });
    if (it != m_bookmarks.end()) {
        m_bookmarks.erase(it, m_bookmarks.end());
        if (onBookmarksChanged) onBookmarksChanged();
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void Sidebar::ToggleBookmark(int page) noexcept {
    if (HasBookmark(page)) {
        RemoveBookmark(page);
    } else {
        AddBookmark(page);
    }
}

bool Sidebar::HasBookmark(int page) const noexcept {
    return std::any_of(m_bookmarks.begin(), m_bookmarks.end(), [page](const BookmarkItem& b) {
        return b.page == page;
    });
}

} // namespace Nighthawk
