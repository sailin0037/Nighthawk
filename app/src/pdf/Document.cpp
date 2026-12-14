// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Document.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "Document.hpp"
#include "../utils/Log.hpp"
#include <windows.h>
#include <shlwapi.h>
#include <algorithm>

#if NIGHTHAWK_HAVE_MUPDF
extern "C" {
#include <mupdf/fitz.h>
}

static std::mutex s_mupdfLocks[FZ_LOCK_MAX];

static void MuPDF_Lock(void* /*user*/, int lock) {
    if (lock >= 0 && lock < FZ_LOCK_MAX) {
        s_mupdfLocks[lock].lock();
    }
}

static void MuPDF_Unlock(void* /*user*/, int lock) {
    if (lock >= 0 && lock < FZ_LOCK_MAX) {
        s_mupdfLocks[lock].unlock();
    }
}

static fz_locks_context s_mupdfLocksContext = {
    nullptr,
    MuPDF_Lock,
    MuPDF_Unlock
};

namespace Nighthawk {

std::mutex g_mupdfDocMutex;

Document::Document() noexcept {
    m_ctx = fz_new_context(nullptr, &s_mupdfLocksContext, FZ_STORE_DEFAULT);
    if (m_ctx) {
        fz_register_document_handlers(m_ctx);
    } else {
        LOG_ERROR("Document: fz_new_context failed");
    }
}

Document::~Document() noexcept {
    Close();
    if (m_ctx) {
        fz_drop_context(m_ctx);
        m_ctx = nullptr;
    }
}

bool Document::Open(const std::wstring& filePath) noexcept {
    Close();

    if (!m_ctx) {
        m_ctx = fz_new_context(nullptr, &s_mupdfLocksContext, FZ_STORE_DEFAULT);
        if (!m_ctx) return false;
        fz_register_document_handlers(m_ctx);
    }

    m_filePath = filePath;

    // Convert wstring to UTF-8
    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, filePath.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (utf8Len <= 0) return false;
    std::string utf8Path(utf8Len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, filePath.c_str(), -1, utf8Path.data(), utf8Len, nullptr, nullptr);

    fz_try(m_ctx) {
        m_doc = fz_open_document(m_ctx, utf8Path.c_str());
        m_pageCount = fz_count_pages(m_ctx, m_doc);
    } fz_catch(m_ctx) {
        LOG_ERROR("MuPDF failed to open document: %ls", filePath.c_str());
        m_doc = nullptr;
        m_pageCount = 0;
        return false;
    }

    if (!m_doc || m_pageCount <= 0) {
        return false;
    }

    // Extract metadata
    ExtractMetadata();

    // Load page sizes
    m_pageSizes.clear();
    m_pageSizes.reserve(m_pageCount);

    for (int i = 0; i < m_pageCount; ++i) {
        PDFPageSize ps;
        ps.pageIndex = i;
        fz_try(m_ctx) {
            fz_page* page = fz_load_page(m_ctx, m_doc, i);
            if (page) {
                fz_rect bounds = fz_bound_page(m_ctx, page);
                ps.widthPt  = bounds.x1 - bounds.x0;
                ps.heightPt = bounds.y1 - bounds.y0;
                fz_drop_page(m_ctx, page);
            }
        } fz_catch(m_ctx) {
            ps.widthPt = 612.0f;
            ps.heightPt = 792.0f;
        }
        m_pageSizes.push_back(ps);
    }

    LOG_INFO("Document opened successfully: %ls (%d pages)", filePath.c_str(), m_pageCount);
    return true;
}

void Document::Close() noexcept {
    std::lock_guard<std::mutex> lock(m_pagesMutex);
    m_pages.clear();
    m_pageSizes.clear();
    m_pageCount = 0;
    m_title.clear();
    m_filePath.clear();

    {
        std::lock_guard<std::mutex> tlock(m_textMutex);
        m_textCache.clear();
        m_linksCache.clear();
    }

    if (m_doc && m_ctx) {
        fz_drop_document(m_ctx, m_doc);
        m_doc = nullptr;
    }
}

void Document::ExtractMetadata() noexcept {
    if (!m_ctx || !m_doc) return;

    char buf[256] = {};
    fz_try(m_ctx) {
        if (fz_lookup_metadata(m_ctx, m_doc, FZ_META_INFO_TITLE, buf, sizeof(buf)) > 0) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, buf, -1, nullptr, 0);
            if (wlen > 0) {
                m_title.resize(wlen - 1);
                MultiByteToWideChar(CP_UTF8, 0, buf, -1, m_title.data(), wlen);
            }
        }
    } fz_catch(m_ctx) {
        // Fallback
    }

    if (m_title.empty()) {
        wchar_t fname[MAX_PATH] = {};
        wcscpy_s(fname, PathFindFileNameW(m_filePath.c_str()));
        PathRemoveExtensionW(fname);
        m_title = fname;
    }
}

PDFPageSize Document::GetPageSize(int pageIndex) const noexcept {
    if (pageIndex >= 0 && pageIndex < static_cast<int>(m_pageSizes.size())) {
        return m_pageSizes[pageIndex];
    }
    return { pageIndex, 612.0f, 792.0f };
}

std::vector<PDFPageSize> Document::GetAllPageSizes() const noexcept {
    return m_pageSizes;
}

std::shared_ptr<Page> Document::GetPage(int pageIndex) noexcept {
    if (pageIndex < 0 || pageIndex >= m_pageCount || !m_doc) return nullptr;

    std::lock_guard<std::mutex> lock(m_pagesMutex);
    auto it = m_pages.find(pageIndex);
    if (it != m_pages.end()) {
        return it->second;
    }

    PDFPageSize ps = GetPageSize(pageIndex);
    auto page = std::make_shared<Page>(m_ctx, m_doc, pageIndex, ps.widthPt, ps.heightPt);
    m_pages[pageIndex] = page;
    return page;
}

void Document::BuildOutlineRecursive(fz_context* ctx, fz_outline* src, std::vector<OutlineItem>& out) noexcept {
    for (fz_outline* curr = src; curr != nullptr; curr = curr->next) {
        OutlineItem item;
        if (curr->title) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, curr->title, -1, nullptr, 0);
            if (wlen > 0) {
                item.title.resize(wlen - 1);
                MultiByteToWideChar(CP_UTF8, 0, curr->title, -1, item.title.data(), wlen);
            }
        }
        item.pageIndex = fz_page_number_from_location(ctx, m_doc, curr->page);
        if (curr->uri) {
            int wlen = MultiByteToWideChar(CP_UTF8, 0, curr->uri, -1, nullptr, 0);
            if (wlen > 0) {
                item.uri.resize(wlen - 1);
                MultiByteToWideChar(CP_UTF8, 0, curr->uri, -1, item.uri.data(), wlen);
            }
        }
        if (curr->down) {
            BuildOutlineRecursive(ctx, curr->down, item.children);
        }
        out.push_back(std::move(item));
    }
}

std::vector<OutlineItem> Document::GetOutline() noexcept {
    std::vector<OutlineItem> result;
    if (!m_ctx || !m_doc) return result;

    g_mupdfDocMutex.lock();
    fz_try(m_ctx) {
        fz_outline* outline = fz_load_outline(m_ctx, m_doc);
        if (outline) {
            BuildOutlineRecursive(m_ctx, outline, result);
            fz_drop_outline(m_ctx, outline);
        }
    } fz_catch(m_ctx) {
        LOG_WARN("Failed to load PDF outline");
    }
    g_mupdfDocMutex.unlock();
    return result;
}

std::vector<SearchMatch> Document::Search(const std::wstring& query, int maxResults) noexcept {
    std::vector<SearchMatch> matches;
    if (query.empty() || !m_ctx || !m_doc) return matches;

    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, query.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (utf8Len <= 0) return matches;
    std::string utf8Query(utf8Len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, query.c_str(), -1, utf8Query.data(), utf8Len, nullptr, nullptr);

    for (int p = 0; p < m_pageCount; ++p) {
        if (static_cast<int>(matches.size()) >= maxResults) break;

        struct RawHit {
            float minX, minY, maxX, maxY;
        };
        std::vector<RawHit> pageHits;

        g_mupdfDocMutex.lock();
        fz_try(m_ctx) {
            fz_page* page = fz_load_page(m_ctx, m_doc, p);
            if (page) {
                fz_quad hitQuads[64];
                int hitCount = fz_search_page(m_ctx, page, utf8Query.c_str(), nullptr, hitQuads, 64);
                for (int h = 0; h < hitCount; ++h) {
                    float minX = std::min({ hitQuads[h].ul.x, hitQuads[h].ur.x, hitQuads[h].ll.x, hitQuads[h].lr.x });
                    float maxX = std::max({ hitQuads[h].ul.x, hitQuads[h].ur.x, hitQuads[h].ll.x, hitQuads[h].lr.x });
                    float minY = std::min({ hitQuads[h].ul.y, hitQuads[h].ur.y, hitQuads[h].ll.y, hitQuads[h].lr.y });
                    float maxY = std::max({ hitQuads[h].ul.y, hitQuads[h].ur.y, hitQuads[h].ll.y, hitQuads[h].lr.y });
                    pageHits.push_back({ minX, minY, maxX, maxY });
                    if (static_cast<int>(matches.size() + pageHits.size()) >= maxResults) break;
                }
                fz_drop_page(m_ctx, page);
            }
        } fz_catch(m_ctx) {
            // Ignore search error on broken page
        }
        g_mupdfDocMutex.unlock();

        if (pageHits.empty()) continue;

        auto quads = GetPageText(p);

        for (const auto& h : pageHits) {
            SearchMatch sm;
            sm.pageIndex = p;
            sm.rectPt = { h.minX, h.minY, h.maxX, h.maxY };
            sm.snippet = query;

            if (!quads.empty()) {
                int firstIdx = -1, lastIdx = -1;
                for (int i = 0; i < static_cast<int>(quads.size()); ++i) {
                    float cx = (quads[i].bboxPt.left + quads[i].bboxPt.right) * 0.5f;
                    float cy = (quads[i].bboxPt.top  + quads[i].bboxPt.bottom) * 0.5f;
                    if (cx >= h.minX - 4.0f && cx <= h.maxX + 4.0f &&
                        cy >= h.minY - 4.0f && cy <= h.maxY + 4.0f) {
                        if (firstIdx == -1) firstIdx = i;
                        lastIdx = i;
                    }
                }
                if (firstIdx != -1) {
                    int contextStart = std::max(0, firstIdx - 25);
                    int contextEnd   = std::min(static_cast<int>(quads.size()) - 1, lastIdx + 25);
                    std::wstring snip;
                    if (contextStart > 0) snip += L"...";
                    for (int i = contextStart; i <= contextEnd; ++i) {
                        wchar_t ch = quads[i].ch;
                        if (ch == L'\n' || ch == L'\r') snip += L' ';
                        else snip += ch;
                    }
                    if (contextEnd < static_cast<int>(quads.size()) - 1) snip += L"...";
                    if (!snip.empty()) sm.snippet = std::move(snip);
                }
            }
            matches.push_back(std::move(sm));
        }
    }
    return matches;
}

fz_context* Document::CloneContext() noexcept {
    if (!m_ctx) return nullptr;
    return fz_clone_context(m_ctx);
}

void Document::DropContext(fz_context* ctx) noexcept {
    if (ctx) {
        fz_drop_context(ctx);
    }
}

std::vector<TextQuad> Document::GetPageText(int pageIndex) noexcept {
    {
        std::lock_guard<std::mutex> lock(m_textMutex);
        auto it = m_textCache.find(pageIndex);
        if (it != m_textCache.end()) return it->second;
    }

    auto page = GetPage(pageIndex);
    if (!page) return {};

    fz_context* ctx = CloneContext();
    if (!ctx) return {};

    auto quads = page->ExtractTextQuads(ctx);
    DropContext(ctx);

    {
        std::lock_guard<std::mutex> lock(m_textMutex);
        m_textCache[pageIndex] = quads;
    }
    return quads;
}

std::vector<PDFLink> Document::GetPageLinks(int pageIndex) noexcept {
    {
        std::lock_guard<std::mutex> lock(m_textMutex);
        auto it = m_linksCache.find(pageIndex);
        if (it != m_linksCache.end()) return it->second;
    }

    auto page = GetPage(pageIndex);
    if (!page) return {};

    fz_context* ctx = CloneContext();
    if (!ctx) return {};

    auto links = page->ExtractLinks(ctx);
    DropContext(ctx);

    {
        std::lock_guard<std::mutex> lock(m_textMutex);
        m_linksCache[pageIndex] = links;
    }
    return links;
}

} // namespace Nighthawk

#else

// ── Fallback implementation (synthetic PDF engine for scaffolding & testing) ──
namespace Nighthawk {

Document::Document() noexcept {}
Document::~Document() noexcept { Close(); }

bool Document::Open(const std::wstring& filePath) noexcept {
    Close();
    m_filePath = filePath;

    wchar_t fname[MAX_PATH] = {};
    wcscpy_s(fname, PathFindFileNameW(filePath.c_str()));
    PathRemoveExtensionW(fname);
    m_title = fname;
    m_pageCount = 10;

    m_pageSizes.clear();
    m_pageSizes.reserve(m_pageCount);
    for (int i = 0; i < m_pageCount; ++i) {
        m_pageSizes.push_back({ i, 612.0f, 792.0f });
    }

    LOG_INFO("Document opened (synthetic engine): %ls (%d pages)", filePath.c_str(), m_pageCount);
    return true;
}

void Document::Close() noexcept {
    std::lock_guard<std::mutex> lock(m_pagesMutex);
    m_pages.clear();
    m_pageSizes.clear();
    m_pageCount = 0;
    m_title.clear();
    m_filePath.clear();
}

PDFPageSize Document::GetPageSize(int pageIndex) const noexcept {
    if (pageIndex >= 0 && pageIndex < static_cast<int>(m_pageSizes.size())) {
        return m_pageSizes[pageIndex];
    }
    return { pageIndex, 612.0f, 792.0f };
}

std::vector<PDFPageSize> Document::GetAllPageSizes() const noexcept {
    return m_pageSizes;
}

std::shared_ptr<Page> Document::GetPage(int pageIndex) noexcept {
    if (pageIndex < 0 || pageIndex >= m_pageCount) return nullptr;
    std::lock_guard<std::mutex> lock(m_pagesMutex);
    auto it = m_pages.find(pageIndex);
    if (it != m_pages.end()) return it->second;

    auto page = std::make_shared<Page>(nullptr, nullptr, pageIndex, 612.0f, 792.0f);
    m_pages[pageIndex] = page;
    return page;
}

std::vector<OutlineItem> Document::GetOutline() noexcept {
    std::vector<OutlineItem> result;
    result.push_back({ L"1. Executive Mandate & Architecture", 0, L"", {}, false });
    result.push_back({ L"2. Rendering Pipeline & DirectX", 2, L"", {}, false });
    result.push_back({ L"3. Dynamic Color Filters & Dark Mode", 4, L"", {}, false });
    result.push_back({ L"4. Multi-threaded Tile System", 6, L"", {}, false });
    result.push_back({ L"5. Notes, Annotations & Performance", 8, L"", {}, false });
    return result;
}

std::vector<SearchMatch> Document::Search(const std::wstring& query, int maxResults) noexcept {
    std::vector<SearchMatch> matches;
    if (query.empty()) return matches;
    for (int i = 0; i < m_pageCount && static_cast<int>(matches.size()) < maxResults; ++i) {
        SearchMatch sm;
        sm.pageIndex = i;
        sm.rectPt = { 72.0f, 150.0f + i * 20.0f, 500.0f, 170.0f + i * 20.0f };
        sm.snippet = query;
        matches.push_back(sm);
    }
    return matches;
}

std::vector<TextQuad> Document::GetPageText(int) noexcept { return {}; }
std::vector<PDFLink>  Document::GetPageLinks(int) noexcept { return {}; }

fz_context* Document::CloneContext() noexcept { return nullptr; }
void Document::DropContext(fz_context*) noexcept {}

} // namespace Nighthawk

#endif
