// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — RenderCoordinator.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "RenderCoordinator.hpp"
#include "../utils/Log.hpp"

namespace Nighthawk {

RenderCoordinator::~RenderCoordinator() noexcept {
    // Workers capture `this` (mutexes, queues, hwnd). Draining the pool here
    // guarantees no lambda is still running when our members are destroyed.
    if (m_pool) m_pool->WaitIdle();
}

void RenderCoordinator::CancelPending() noexcept {
    {
        std::lock_guard<std::mutex> lock(m_tileMutex);
        m_pendingTiles.clear();
        m_wantedTiles.clear();
        m_completedTiles.clear();
    }
    {
        std::lock_guard<std::mutex> lock(m_thumbMutex);
        m_pendingThumbs.clear();
        m_completedThumbs.clear();
    }
}

void RenderCoordinator::RequestTiles(
    const std::vector<TileInfo>& visibleTiles,
    float dpr) noexcept
{
    m_lastDpr = dpr;  // Store for bitmap creation
    if (!m_doc || !m_pool || !m_cache) {
        LOG_WARN("RequestTiles aborted: doc=%p, pool=%p, cache=%p", m_doc.get(), m_pool, m_cache);
        return;
    }

    LOG_TRACE("RequestTiles: %zu visible tiles requested", visibleTiles.size());

    const uint64_t gen = m_renderGeneration.load(std::memory_order_acquire);

    std::vector<TileID> requests;
    {
        std::lock_guard<std::mutex> lock(m_tileMutex);
        m_wantedTiles.clear();
        for (const auto& tile : visibleTiles) {
            const TileID id = { tile.coord.page, tile.coord.col, tile.coord.row, tile.coord.zoom };
            if (m_cache->Contains(id)) continue;
            if (m_wantedTiles.insert(id).second && m_pendingTiles.insert(id).second)
                requests.push_back(id);
        }
    }

    for (const auto& id : requests) {
        auto doc = m_doc;
        auto mode = m_mode;

        m_pool->Post([this, doc, id, dpr, mode, gen] {
            {
                std::lock_guard<std::mutex> lock(m_tileMutex);
                if (m_renderGeneration.load(std::memory_order_acquire) != gen) return;
                if (!m_wantedTiles.contains(id)) {
                    m_pendingTiles.erase(id);
                    return;
                }
            }

            RenderedTileData tile;
            fz_context* ctx = doc->CloneContext();
            if (!ctx) {
                LOG_ERROR("Worker: CloneContext failed");
            } else {
                auto page = doc->GetPage(id.page);
                if (page) {
                    tile = page->RenderTile(
                        ctx, id.tileX, id.tileY, id.zoom, dpr, mode);
                } else {
                    LOG_ERROR("Worker: GetPage(%d) returned null", id.page);
                }
                doc->DropContext(ctx);
            }

            std::lock_guard<std::mutex> lock(m_tileMutex);
            if (m_renderGeneration.load(std::memory_order_acquire) != gen) return;
            if (tile.bgraPixels.empty() ||
                (m_completedTiles.empty() && !PostMessageW(m_hwnd, WM_NIGHTHAWK_TILE_READY, 0, 0))) {
                m_pendingTiles.erase(id);
                return;
            }
            m_completedTiles.push_back(std::move(tile));
        }, ThreadPool::Priority::High);
    }
}

void RenderCoordinator::ProcessCompletedTiles(D2DContext* d2d) noexcept {
    std::deque<RenderedTileData> completed;
    {
        std::lock_guard<std::mutex> lock(m_tileMutex);
        completed.swap(m_completedTiles);
        // Requests and uploads run on the UI thread. Workers keep tiles pending
        // through completion so a paint cannot queue the same raster twice.
        for (const auto& tile : completed)
            m_pendingTiles.erase({ tile.pageIndex, tile.tileX, tile.tileY, tile.zoom });
    }

    if (completed.empty() || !d2d || !d2d->Ctx() || !m_cache) return;
    LOG_TRACE("ProcessCompletedTiles: uploading %zu tiles to GPU", completed.size());

    // Use actual monitor DPI so each rasterized pixel maps 1:1 to a device pixel
    float bitmapDpi = 96.0f * m_lastDpr;
    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        bitmapDpi, bitmapDpi
    );

    for (auto& tile : completed) {
        TileID id = { tile.pageIndex, tile.tileX, tile.tileY, tile.zoom };

        ComPtr<ID2D1Bitmap1> bmp;
        HRESULT hr = d2d->Ctx()->CreateBitmap(
            D2D1::SizeU(tile.width, tile.height),
            tile.bgraPixels.data(),
            tile.stride,
            &props,
            bmp.GetAddressOf()
        );

        if (SUCCEEDED(hr) && bmp) {
            m_cache->Put(id, bmp.Get(), std::move(tile.bgraPixels),
                         tile.width, tile.height, tile.stride);
        }
    }

    m_cache->TrimToBudget(d2d->Ctx());

    if (m_hwnd) {
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void RenderCoordinator::SetThumbnailRange(int first, int end) noexcept {
    std::lock_guard<std::mutex> lock(m_thumbMutex);
    m_thumbFirst = first;
    m_thumbEnd = end;
}

void RenderCoordinator::RequestThumbnail(int pageIndex, float maxDimPx) noexcept {
    if (!m_doc || !m_pool) return;
    {
        std::lock_guard<std::mutex> lock(m_thumbMutex);
        if (!m_pendingThumbs.insert(pageIndex).second) return;
    }

    const uint64_t gen = m_renderGeneration.load(std::memory_order_acquire);
    m_pool->Post([this, doc = m_doc, pageIndex, maxDimPx, mode = m_mode, gen] {
        {
            std::lock_guard<std::mutex> lock(m_thumbMutex);
            if (m_renderGeneration.load(std::memory_order_acquire) != gen) return;
            if (pageIndex < m_thumbFirst || pageIndex >= m_thumbEnd) {
                m_pendingThumbs.erase(pageIndex);
                return;
            }
        }

        RenderedTileData thumb;
        if (auto* ctx = doc->CloneContext()) {
            if (auto page = doc->GetPage(pageIndex))
                thumb = page->RenderThumbnail(ctx, maxDimPx, mode);
            doc->DropContext(ctx);
        }

        std::lock_guard<std::mutex> lock(m_thumbMutex);
        if (m_renderGeneration.load(std::memory_order_acquire) != gen) return;
        if (thumb.bgraPixels.empty() || pageIndex < m_thumbFirst || pageIndex >= m_thumbEnd ||
            (m_completedThumbs.empty() && !PostMessageW(m_hwnd, WM_NIGHTHAWK_THUMBNAIL_READY, 0, 0))) {
            m_pendingThumbs.erase(pageIndex);
            return;
        }
        m_completedThumbs.push_back(std::move(thumb));
    });
}

std::vector<std::pair<int, ComPtr<ID2D1Bitmap1>>> RenderCoordinator::ProcessCompletedThumbnails(D2DContext* d2d) noexcept {
    std::vector<std::pair<int, ComPtr<ID2D1Bitmap1>>> results;
    std::deque<RenderedTileData> completed;
    {
        std::lock_guard<std::mutex> lock(m_thumbMutex);
        completed.swap(m_completedThumbs);
        for (const auto& thumb : completed) m_pendingThumbs.erase(thumb.pageIndex);
    }

    if (completed.empty() || !d2d || !d2d->Ctx()) return results;

    // Use actual monitor DPI for thumbnails too
    float bitmapDpi = 96.0f * m_lastDpr;
    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        bitmapDpi, bitmapDpi
    );

    results.reserve(completed.size());
    for (auto& t : completed) {
        if (t.pageIndex < m_thumbFirst || t.pageIndex >= m_thumbEnd) continue;
        ComPtr<ID2D1Bitmap1> bmp;
        HRESULT hr = d2d->Ctx()->CreateBitmap(
            D2D1::SizeU(t.width, t.height),
            t.bgraPixels.data(),
            t.stride,
            &props,
            bmp.GetAddressOf()
        );
        if (SUCCEEDED(hr) && bmp) {
            results.emplace_back(t.pageIndex, std::move(bmp));
        }
    }

    return results;
}

void RenderCoordinator::SearchAsync(const std::wstring& query) noexcept {
    if (!m_doc || !m_pool) return;

    if (query.empty()) {
        std::lock_guard<std::mutex> lock(m_searchMutex);
        m_searchPendingQuery.clear();
        m_searchResults.clear();
        if (m_hwnd) PostMessageW(m_hwnd, WM_NIGHTHAWK_SEARCH_READY, 0, 0);
        return;
    }

    // Pending-slot update and active-check share one critical section with the
    // worker's drain+deactivate, so a query can never land between the
    // worker's last drain and its deactivate (which would strand it).
    bool needWorker = false;
    {
        std::lock_guard<std::mutex> lock(m_searchMutex);
        m_searchPendingQuery = query; // overwrite: latest query wins
        if (!m_searchActive.load(std::memory_order_acquire)) {
            m_searchActive.store(true, std::memory_order_release);
            needWorker = true;
        }
    }
    if (!needWorker) return;

    const uint64_t gen = m_renderGeneration.load(std::memory_order_acquire);
    auto doc = m_doc;

    (void)m_pool->Submit([this, doc, gen] {
        std::wstring query;
        {
            std::lock_guard<std::mutex> lock(m_searchMutex);
            query = m_searchPendingQuery;
            m_searchPendingQuery.clear();
        }

        while (!query.empty()) {
            auto matches = doc->Search(query);

            std::lock_guard<std::mutex> lock(m_searchMutex);
            if (m_renderGeneration.load(std::memory_order_acquire) != gen) {
                m_searchActive.store(false, std::memory_order_release);
                return; // Document swapped mid-search — drop results
            }
            m_searchResults = std::move(matches);
            if (m_hwnd) PostMessageW(m_hwnd, WM_NIGHTHAWK_SEARCH_READY, 0, 0);

            query = m_searchPendingQuery;
            m_searchPendingQuery.clear();
            if (query.empty()) {
                m_searchActive.store(false, std::memory_order_release);
            }
        }
    }, ThreadPool::Priority::Normal);
}

std::vector<SearchMatch> RenderCoordinator::TakeSearchResults() noexcept {
    std::lock_guard<std::mutex> lock(m_searchMutex);
    return std::move(m_searchResults);
}

} // namespace Nighthawk
