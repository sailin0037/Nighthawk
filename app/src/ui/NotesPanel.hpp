#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — NotesPanel.hpp
// Right slide-out annotations panel — production-grade UX.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <functional>
#include <vector>
#include <string>
#include <cstdint>
#include "Theme.hpp"
#include "../render/D2DContext.hpp"
#include "../utils/Math.hpp"

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

struct NoteItem {
    uint64_t     id         = 0;
    int          page       = 0;
    std::wstring text;
    D2D1_COLOR_F color      = Theme::HIGHLIGHT_YELLOW;
    uint64_t     createdAt  = 0;
};

class NotesPanel {
public:
    NotesPanel() noexcept  = default;
    ~NotesPanel()          { Release(); }

    HRESULT Init(D2DContext* ctx, HWND hwnd) noexcept;
    void    Release() noexcept;
    void    OnResize(float physicalH, float dpr) noexcept;

    // Animation: slide in/out
    void SetVisible(bool visible) noexcept;
    void Update(float dt) noexcept; // Call from animation tick, dt in seconds

    // Fully visible width in DEVICE pixels (0 when hidden)
    [[nodiscard]] float CurrentWidthPx() const noexcept {
        return Theme::NOTES_W * m_dpr * m_slideT;
    }
    [[nodiscard]] bool IsVisible()       const noexcept { return m_targetVisible; }
    [[nodiscard]] bool IsAnimating()     const noexcept {
        float target = m_targetVisible ? 1.0f : 0.0f;
        return std::abs(m_slideT - target) > 0.001f;
    }

    // Paint. rect = notes panel area in DEVICE px.
    void Paint(ID2D1DeviceContext* ctx, D2D1_RECT_F rect) noexcept;

    // Input
    bool OnLButtonDown(POINT lp, D2D1_RECT_F logRect) noexcept;
    bool OnMouseMove  (POINT lp, D2D1_RECT_F logRect) noexcept;
    void OnMouseLeave () noexcept;
    bool OnScroll(float delta) noexcept;
    bool OnChar(wchar_t ch) noexcept;
    bool OnKeyDown(WPARAM key) noexcept;
    bool OnPaste(const std::wstring& text) noexcept;

    // Data
    void SetNotes(std::vector<NoteItem>&& notes) noexcept;
    void SetCurrentPage(int page) noexcept;
    void AddNote(int page, const std::wstring& text, D2D1_COLOR_F color = Theme::HIGHLIGHT_YELLOW) noexcept;
    void DeleteNote(uint64_t id) noexcept;
    [[nodiscard]] const std::vector<NoteItem>& GetNotes() const noexcept { return m_notes; }

    // Export
    void ExportNotesToTxt(HWND hwnd, const std::wstring& docName) noexcept;

    // Callbacks
    std::function<void()>            onNewNote;
    std::function<void(uint64_t id)> onDeleteNote;
    std::function<void(int page)>    onPageJump;
    std::function<void()>            onNotesChanged;
    std::function<void()>            onExportNotes;

private:
    void PaintNote(ID2D1DeviceContext* ctx, const NoteItem& note,
                   D2D1_RECT_F r, bool hovered, int idx) noexcept;
    void PaintEmptyState(ID2D1DeviceContext* ctx, D2D1_RECT_F r) noexcept;
    void PaintColorDot(ID2D1DeviceContext* ctx, D2D1_POINT_2F center,
                       float radius, D2D1_COLOR_F color, bool selected) noexcept;
    void CommitEdit() noexcept;
    void CancelEdit() noexcept;

    static std::wstring FormatTimestamp(uint64_t tickMs) noexcept;
    static std::wstring ColorName(D2D1_COLOR_F color) noexcept;

    D2DContext*               m_ctx       = nullptr;
    HWND                      m_hwnd      = nullptr;
    ComPtr<IDWriteTextFormat> m_headerFmt;
    ComPtr<IDWriteTextFormat> m_bodyFmt;
    ComPtr<IDWriteTextFormat> m_metaFmt;
    ComPtr<IDWriteTextFormat> m_iconFmt;
    ComPtr<IDWriteTextFormat> m_badgeFmt;
    ComPtr<IDWriteTextFormat> m_btnIconFmt;

    float m_dpr       = 1.0f;
    float m_physicalH = 0.0f;
    float m_slideT    = 0.0f;   // 0.0 = hidden, 1.0 = fully visible
    bool  m_targetVisible = false;

    float m_scrollY   = 0.0f;
    int   m_currentPage = 0;
    int   m_hoveredNote = -1;

    // Inline editing state
    int          m_editingNoteIdx = -1;
    std::wstring m_editText;
    int          m_editCaret = 0;
    bool         m_caretVisible = true;
    uint64_t     m_caretBlinkTime = 0;

    std::vector<NoteItem> m_notes;

    // Color palette (the 4 highlight colors)
    static constexpr D2D1_COLOR_F s_colors[] = {
        Theme::HIGHLIGHT_YELLOW,
        Theme::HIGHLIGHT_PINK,
        Theme::HIGHLIGHT_CYAN,
        Theme::HIGHLIGHT_GREEN
    };
    static constexpr int NUM_COLORS = 4;
};

} // namespace Nighthawk
