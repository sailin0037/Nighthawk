#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Sidebar.hpp
// Left tabbed panel: Thumbnails / Outline / Search / Bookmarks.
// Resizable via splitter. Renders in device pixels.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <functional>
#include <vector>
#include <string>
#include <cstdint>

#include "Theme.hpp"
#include "WheelScroll.hpp"
#include "../render/D2DContext.hpp"
#include "../utils/Math.hpp"
#include "../pdf/PDFTypes.hpp"

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

enum class SidebarTab : uint8_t {
    Pages    = 0,
    Outline  = 1,
    Search   = 2,
    Bookmarks = 3,
    TabCount
};

// Thumbnail for sidebar thumbnails panel
struct PageThumbnail {
    ComPtr<ID2D1Bitmap1> bitmap;    // null = placeholder
    float                aspect = 1.0f / 1.414f;
};

class RenderCoordinator;

// Outline node
struct OutlineNode {
    std::wstring label;
    int          page     = 0;
    int          depth    = 0;
    bool         expanded = true;
    uint32_t     id       = 0;
};

// Search result item
struct SearchResultItem {
    int          page = 0;
    std::wstring snippet;
    D2D1_RECT_F  rectPt = {};
};

// Bookmark item
struct BookmarkItem {
    int          page      = 0;
    std::wstring label;
    uint64_t     createdAt = 0;
};

class Sidebar {
public:
    Sidebar() noexcept  = default;
    ~Sidebar()          { Release(); }

    HRESULT Init(D2DContext* ctx, HWND hwnd) noexcept;
    void    Release() noexcept;
    void    OnResize(float physicalH, float dpr) noexcept;

    // Paint. rect = sidebar rect in DEVICE pixels.
    void Paint(ID2D1DeviceContext* ctx, D2D1_RECT_F rect) noexcept;

    // Input (logical coords)
    bool OnLButtonDown(POINT lp, D2D1_RECT_F logRect) noexcept;
    bool OnMouseMove  (POINT lp, D2D1_RECT_F logRect) noexcept;
    void OnMouseLeave () noexcept;
    void OnScroll     (int delta, const WheelScrollSettings& settings) noexcept;
    void AdvanceScroll(float dt) noexcept;
    [[nodiscard]] bool IsScrollAnimating() const noexcept { return m_wheelScroll.Active(); }
    bool OnChar       (wchar_t ch) noexcept;
    bool OnKeyDown    (WPARAM key) noexcept;
    bool OnPaste      (const std::wstring& text) noexcept;

    // Data
    void SetCoordinator     (RenderCoordinator* coordinator) noexcept { m_coordinator = coordinator; }
    void SetThumbnails      (const std::vector<PDFPageSize>& sizes) noexcept;
    void ClearThumbnailBitmaps() noexcept;
    void SetThumbnailBitmap (int pageNum, ComPtr<ID2D1Bitmap1> bmp) noexcept;
    void SetOutline         (std::vector<OutlineNode>&& outline)  noexcept;
    void SetSearchResults   (std::vector<SearchResultItem>&& results) noexcept;
    void SetBookmarks       (std::vector<BookmarkItem>&& bookmarks) noexcept;
    void AddBookmark        (int page, const std::wstring& label = L"") noexcept;
    void RemoveBookmark     (int page) noexcept;
    void ToggleBookmark     (int page) noexcept;
    [[nodiscard]] bool HasBookmark(int page) const noexcept;
    [[nodiscard]] const std::vector<BookmarkItem>& GetBookmarks() const noexcept { return m_bookmarks; }
    void SetCurrentPage     (int pageNum) noexcept;

    // Callbacks
    std::function<void(int page)>  onPageJump;
    std::function<void(int index, int page, D2D1_RECT_F rectPt)> onSearchHitJump;
    std::function<void(const std::wstring&)> onSearch;
    std::function<void()>          onBookmarksChanged;

    [[nodiscard]] SidebarTab ActiveTab() const noexcept { return m_activeTab; }
    [[nodiscard]] const std::wstring& SearchQuery() const noexcept { return m_searchQuery; }
    void SetActiveTab(SidebarTab tab) noexcept {
        m_activeTab = tab;
        m_scrollY   = 0.0f;
        m_wheelScroll.Reset();
    }
    void FocusSearch() noexcept {
        SetActiveTab(SidebarTab::Search);
        m_searchFocused = true;
    }

private:
    void PaintTabBar (ID2D1DeviceContext* ctx, D2D1_RECT_F rect) noexcept;
    void PaintPages  (ID2D1DeviceContext* ctx, D2D1_RECT_F content) noexcept;
    void PaintOutline(ID2D1DeviceContext* ctx, D2D1_RECT_F content) noexcept;
    void PaintSearch (ID2D1DeviceContext* ctx, D2D1_RECT_F content) noexcept;
    void PaintBookmarks(ID2D1DeviceContext* ctx, D2D1_RECT_F content) noexcept;
    void PaintPlaceholderThumb(ID2D1DeviceContext* ctx, D2D1_RECT_F r, int pageNum) noexcept;
    void PaintEmptyState(ID2D1DeviceContext* ctx, D2D1_RECT_F r,
                         const wchar_t* icon, const wchar_t* msg) noexcept;

    [[nodiscard]] D2D1_RECT_F TabRect(int tabIdx, D2D1_RECT_F barRect) const noexcept;
    [[nodiscard]] SidebarTab  HitTab(POINT lp, D2D1_RECT_F logRect) const noexcept;
    [[nodiscard]] float MaxScrollY() const noexcept;
    [[nodiscard]] D2D1_RECT_F ThumbnailSlot(D2D1_RECT_F content, int page) const noexcept;

    D2DContext*               m_ctx         = nullptr;
    HWND                      m_hwnd        = nullptr;
    ComPtr<IDWriteTextFormat> m_tabFmt;
    ComPtr<IDWriteTextFormat> m_bodyFmt;
    ComPtr<IDWriteTextFormat> m_iconFmt;

    float m_dpr       = 1.0f;
    float m_physicalH = 0.0f;

    SidebarTab m_activeTab = SidebarTab::Pages;
    int        m_hoveredTab = -1;

    // Scroll state
    float m_scrollY  = 0.0f;
    ScrollMotion m_wheelScroll;
    int   m_currentPage = 0;
    D2D1_RECT_F m_contentRect = {};   // physical px, set each Paint for OnScroll clamping

    // Data
    std::vector<PageThumbnail>    m_thumbnails;
    int                           m_cacheFirst = 0;
    int                           m_cacheEnd = 0;
    RenderCoordinator*            m_coordinator = nullptr;
    std::vector<OutlineNode>      m_outline;
    std::vector<SearchResultItem> m_searchResults;
    std::vector<BookmarkItem>     m_bookmarks;
    std::wstring                  m_searchQuery;
    bool                          m_searchFocused = false;

    // Tab labels + icons
    static constexpr struct TabDef {
        const wchar_t* icon;
        const wchar_t* label;
    } s_tabs[static_cast<int>(SidebarTab::TabCount)] = {
        { L"\uE7C4", L"Pages"     },
        { L"\uE840", L"Outline"   },
        { L"\uE721", L"Search"    },
        { L"\uE734", L"Bookmarks" }
    };
};

} // namespace Nighthawk
