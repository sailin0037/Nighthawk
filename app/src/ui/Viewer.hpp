#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Viewer.hpp
// Central PDF viewport. Renders cached page tiles + placeholder rects.
// Handles pan (drag), Ctrl+Scroll zoom, keyboard navigation.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <functional>
#include <vector>

#include "Theme.hpp"
#include "ReadingMode.hpp"
#include "WheelScroll.hpp"
#include "Toolbar.hpp"
#include "NotesPanel.hpp"
#include "../render/D2DContext.hpp"
#include "../render/TileRenderer.hpp"
#include "../render/TextureCache.hpp"
#include "../pdf/PDFTypes.hpp"
#include "../pdf/Document.hpp"
#include "../utils/Math.hpp"
#include "../utils/Timer.hpp"

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

// ── Text selection on page ───────────────────────────────────────────────────
struct TextSelection {
    int          page       = -1;
    int          startIndex = -1;
    int          endIndex   = -1;
    std::wstring text;
    bool         active     = false;
};

// ── Page layout entry (computed by PageComposer) ──────────────────────────────
struct PageLayout {
    int          pageNum    = 0;
    D2D1_RECT_F  rect       = {};  // Position in viewport DEVICE pixels (scrolled space)
    float        widthPt    = 612.0f;  // PDF points
    float        heightPt   = 792.0f;
    bool         hasContent = false;
};

// ── ViewerState ────────────────────────────────────────────────────────────────
struct ViewerState {
    float  scrollX     = 0.0f;   // Horizontal scroll offset in device pixels
    float  scrollY     = 0.0f;   // Vertical scroll offset in device pixels
    float  zoom        = 1.0f;   // 1.0 = 100% (1pt = 1 device px at DPR=1)
    int    firstPage   = 0;      // First visible page
    int    currentPage = 0;      // Page with largest viewport coverage
    int    totalPages  = 0;
    bool   hasDocument = false;
};

class Viewer {
public:
    Viewer() noexcept  = default;
    ~Viewer()          { Release(); }

    HRESULT Init(D2DContext* ctx, HWND hwnd) noexcept;
    void    Release() noexcept;
    void    OnResize(D2D1_RECT_F rect, float dpr) noexcept;

    // Paint the current viewport in device pixels.
    void Paint(ID2D1DeviceContext* ctx) noexcept;

    // Layout: call when document opens or zoom changes
    void SetPageCount(int count, float widthPt = 612.0f, float heightPt = 792.0f) noexcept;
    void SetPageSizes(const std::vector<PDFPageSize>& sizes) noexcept;
    void SetRenderResolutionPercent(int percent) noexcept;
    void SetCoordinator(class RenderCoordinator* coord) noexcept { m_coordinator = coord; }
    void SetTextureCache(class TextureCache* cache) noexcept { m_cache = cache; }
    void ComputeLayout(D2D1_RECT_F viewRect) noexcept;

    // Navigation
    void ZoomBy(float factor, bool animate, std::optional<float> viewY = std::nullopt) noexcept;
    void AdvanceZoom(float dt) noexcept;
    [[nodiscard]] bool IsZoomAnimating() const noexcept { return m_zoomTarget.has_value(); }
    void ZoomTo(float absoluteZoom) noexcept;
    void FitWidth(D2D1_RECT_F viewRect) noexcept;
    void ScrollBy(float dx, float dy) noexcept;
    void AdvanceScroll(float dt) noexcept;
    [[nodiscard]] bool IsScrollAnimating() const noexcept { return m_wheelScroll.Active(); }
    void ScrollToPage(int page) noexcept;
    void NextPage() noexcept;
    void PrevPage() noexcept;

    // Input (logical coords)
    bool OnLButtonDown(HWND hwnd, POINT logPt) noexcept;
    bool OnLButtonUp  (HWND hwnd, POINT logPt) noexcept;
    bool OnMouseMove  (HWND hwnd, POINT logPt) noexcept;
    bool OnMouseWheel (POINT pt, int delta, UINT flags, const WheelScrollSettings& settings) noexcept;

    // Page bitmap injection (called by render workers when tile is ready)
    // Phase 1: whole-page bitmap per page (no tiling yet)
    void SetPageBitmap(int pageNum, ID2D1Bitmap1* bitmap) noexcept;

    // Callbacks
    std::function<void(int page)>  onPageChanged;
    std::function<void(float zoom)> onZoomChanged;
    std::function<void(const std::wstring& uri)> onExternalLink;
    std::function<void(int page)>                onInternalLink;
    std::function<void(int page)>                onNoteClicked;

    void SetDocument(std::shared_ptr<Document> doc) noexcept { m_document = std::move(doc); }
    void SetNotes(const std::vector<NoteItem>& notes) noexcept;

    [[nodiscard]] bool HasSelection() const noexcept { return !m_selection.text.empty(); }
    [[nodiscard]] const std::wstring& SelectedText() const noexcept { return m_selection.text; }
    void ClearSelection() noexcept;
    void CopySelectionToClipboard() noexcept;

    [[nodiscard]] const ViewerState& State()  const noexcept { return m_state; }
    [[nodiscard]] float ZoomLevel()           const noexcept { return m_state.zoom; }
    [[nodiscard]] int   CurrentPage()         const noexcept { return m_state.currentPage; }

    // Search highlights
    void SetSearchHighlights(const std::vector<SearchMatch>& matches, int activeIndex = -1) noexcept;
    void ClearSearchHighlights() noexcept;
    void ScrollToMatch(int index) noexcept;
    [[nodiscard]] int MatchCount() const noexcept { return static_cast<int>(m_searchMatches.size()); }
    [[nodiscard]] int ActiveMatchIndex() const noexcept { return m_activeMatchIndex; }

    void SetReadingMode(ReadingMode mode) noexcept { m_readingMode = mode; }
    [[nodiscard]] ReadingMode GetReadingMode() const noexcept;
    void SetAutoFitWidth(bool fit) noexcept { m_autoFitWidth = fit; }
    [[nodiscard]] bool IsAutoFitWidth() const noexcept { return m_autoFitWidth; }

private:
    void ClampScroll() noexcept;
    void ApplyZoom(float zoom) noexcept;
    void SetScrollY(float y) noexcept;
    [[nodiscard]] float MaxScrollY() const noexcept;
    [[nodiscard]] bool HitTestPage(D2D1_POINT_2F viewPx, int& outPage, D2D1_POINT_2F& outPt) const noexcept;
    void PaintPage(ID2D1DeviceContext* ctx, const PageLayout& layout,
                   D2D1_RECT_F viewRect, std::vector<TileInfo>& neededTiles) noexcept;
    void PaintDropShadow(ID2D1DeviceContext* ctx, D2D1_RECT_F r) noexcept;
    void PaintScrollbar(ID2D1DeviceContext* ctx, D2D1_RECT_F viewRect) noexcept;
    void PaintWelcomeScreen(ID2D1DeviceContext* ctx, D2D1_RECT_F viewRect) noexcept;
    [[nodiscard]] int   FindCurrentPage() const noexcept;
    [[nodiscard]] int   FindPageNear(float y) const noexcept;
    [[nodiscard]] float TotalContentHeight() const noexcept;

    D2DContext*               m_ctx        = nullptr;
    HWND                      m_hwnd       = nullptr;
    ComPtr<IDWriteTextFormat> m_pageFmt;
    ComPtr<IDWriteTextFormat> m_largeFmt;
    ComPtr<IDWriteTextFormat> m_bodyFmt;

    float m_dpr     = 1.0f;
    D2D1_RECT_F m_viewRect = {};

    ViewerState             m_state;
    std::vector<PageLayout> m_layout;

    // Per-page bitmaps (Phase 1, replaced by tiles in Phase 2)
    std::vector<ID2D1Bitmap1*> m_pageBitmaps;

    ScrollMotion m_wheelScroll;
    std::optional<float> m_zoomTarget;
    int   m_zoomPage = 0;
    float m_zoomPageFraction = 0.0f;
    float m_zoomAnchorY = 0.0f;
    float m_rasterZoom = 0.0f;
    float m_previousRasterZoom = 0.0f;
    float m_resolutionScale = 1.0f;

    // Scrollbar hover
    bool  m_scrollHovered = false;

    // Renderer pipeline integration
    class RenderCoordinator* m_coordinator = nullptr;
    class TextureCache*      m_cache       = nullptr;

    // Document and annotations
    std::shared_ptr<Document> m_document;
    std::vector<NoteItem>     m_notes;

    // Selection & links
    TextSelection             m_selection;
    bool                      m_isSelecting = false;
    bool                      m_isClickingLink = false;
    D2D1_POINT_2F             m_dragStart = {0,0};
    PDFLink                   m_hoveredLink;
    bool                      m_isOverLink  = false;

    // Search highlights
    std::vector<SearchMatch>  m_searchMatches;
    int                       m_activeMatchIndex = -1;

    // Mode state
    ReadingMode               m_readingMode = ReadingMode::SmartInvert;
    bool                      m_autoFitWidth = true;

    // Page geometry constants
    static constexpr float BASE_DPI   = 72.0f; // PDF points at 72 DPI
    static constexpr float ZOOM_MIN   = 0.10f;
    static constexpr float ZOOM_MAX   = 8.00f;
    static constexpr float SCROLLBAR_W = 8.0f;
};

} // namespace Nighthawk
