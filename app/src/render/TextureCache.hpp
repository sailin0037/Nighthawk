#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — TextureCache.hpp
// Two-tier GPU + System RAM texture cache with LRU eviction.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <wrl/client.h>
#include <unordered_map>
#include <vector>
#include <cstdint>
#include <memory>
#include "../utils/Timer.hpp"

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

struct TileID {
    int   page   = 0;
    int   tileX  = 0;
    int   tileY  = 0;
    float zoom   = 1.0f;

    bool operator==(const TileID& o) const noexcept {
        return page == o.page && tileX == o.tileX && tileY == o.tileY &&
               zoom == o.zoom;
    }
};

struct TileIDHash {
    size_t operator()(const TileID& id) const noexcept {
        size_t h1 = std::hash<int>()(id.page);
        size_t h2 = std::hash<int>()(id.tileX);
        size_t h3 = std::hash<int>()(id.tileY);
        size_t h4 = std::hash<float>()(id.zoom);
        return h1 ^ (h2 << 1) ^ (h3 << 2) ^ (h4 << 3);
    }
};

class TextureCache {
public:
    static constexpr uint32_t TILE_SIZE = 512;

    struct Entry {
        TileID               id;
        ComPtr<ID2D1Bitmap1> texture;
        uint64_t             lastUsed = 0;
        size_t               bytes    = 0;
    };

    explicit TextureCache(size_t gpuBudgetMb = 256, size_t sysBudgetMb = 512) noexcept;
    ~TextureCache() noexcept;

    // Retrieve GPU bitmap if present
    ID2D1Bitmap1* Acquire(const TileID& id) noexcept;

    // True if the tile is in either tier (GPU or RAM backup)
    bool Contains(const TileID& id) noexcept;

    // Store a newly rasterized tile: GPU bitmap + RAM pixel backup.
    // Passing the pixels lets the tile survive GPU eviction and be
    // re-uploaded later via Promote without re-rasterizing.
    void Put(const TileID& id, ID2D1Bitmap1* bitmap,
             std::vector<uint8_t>&& pixels,
             uint32_t width, uint32_t height, uint32_t stride) noexcept;

    // GPU miss: re-create the bitmap from the RAM backup, if present
    ID2D1Bitmap1* Promote(const TileID& id, ID2D1DeviceContext* ctx) noexcept;

    // Evict oldest tiles when over budget
    void TrimToBudget(ID2D1DeviceContext* ctx) noexcept;

    // Invalidate everything (e.g. on filter change or document reload)
    void Clear() noexcept;

    [[nodiscard]] size_t CachedTileCount() const noexcept { return m_gpuCache.size(); }

private:
    struct SysEntry {
        std::vector<uint8_t> pixels;
        uint32_t width  = 0;
        uint32_t height = 0;
        uint32_t stride = 0;
        uint64_t lastUsed = 0;
    };

    std::unordered_map<TileID, Entry, TileIDHash>    m_gpuCache;
    std::unordered_map<TileID, SysEntry, TileIDHash> m_sysCache;

    size_t m_gpuBudgetBytes;
    size_t m_sysBudgetBytes;
    size_t m_gpuBytes = 0;  // exact: Σ stride×height of live GPU entries
    size_t m_sysBytes = 0;  // exact: Σ pixels.size() of live RAM entries
};

} // namespace Nighthawk
