#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — RenderCoordinator.hpp
// Bridges UI thread viewport requirements with background ThreadPool rendering.
// Zero PDF work happens on the UI thread.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <wrl/client.h>
#include <memory>
#include <unordered_set>
#include <mutex>
#include <deque>
#include "../thread/ThreadPool.hpp"
#include "../pdf/Document.hpp"
#include "TextureCache.hpp"
#include "TileRenderer.hpp"
#include "D2DContext.hpp"
#include "../ui/ReadingMode.hpp"

namespace Nighthawk {

// Custom Windows messages for async completions
static constexpr UINT WM_NIGHTHAWK_TILE_READY      = WM_APP + 101;
static constexpr UINT WM_NIGHTHAWK_THUMBNAIL_READY = WM_APP + 102;
static constexpr UINT WM_NIGHTHAWK_SEARCH_READY    = WM_APP + 103;

class RenderCoordinator {
public:
    RenderCoordinator(HWND hwnd, ThreadPool* pool, TextureCache* cache) noexcept
        : m_hwnd(hwnd), m_pool(pool), m_cache(cache) {}
    ~RenderCoordinator() noexcept;

    void SetDocument(std::shared_ptr<Document> doc) noexcept {
        m_renderGeneration.fetch_add(1, std::memory_order_acq_rel);
        CancelPending();
        {
            std::lock_guard<std::mutex> lock(m_searchMutex);
            m_searchPendingQuery.clear();
            m_searchResults.clear();
        }
        if (m_cache) m_cache->Clear();
        m_doc = std::move(doc);
    }

    void SetReadingMode(ReadingMode mode) noexcept {
        if (m_mode != mode) {
            m_renderGeneration.fetch_add(1, std::memory_order_acq_rel);
            m_mode = mode;
            CancelPending();
            if (m_cache) m_cache->Clear();
        }
    }

    // Called on UI thread during Viewer::Paint to request visible tiles
    void RequestTiles(
        const std::vector<TileInfo>& visibleTiles,
        float dpr) noexcept;

    // Request a page thumbnail (scaled to maxDimPx)
    void SetThumbnailRange(int first, int end) noexcept;
    void RequestThumbnail(int pageIndex, float maxDimPx) noexcept;

    // Called on UI thread when WM_NIGHTHAWK_TILE_READY is received
    void ProcessCompletedTiles(D2DContext* d2d) noexcept;

    // Called on UI thread when WM_NIGHTHAWK_THUMBNAIL_READY is received
    std::vector<std::pair<int, ComPtr<ID2D1Bitmap1>>> ProcessCompletedThumbnails(D2DContext* d2d) noexcept;

    // Async full-document search. Latest query wins; results delivered
    // via WM_NIGHTHAWK_SEARCH_READY. Safe to call on every keystroke.
    void SearchAsync(const std::wstring& query) noexcept;

    // Called on UI thread when WM_NIGHTHAWK_SEARCH_READY is received.
    std::vector<SearchMatch> TakeSearchResults() noexcept;

    // Cancel pending requests (e.g. on fast scroll or zoom change)
    void CancelPending() noexcept;

    [[nodiscard]] ReadingMode CurrentReadingMode() const noexcept { return m_mode; }

private:
    HWND                        m_hwnd  = nullptr;
    ThreadPool*                 m_pool  = nullptr;
    TextureCache*               m_cache = nullptr;
    std::shared_ptr<Document>   m_doc;
    ReadingMode                 m_mode = ReadingMode::SmartInvert;
    float                       m_lastDpr = 1.0f;  // Cached for bitmap DPI

    // Invalidation generation: bumped BEFORE clearing pending/completed state
    // on document or mode change. Workers stamp output with the generation
    // they captured and re-verify under the completion mutex, so any tile
    // finishing after the bump is dropped instead of polluting the fresh cache.
    std::atomic<uint64_t>       m_renderGeneration{ 0 };

    std::mutex                             m_tileMutex;
    std::unordered_set<TileID, TileIDHash> m_pendingTiles;
    std::unordered_set<TileID, TileIDHash> m_wantedTiles;
    std::deque<RenderedTileData>           m_completedTiles;

    std::mutex                             m_thumbMutex;
    std::unordered_set<int>                m_pendingThumbs;
    std::deque<RenderedTileData>           m_completedThumbs;
    int                                    m_thumbFirst = 0;
    int                                    m_thumbEnd = 0;

    std::mutex                             m_searchMutex;
    std::atomic<bool>                      m_searchActive{ false };
    std::wstring                           m_searchPendingQuery; // latest-wins overwrite slot
    std::vector<SearchMatch>               m_searchResults;
};

} // namespace Nighthawk
