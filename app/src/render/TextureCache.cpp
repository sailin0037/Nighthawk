// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — TextureCache.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "TextureCache.hpp"
#include <algorithm>

namespace Nighthawk {

TextureCache::TextureCache(size_t gpuBudgetMb, size_t sysBudgetMb) noexcept
    : m_gpuBudgetBytes(gpuBudgetMb * 1024 * 1024),
      m_sysBudgetBytes(sysBudgetMb * 1024 * 1024)
{
}

TextureCache::~TextureCache() noexcept {
    Clear();
}

ID2D1Bitmap1* TextureCache::Acquire(const TileID& id) noexcept {
    auto it = m_gpuCache.find(id);
    if (it != m_gpuCache.end()) {
        it->second.lastUsed = QPCNow();
        // Keep the RAM copy fresh in LRU order too
        auto sit = m_sysCache.find(id);
        if (sit != m_sysCache.end()) sit->second.lastUsed = it->second.lastUsed;
        return it->second.texture.Get();
    }
    return nullptr;
}

bool TextureCache::Contains(const TileID& id) noexcept {
    return m_gpuCache.find(id) != m_gpuCache.end() ||
           m_sysCache.find(id)  != m_sysCache.end();
}

void TextureCache::Put(const TileID& id, ID2D1Bitmap1* bitmap,
                       std::vector<uint8_t>&& pixels,
                       uint32_t width, uint32_t height, uint32_t stride) noexcept {
    if (!bitmap) return;

    const uint64_t now  = QPCNow();
    const size_t   byte = stride * static_cast<size_t>(height);

    // Replace-aware accounting: subtract any entry we are overwriting
    auto old = m_gpuCache.find(id);
    if (old != m_gpuCache.end()) {
        m_gpuBytes -= std::min(old->second.bytes, m_gpuBytes);
    }

    Entry e;
    e.id       = id;
    e.texture  = bitmap;
    e.lastUsed = now;
    e.bytes    = byte;
    m_gpuBytes += byte;
    m_gpuCache[id] = std::move(e);

    if (!pixels.empty()) {
        auto sold = m_sysCache.find(id);
        if (sold != m_sysCache.end()) {
            m_sysBytes -= std::min(sold->second.pixels.size(), m_sysBytes);
        }
        SysEntry se;
        se.pixels   = std::move(pixels);
        se.width    = width;
        se.height   = height;
        se.stride   = stride;
        se.lastUsed = now;
        m_sysBytes += se.pixels.size();
        m_sysCache[id] = std::move(se);
    }
}

ID2D1Bitmap1* TextureCache::Promote(const TileID& id, ID2D1DeviceContext* ctx) noexcept {
    if (!ctx) return nullptr;

    auto sit = m_sysCache.find(id);
    if (sit == m_sysCache.end()) return nullptr;
    SysEntry& se = sit->second;

    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
    );

    ComPtr<ID2D1Bitmap1> bmp;
    HRESULT hr = ctx->CreateBitmap(
        D2D1::SizeU(se.width, se.height),
        se.pixels.data(),
        se.stride,
        &props,
        bmp.GetAddressOf()
    );
    if (FAILED(hr) || !bmp) return nullptr;

    const uint64_t now  = QPCNow();
    const size_t   byte = se.stride * static_cast<size_t>(se.height);

    auto old = m_gpuCache.find(id);
    if (old != m_gpuCache.end()) {
        m_gpuBytes -= std::min(old->second.bytes, m_gpuBytes);
    }

    Entry e;
    e.id       = id;
    e.texture  = std::move(bmp);
    e.lastUsed = now;
    e.bytes    = byte;
    m_gpuBytes += byte;
    m_gpuCache[id] = std::move(e);
    se.lastUsed = now;

    // RAM copy is intentionally retained — it outlives future GPU eviction.
    return m_gpuCache[id].texture.Get();
}

void TextureCache::TrimToBudget(ID2D1DeviceContext* /*ctx*/) noexcept {
    if (m_gpuBytes > m_gpuBudgetBytes && !m_gpuCache.empty()) {
        std::vector<std::pair<const TileID*, uint64_t>> entries;
        entries.reserve(m_gpuCache.size());
        for (const auto& kv : m_gpuCache) {
            entries.emplace_back(&kv.first, kv.second.lastUsed);
        }
        std::sort(entries.begin(), entries.end(),
                  [](const auto& a, const auto& b) { return a.second < b.second; });

        for (const auto& item : entries) {
            if (m_gpuBytes <= m_gpuBudgetBytes) break;
            auto it = m_gpuCache.find(*item.first);
            if (it != m_gpuCache.end()) {
                m_gpuBytes -= std::min(it->second.bytes, m_gpuBytes);
                m_gpuCache.erase(it);
            }
        }
    }

    if (m_sysBytes > m_sysBudgetBytes && !m_sysCache.empty()) {
        std::vector<std::pair<const TileID*, uint64_t>> entries;
        entries.reserve(m_sysCache.size());
        for (const auto& kv : m_sysCache) {
            entries.emplace_back(&kv.first, kv.second.lastUsed);
        }
        std::sort(entries.begin(), entries.end(),
                  [](const auto& a, const auto& b) { return a.second < b.second; });

        for (const auto& item : entries) {
            if (m_sysBytes <= m_sysBudgetBytes) break;
            auto it = m_sysCache.find(*item.first);
            if (it != m_sysCache.end()) {
                m_sysBytes -= std::min(it->second.pixels.size(), m_sysBytes);
                m_sysCache.erase(it);
            }
        }
    }
}

void TextureCache::Clear() noexcept {
    m_gpuCache.clear();
    m_sysCache.clear();
    m_gpuBytes = 0;
    m_sysBytes = 0;
}

} // namespace Nighthawk
