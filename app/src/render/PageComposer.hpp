#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — PageComposer.hpp
// Computes continuous vertical layout, page transforms, and viewport culling.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <vector>
#include <algorithm>
#include <cmath>
#include "../ui/Theme.hpp"
#include "../utils/Math.hpp"

namespace Nighthawk {

struct PageMetric {
    int   pageNum  = 0;
    float widthPt  = 612.0f;  // Default US Letter 8.5"
    float heightPt = 792.0f;  // Default US Letter 11"
};

struct ComputedPage {
    int         pageNum     = 0;
    D2D1_RECT_F contentRect = {}; // In content coordinates (before scroll offset)
    D2D1_RECT_F viewRect    = {}; // In viewport device coordinates (after scroll offset)
    bool        visible     = false;
};

class PageComposer {
public:
    static constexpr float BASE_DPI = 72.0f; // PDF standard points per inch

    // Recomputes entire vertical continuous scroll layout
    static void ComputeLayout(
        const std::vector<PageMetric>& pages,
        float zoom,
        float dpr,
        float viewportWidth,
        float viewportHeight,
        float scrollX,
        float scrollY,
        std::vector<ComputedPage>& outPages,
        float& outTotalHeight) noexcept
    {
        outPages.clear();
        outPages.reserve(pages.size());

        float margin = Theme::PAGE_MARGIN * dpr;
        float gap    = Theme::PAGE_GAP * dpr;
        float scale  = zoom * dpr * (96.0f / BASE_DPI);

        float y = margin;
        D2D1_RECT_F vp = { 0.0f, 0.0f, viewportWidth, viewportHeight };

        for (const auto& pm : pages) {
            float pw = pm.widthPt  * scale;
            float ph = pm.heightPt * scale;

            // Center horizontally in viewport
            float x = (viewportWidth - pw) * 0.5f;
            if (x < margin) x = margin;

            ComputedPage cp;
            cp.pageNum = pm.pageNum;
            cp.contentRect = { x, y, x + pw, y + ph };

            cp.viewRect = {
                cp.contentRect.left - scrollX,
                cp.contentRect.top  - scrollY,
                cp.contentRect.right - scrollX,
                cp.contentRect.bottom - scrollY
            };

            cp.visible = Math::RectsIntersect(cp.viewRect, vp);
            outPages.push_back(cp);

            y += ph + gap;
        }

        outTotalHeight = y + margin;
    }

    // Hit-tests a point in viewport device pixels to find page and point-coordinates
    static bool HitTestPage(
        const std::vector<ComputedPage>& pages,
        D2D1_POINT_2F viewportPt,
        float zoom,
        float dpr,
        int& outPage,
        float& outPtX,
        float& outPtY) noexcept
    {
        for (const auto& cp : pages) {
            if (!cp.visible) continue;
            if (Math::RectContains(cp.viewRect, viewportPt)) {
                outPage = cp.pageNum;
                float scale = zoom * dpr * (96.0f / BASE_DPI);
                outPtX = (viewportPt.x - cp.viewRect.left) / scale;
                outPtY = (viewportPt.y - cp.viewRect.top)  / scale;
                return true;
            }
        }
        return false;
    }
};

} // namespace Nighthawk
