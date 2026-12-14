#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Document.hpp
// PDF Document lifecycle, metadata, outline extraction, and page retrieval.
// ═══════════════════════════════════════════════════════════════════════════════
#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <unordered_map>
#include "PDFTypes.hpp"
#include "Page.hpp"

struct fz_context;
struct fz_document;
struct fz_outline;

namespace Nighthawk {

extern std::mutex g_mupdfDocMutex;

class Document {
public:
    Document() noexcept;
    ~Document() noexcept;

    // Open PDF from file path (UTF-16 Windows path)
    bool Open(const std::wstring& filePath) noexcept;
    void Close() noexcept;

    [[nodiscard]] bool IsOpen() const noexcept { return m_doc != nullptr; }
    [[nodiscard]] int  PageCount() const noexcept { return m_pageCount; }
    [[nodiscard]] const std::wstring& FilePath() const noexcept { return m_filePath; }
    [[nodiscard]] const std::wstring& Title() const noexcept { return m_title; }

    [[nodiscard]] PDFPageSize GetPageSize(int pageIndex) const noexcept;
    [[nodiscard]] std::vector<PDFPageSize> GetAllPageSizes() const noexcept;

    // Lazy load and cache page abstraction
    [[nodiscard]] std::shared_ptr<Page> GetPage(int pageIndex) noexcept;

    // Outline / TOC
    [[nodiscard]] std::vector<OutlineItem> GetOutline() noexcept;

    // Text search across document
    [[nodiscard]] std::vector<SearchMatch> Search(const std::wstring& query, int maxResults = 100) noexcept;

    // Text & hyperlink extraction (cached per page)
    [[nodiscard]] std::vector<TextQuad> GetPageText(int pageIndex) noexcept;
    [[nodiscard]] std::vector<PDFLink>  GetPageLinks(int pageIndex) noexcept;

    // Creates a cloned fz_context for worker threads
    [[nodiscard]] fz_context* CloneContext() noexcept;
    void DropContext(fz_context* ctx) noexcept;

private:
    void ExtractMetadata() noexcept;
    void BuildOutlineRecursive(fz_context* ctx, fz_outline* src, std::vector<OutlineItem>& out) noexcept;

    fz_context*                      m_ctx       = nullptr;
    fz_document*                     m_doc       = nullptr;
    std::wstring                     m_filePath;
    std::wstring                     m_title;
    int                              m_pageCount = 0;
    std::vector<PDFPageSize>         m_pageSizes;

    std::mutex                       m_pagesMutex;
    std::unordered_map<int, std::shared_ptr<Page>> m_pages;

    std::mutex                                    m_textMutex;
    std::unordered_map<int, std::vector<TextQuad>> m_textCache;
    std::unordered_map<int, std::vector<PDFLink>>  m_linksCache;
};

} // namespace Nighthawk
