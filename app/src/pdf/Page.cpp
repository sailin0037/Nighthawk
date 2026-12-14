// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Page.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "Page.hpp"
#include "Document.hpp"
#include "../render/ColorFilter.hpp"
#include "../render/RenderConfig.hpp"
#include "../render/TextureCache.hpp"
#include "../utils/Log.hpp"
#include <algorithm>

#if NIGHTHAWK_HAVE_MUPDF
extern "C" {
#include <mupdf/fitz.h>
}

namespace Nighthawk {

Page::Page(fz_context* rootCtx, fz_document* doc, int pageIndex, float wPt, float hPt) noexcept
    : m_rootCtx(rootCtx), m_doc(doc), m_pageIndex(pageIndex), m_widthPt(wPt), m_heightPt(hPt)
{
}

Page::~Page() noexcept {
    if (m_displayList && m_rootCtx) {
        fz_drop_display_list(m_rootCtx, m_displayList);
        m_displayList = nullptr;
    }
    if (m_page && m_rootCtx) {
        fz_drop_page(m_rootCtx, m_page);
        m_page = nullptr;
    }
}

void Page::EnsureDisplayList(fz_context* ctx) noexcept {
    if (!ctx || !m_doc) return;

    m_mutex.lock();
    if (m_displayList) {
        m_mutex.unlock();
        return;
    }
    m_mutex.unlock();

    g_mupdfDocMutex.lock();
    m_mutex.lock();
    if (m_displayList) {
        m_mutex.unlock();
        g_mupdfDocMutex.unlock();
        return;
    }
    m_mutex.unlock();

    fz_display_list* list = nullptr;
    fz_try(ctx) {
        list = fz_new_display_list_from_page_number(ctx, m_doc, m_pageIndex);
    } fz_catch(ctx) {
        LOG_ERROR("Failed to create display list for page %d", m_pageIndex);
        list = nullptr;
    }
    g_mupdfDocMutex.unlock();

    m_mutex.lock();
    if (!m_displayList) {
        m_displayList = list;
    } else if (list) {
        fz_drop_display_list(ctx, list);
    }
    m_mutex.unlock();
}

void Page::EnsurePage(fz_context* ctx) noexcept {
    if (!ctx || !m_doc) return;

    m_mutex.lock();
    if (m_page) {
        m_mutex.unlock();
        return;
    }
    m_mutex.unlock();

    g_mupdfDocMutex.lock();
    m_mutex.lock();
    if (m_page) {
        m_mutex.unlock();
        g_mupdfDocMutex.unlock();
        return;
    }
    m_mutex.unlock();

    fz_page* pg = nullptr;
    fz_try(ctx) {
        pg = fz_load_page(ctx, m_doc, m_pageIndex);
    } fz_catch(ctx) {
        LOG_ERROR("Failed to load page %d", m_pageIndex);
        pg = nullptr;
    }
    g_mupdfDocMutex.unlock();

    m_mutex.lock();
    if (!m_page) {
        m_page = pg;
    } else if (pg) {
        fz_drop_page(ctx, pg);
    }
    m_mutex.unlock();
}

RenderedTileData Page::RenderTile(
    fz_context* workerCtx,
    int tileX, int tileY,
    float zoom, float dpr,
    ReadingMode mode) noexcept
{
    RenderedTileData result;
    result.pageIndex = m_pageIndex;
    result.tileX     = tileX;
    result.tileY     = tileY;
    result.zoom      = zoom;

    EnsureDisplayList(workerCtx);
    if (!m_displayList) return result;

    float scale = zoom * RenderConfig::POINT_TO_PIXEL;
    float totalW = m_widthPt  * scale;
    float totalH = m_heightPt * scale;

    float left = static_cast<float>(tileX * TextureCache::TILE_SIZE);
    float top  = static_cast<float>(tileY * TextureCache::TILE_SIZE);

    uint32_t tw = static_cast<uint32_t>(std::clamp(totalW - left, 1.0f, static_cast<float>(TextureCache::TILE_SIZE)));
    uint32_t th = static_cast<uint32_t>(std::clamp(totalH - top,  1.0f, static_cast<float>(TextureCache::TILE_SIZE)));

    result.width  = tw;
    result.height = th;
    result.stride = tw * 4;

    fz_try(workerCtx) {
        fz_matrix ctm = fz_concat(fz_scale(scale, scale), fz_translate(-left, -top));

        fz_pixmap* pix = fz_new_pixmap(workerCtx, fz_device_bgr(workerCtx), tw, th, nullptr, 1);
        fz_clear_pixmap_with_value(workerCtx, pix, 0xFF); // White paper

        fz_fill_pixmap_from_display_list(workerCtx, m_displayList, ctm, pix);

        unsigned char* samples = fz_pixmap_samples(workerCtx, pix);
        int stride = fz_pixmap_stride(workerCtx, pix);
        result.stride = stride;

        const BioModeProfile* profile = Profiles::GetProfile(mode);
        ColorFilter::FilterBGRA(samples, tw, th, stride, profile, mode);

        result.bgraPixels.assign(samples, samples + stride * th);
        fz_drop_pixmap(workerCtx, pix);
    } fz_catch(workerCtx) {
        LOG_ERROR("Failed to render tile (%d, %d) on page %d", tileX, tileY, m_pageIndex);
        result.bgraPixels.clear();
    }

    return result;
}

RenderedTileData Page::RenderThumbnail(
    fz_context* workerCtx,
    float maxDimPx,
    ReadingMode mode) noexcept
{
    RenderedTileData result;
    result.pageIndex = m_pageIndex;
    result.tileX     = 0;
    result.tileY     = 0;
    result.zoom      = 1.0f;

    EnsureDisplayList(workerCtx);
    if (!m_displayList) return result;

    float maxPt = std::max(m_widthPt, m_heightPt);
    if (maxPt <= 0.0f) return result;

    float scale = maxDimPx / maxPt;
    uint32_t tw = static_cast<uint32_t>(std::max(1.0f, m_widthPt  * scale));
    uint32_t th = static_cast<uint32_t>(std::max(1.0f, m_heightPt * scale));

    result.width  = tw;
    result.height = th;
    result.stride = tw * 4;

    fz_try(workerCtx) {
        fz_matrix ctm = fz_scale(scale, scale);

        fz_pixmap* pix = fz_new_pixmap(workerCtx, fz_device_bgr(workerCtx), tw, th, nullptr, 1);
        fz_clear_pixmap_with_value(workerCtx, pix, 0xFF);

        fz_fill_pixmap_from_display_list(workerCtx, m_displayList, ctm, pix);

        unsigned char* samples = fz_pixmap_samples(workerCtx, pix);
        int stride = fz_pixmap_stride(workerCtx, pix);

        const BioModeProfile* profile = Profiles::GetProfile(mode);
        ColorFilter::FilterBGRA(samples, tw, th, stride, profile, mode);

        result.bgraPixels.assign(samples, samples + stride * th);
        fz_drop_pixmap(workerCtx, pix);
    } fz_catch(workerCtx) {
        LOG_ERROR("Failed to render thumbnail for page %d", m_pageIndex);
        result.bgraPixels.clear();
    }

    return result;
}

std::vector<TextQuad> Page::ExtractTextQuads(fz_context* workerCtx) noexcept {
    std::vector<TextQuad> quads;
    if (!workerCtx || !m_doc) return quads;

    EnsureDisplayList(workerCtx);
    if (!m_displayList) return quads;

    fz_try(workerCtx) {
        // Use known page dimensions instead of fz_bound_page (which needs m_page)
        fz_rect mediabox = fz_make_rect(0, 0, m_widthPt, m_heightPt);
        fz_stext_page* textPage = fz_new_stext_page(workerCtx, mediabox);
        fz_device* textDev = fz_new_stext_device(workerCtx, textPage, nullptr);
        fz_run_display_list(workerCtx, m_displayList, textDev, fz_identity, fz_infinite_rect, nullptr);
        fz_close_device(workerCtx, textDev);
        fz_drop_device(workerCtx, textDev);

        for (fz_stext_block* b = textPage->first_block; b; b = b->next) {
            if (b->type == FZ_STEXT_BLOCK_TEXT) {
                for (fz_stext_line* l = b->u.t.first_line; l; l = l->next) {
                    for (fz_stext_char* ch = l->first_char; ch; ch = ch->next) {
                        TextQuad tq;
                        tq.ch = static_cast<wchar_t>(ch->c);
                        tq.bboxPt = { ch->quad.ul.x, ch->quad.ul.y, ch->quad.lr.x, ch->quad.lr.y };
                        quads.push_back(tq);
                    }
                    if (l->next && !quads.empty() && quads.back().ch != L'\n') {
                        TextQuad nl;
                        nl.ch = L'\n';
                        nl.bboxPt = quads.back().bboxPt;
                        quads.push_back(nl);
                    }
                }
            }
        }
        fz_drop_stext_page(workerCtx, textPage);
    } fz_catch(workerCtx) {
        LOG_WARN("Failed to extract text for page %d", m_pageIndex);
    }

    return quads;
}

std::vector<PDFLink> Page::ExtractLinks(fz_context* workerCtx) noexcept {
    std::vector<PDFLink> links;
    if (!workerCtx || !m_doc) return links;

    EnsurePage(workerCtx);

    m_mutex.lock();
    if (!m_page) {
        m_mutex.unlock();
        return links;
    }

    g_mupdfDocMutex.lock();
    fz_try(workerCtx) {
        fz_link* linkList = fz_load_links(workerCtx, m_page);
        for (fz_link* l = linkList; l; l = l->next) {
            PDFLink pl;
            pl.rectPt = { l->rect.x0, l->rect.y0, l->rect.x1, l->rect.y1 };
            pl.targetPage = -1;
            if (l->uri) {
                int wlen = MultiByteToWideChar(CP_UTF8, 0, l->uri, -1, nullptr, 0);
                if (wlen > 0) {
                    pl.uri.resize(wlen - 1);
                    MultiByteToWideChar(CP_UTF8, 0, l->uri, -1, pl.uri.data(), wlen);
                }
                if (!fz_is_external_link(workerCtx, l->uri)) {
                    float xp = 0, yp = 0;
                    fz_location loc = fz_resolve_link(workerCtx, m_doc, l->uri, &xp, &yp);
                    pl.targetPage = fz_page_number_from_location(workerCtx, m_doc, loc);
                }
            }
            links.push_back(pl);
        }
        fz_drop_link(workerCtx, linkList);
    } fz_catch(workerCtx) {
        LOG_WARN("Failed to extract links for page %d", m_pageIndex);
    }
    g_mupdfDocMutex.unlock();
    m_mutex.unlock();

    return links;
}

} // namespace Nighthawk

#else

// ── Fallback implementation (synthetic PDF engine for scaffolding & testing) ──
namespace Nighthawk {

Page::Page(fz_context* rootCtx, fz_document* doc, int pageIndex, float wPt, float hPt) noexcept
    : m_rootCtx(rootCtx), m_doc(doc), m_pageIndex(pageIndex), m_widthPt(wPt), m_heightPt(hPt)
{
}

Page::~Page() noexcept {}
void Page::EnsureDisplayList(fz_context*) noexcept {}
void Page::EnsurePage(fz_context*) noexcept {}

RenderedTileData Page::RenderTile(
    fz_context*,
    int tileX, int tileY,
    float zoom, float dpr,
    ReadingMode mode) noexcept
{
    RenderedTileData result;
    result.pageIndex = m_pageIndex;
    result.tileX     = tileX;
    result.tileY     = tileY;
    result.zoom      = zoom;
    result.width     = 256;
    result.height    = 256;
    result.stride    = 1024;
    result.bgraPixels.resize(256 * 1024);

    uint8_t bgR = 28, bgG = 28, bgB = 32;
    if (mode == ReadingMode::Original) {
        bgR = 250; bgG = 250; bgB = 250;
    } else if (mode == ReadingMode::Sepia) {
        bgR = 48; bgG = 42; bgB = 34;
    }

    uint8_t* p = result.bgraPixels.data();
    for (int y = 0; y < 256; ++y) {
        int globalY = tileY * 256 + y;
        bool isLine = (globalY % 24 == 0) && (globalY > 40);
        uint8_t r = isLine ? static_cast<uint8_t>(std::min(255, bgR + 25)) : bgR;
        uint8_t g = isLine ? static_cast<uint8_t>(std::min(255, bgG + 25)) : bgG;
        uint8_t b = isLine ? static_cast<uint8_t>(std::min(255, bgB + 30)) : bgB;

        for (int x = 0; x < 256; ++x) {
            *p++ = b; // B
            *p++ = g; // G
            *p++ = r; // R
            *p++ = 255; // A
        }
    }
    return result;
}

RenderedTileData Page::RenderThumbnail(
    fz_context*,
    float maxDimPx,
    ReadingMode mode) noexcept
{
    RenderedTileData result;
    result.pageIndex = m_pageIndex;
    result.width  = 160;
    result.height = 200;
    result.stride = 160 * 4;
    result.bgraPixels.assign(160 * 200 * 4, 30);
    return result;
}

std::vector<TextQuad> Page::ExtractTextQuads(fz_context*) noexcept { return {}; }
std::vector<PDFLink> Page::ExtractLinks(fz_context*) noexcept { return {}; }

} // namespace Nighthawk

#endif
