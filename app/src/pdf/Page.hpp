#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Page.hpp
// Thread-safe PDF Page abstraction using MuPDF display lists for fast tile rendering.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <vector>
#include <string>
#include <memory>
#include <mutex>
#include "PDFTypes.hpp"
#include "../ui/ReadingMode.hpp"

struct fz_context;
struct fz_document;
struct fz_page;
struct fz_display_list;

namespace Nighthawk {

class Page {
public:
    Page(fz_context* rootCtx, fz_document* doc, int pageIndex, float wPt, float hPt) noexcept;
    ~Page() noexcept;

    [[nodiscard]] int   PageIndex() const noexcept { return m_pageIndex; }
    [[nodiscard]] float WidthPt()   const noexcept { return m_widthPt; }
    [[nodiscard]] float HeightPt()  const noexcept { return m_heightPt; }

    // Renders a specific 256x256 tile at given zoom and DPR into a BGRA buffer
    [[nodiscard]] RenderedTileData RenderTile(
        fz_context* workerCtx,
        int tileX, int tileY,
        float zoom, float dpr,
        ReadingMode mode) noexcept;

    // Renders a page thumbnail (scaled to fit target dimensions)
    [[nodiscard]] RenderedTileData RenderThumbnail(
        fz_context* workerCtx,
        float maxDimPx,
        ReadingMode mode) noexcept;

    // Extracts text character quads for hit-testing and selection
    [[nodiscard]] std::vector<TextQuad> ExtractTextQuads(fz_context* workerCtx) noexcept;

    // Extracts hyperlinks on this page
    [[nodiscard]] std::vector<PDFLink> ExtractLinks(fz_context* workerCtx) noexcept;

private:
    void EnsureDisplayList(fz_context* ctx) noexcept;
    void EnsurePage(fz_context* ctx) noexcept;

    fz_context*      m_rootCtx   = nullptr;
    fz_document*     m_doc       = nullptr;
    int              m_pageIndex = 0;
    float            m_widthPt   = 612.0f;
    float            m_heightPt  = 792.0f;

    std::mutex       m_mutex;
    fz_page*         m_page        = nullptr;
    fz_display_list* m_displayList = nullptr;
};

} // namespace Nighthawk
