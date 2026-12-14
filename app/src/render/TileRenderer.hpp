#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — TileRenderer.hpp
// Coordinates tile-based rendering, tile grid computations, and state machine.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <vector>
#include <memory>
#include <functional>
#include "TextureCache.hpp"
#include "../utils/Math.hpp"

namespace Nighthawk {

enum class TileState : uint8_t {
    Empty = 0,
    Pending,
    Rasterized,
    Cached
};

struct TileCoord {
    int page  = 0;
    int col   = 0;
    int row   = 0;
    float zoom = 1.0f;
};

struct TileInfo {
    TileCoord   coord;
    TileState   state    = TileState::Empty;
    D2D1_RECT_F pageRect = {}; // Rect in page pixel coords
};

class TileRenderer {
public:
    static constexpr uint32_t TILE_SIZE = TextureCache::TILE_SIZE;

    explicit TileRenderer(TextureCache* cache) noexcept : m_cache(cache) {}

    // Enumerate only the rows and columns touched by the clip in page pixels.
    [[nodiscard]] static std::vector<TileInfo> GetVisibleTiles(
        int page, float pageW, float pageH, float zoom, D2D1_RECT_F clip) noexcept
    {
        std::vector<TileInfo> tiles;
        clip = Math::Intersect(clip, { 0.0f, 0.0f, pageW, pageH });
        if (clip.right <= clip.left || clip.bottom <= clip.top) return tiles;

        const float size = static_cast<float>(TILE_SIZE);
        const int firstCol = static_cast<int>(clip.left / size);
        const int firstRow = static_cast<int>(clip.top / size);
        const int endCol = static_cast<int>(std::ceil(clip.right / size));
        const int endRow = static_cast<int>(std::ceil(clip.bottom / size));
        tiles.reserve(static_cast<size_t>(endCol - firstCol) * (endRow - firstRow));

        for (int r = firstRow; r < endRow; ++r) {
            for (int c = firstCol; c < endCol; ++c) {
                TileInfo t;
                t.coord = { page, c, r, zoom };
                float left   = c * size;
                float top    = r * size;
                float right  = std::min(left + size, pageW);
                float bottom = std::min(top + size, pageH);
                t.pageRect   = { left, top, right, bottom };
                tiles.push_back(t);
            }
        }
        return tiles;
    }

private:
    TextureCache* m_cache = nullptr;
};

} // namespace Nighthawk
