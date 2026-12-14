#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — PDFTypes.hpp
// Common data structures for PDF pages, outline, search, and text layout.
// ═══════════════════════════════════════════════════════════════════════════════
#include <string>
#include <vector>
#include <cstdint>
#include <memory>
#include <d2d1_1.h>

namespace Nighthawk {

// ── Outline / Table of Contents ──────────────────────────────────────────────
struct OutlineItem {
    std::wstring               title;
    int                        pageIndex = -1; // -1 if external or not resolved
    std::wstring               uri;            // if external link
    std::vector<OutlineItem>   children;
    bool                       isExpanded = false;
};

// ── PDF Hyperlink ─────────────────────────────────────────────────────────────
struct PDFLink {
    D2D1_RECT_F  rectPt;    // In PDF points (72 DPI)
    int          targetPage = -1;
    std::wstring uri;
};

// ── Search match ──────────────────────────────────────────────────────────────
struct SearchMatch {
    int          pageIndex = 0;
    D2D1_RECT_F  rectPt    = {}; // Bounding box in PDF points
    std::wstring snippet;
};

// ── Character bounding box (for text selection) ──────────────────────────────
struct TextQuad {
    wchar_t     ch;
    D2D1_RECT_F bboxPt;
};

// ── Page Geometry ─────────────────────────────────────────────────────────────
struct PDFPageSize {
    int   pageIndex = 0;
    float widthPt   = 612.0f;
    float heightPt  = 792.0f;
};

// ── Rendered Tile Data (sent from worker thread to UI thread) ─────────────────
struct RenderedTileData {
    int                  pageIndex = 0;
    int                  tileX     = 0;
    int                  tileY     = 0;
    float                zoom      = 1.0f;
    uint32_t             width     = 256;
    uint32_t             height    = 256;
    uint32_t             stride    = 1024; // 256 * 4
    std::vector<uint8_t> bgraPixels;
};

} // namespace Nighthawk
