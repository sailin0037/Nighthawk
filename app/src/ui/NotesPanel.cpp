// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — NotesPanel.cpp
// Production-grade notes panel with inline editing, color picker, export.
// ═══════════════════════════════════════════════════════════════════════════════
#include "NotesPanel.hpp"
#include "../utils/Log.hpp"
#include "../utils/Math.hpp"
#include <windowsx.h>
#include <shobjidl.h>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <chrono>
#include <ctime>

namespace Nighthawk {

// ── Layout constants (logical px, multiplied by DPR at paint time) ────────────
static constexpr float HEADER_H    = 48.0f;
static constexpr float CARD_PAD    = 10.0f;
static constexpr float CARD_GAP    = 8.0f;
static constexpr float CARD_H      = 120.0f;
static constexpr float COLOR_DOT_R = 5.0f;
static constexpr float COLOR_DOT_GAP = 6.0f;
static constexpr float STRIP_W    = 5.0f;
static constexpr float BTN_W      = 92.0f;
static constexpr float BTN_H      = 32.0f;

HRESULT NotesPanel::Init(D2DContext* ctx, HWND hwnd) noexcept {
    m_ctx  = ctx;
    m_hwnd = hwnd;
    m_dpr  = ctx->Metrics().dpr;

    ctx->GetTextFormat(Theme::FONT_SIZE_MEDIUM, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                       m_headerFmt.GetAddressOf());
    if (m_headerFmt) {
        m_headerFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_headerFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetTextFormat(Theme::FONT_SIZE_SMALL, DWRITE_FONT_WEIGHT_NORMAL,
                       m_bodyFmt.GetAddressOf());
    if (m_bodyFmt) {
        m_bodyFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_bodyFmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        m_bodyFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    }

    ctx->GetTextFormat(Theme::FONT_SIZE_TINY, DWRITE_FONT_WEIGHT_NORMAL,
                       m_metaFmt.GetAddressOf());
    if (m_metaFmt) {
        m_metaFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_metaFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetTextFormat(Theme::FONT_SIZE_TINY, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                       m_badgeFmt.GetAddressOf());
    if (m_badgeFmt) {
        m_badgeFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_badgeFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetIconFormat(Theme::FONT_SIZE_LARGE * 1.5f, m_iconFmt.GetAddressOf());
    if (m_iconFmt) {
        m_iconFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_iconFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetIconFormat(Theme::FONT_SIZE_BODY, m_btnIconFmt.GetAddressOf());
    if (m_btnIconFmt) {
        m_btnIconFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_btnIconFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    RECT rc = {};
    GetClientRect(hwnd, &rc);
    m_physicalH = static_cast<float>(rc.bottom);
    return S_OK;
}

void NotesPanel::Release() noexcept {
    m_headerFmt.Reset();
    m_bodyFmt.Reset();
    m_metaFmt.Reset();
    m_iconFmt.Reset();
    m_badgeFmt.Reset();
    m_btnIconFmt.Reset();
    m_notes.clear();
}

void NotesPanel::OnResize(float physicalH, float dpr) noexcept {
    m_physicalH = physicalH;
    m_dpr       = dpr;
}

void NotesPanel::SetVisible(bool visible) noexcept {
    m_targetVisible = visible;
    if (!visible) CommitEdit();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void NotesPanel::Update(float dt) noexcept {
    float target = m_targetVisible ? 1.0f : 0.0f;
    float speed  = 1.0f / Theme::ANIM_PANEL_SLIDE;
    float prev   = m_slideT;

    if (m_slideT < target) {
        m_slideT = std::min(target, m_slideT + speed * dt);
    } else if (m_slideT > target) {
        m_slideT = std::max(target, m_slideT - speed * dt);
    }

    // Blink caret during editing
    if (m_editingNoteIdx >= 0) {
        m_caretBlinkTime += static_cast<uint64_t>(dt * 1000.0f);
        bool newVis = ((m_caretBlinkTime / 500) % 2) == 0;
        if (newVis != m_caretVisible) {
            m_caretVisible = newVis;
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        }
    }

    if (m_slideT != prev && m_hwnd)
        InvalidateRect(m_hwnd, nullptr, FALSE);
}

// ── Helpers ───────────────────────────────────────────────────────────────────

std::wstring NotesPanel::FormatTimestamp(uint64_t tickMs) noexcept {
    if (tickMs == 0) return L"";

    uint64_t now = GetTickCount64();
    int64_t diff = static_cast<int64_t>(now - tickMs);
    if (diff < 0) diff = 0;

    int64_t seconds = diff / 1000;
    if (seconds < 60)  return L"Just now";
    if (seconds < 3600) {
        int mins = static_cast<int>(seconds / 60);
        wchar_t buf[32];
        swprintf_s(buf, L"%d min ago", mins);
        return buf;
    }
    if (seconds < 86400) {
        int hrs = static_cast<int>(seconds / 3600);
        wchar_t buf[32];
        swprintf_s(buf, L"%d hr ago", hrs);
        return buf;
    }
    // Older: show "X days ago"
    int days = static_cast<int>(seconds / 86400);
    if (days == 1) return L"Yesterday";
    wchar_t buf[32];
    swprintf_s(buf, L"%d days ago", days);
    return buf;
}

std::wstring NotesPanel::ColorName(D2D1_COLOR_F color) noexcept {
    if (std::abs(color.r - Theme::HIGHLIGHT_YELLOW.r) < 0.1f) return L"Yellow";
    if (std::abs(color.r - Theme::HIGHLIGHT_PINK.r)   < 0.1f) return L"Pink";
    if (std::abs(color.b - Theme::HIGHLIGHT_CYAN.b)   < 0.1f &&
        std::abs(color.r - Theme::HIGHLIGHT_CYAN.r)   < 0.1f) return L"Blue";
    if (std::abs(color.g - Theme::HIGHLIGHT_GREEN.g)  < 0.1f) return L"Green";
    return L"Note";
}

void NotesPanel::CommitEdit() noexcept {
    if (m_editingNoteIdx >= 0 && m_editingNoteIdx < static_cast<int>(m_notes.size())) {
        if (!m_editText.empty()) {
            m_notes[m_editingNoteIdx].text = m_editText;
            if (onNotesChanged) onNotesChanged();
        }
    }
    m_editingNoteIdx = -1;
    m_editText.clear();
    m_editCaret = 0;
}

void NotesPanel::CancelEdit() noexcept {
    m_editingNoteIdx = -1;
    m_editText.clear();
    m_editCaret = 0;
}

// ── Paint helpers ─────────────────────────────────────────────────────────────

void NotesPanel::PaintColorDot(ID2D1DeviceContext* ctx, D2D1_POINT_2F center,
                                float radius, D2D1_COLOR_F color, bool selected) noexcept {
    auto& brushes = m_ctx->Brushes();
    // Solid fill (full alpha for dots)
    D2D1_COLOR_F solidColor = { color.r, color.g, color.b, 1.0f };
    auto* fillBr = brushes.Get(solidColor);
    if (fillBr) {
        D2D1_ELLIPSE el = { center, radius, radius };
        ctx->FillEllipse(el, fillBr);
    }
    if (selected) {
        auto* borderBr = brushes.Get(Theme::TEXT_PRIMARY);
        if (borderBr) {
            D2D1_ELLIPSE el = { center, radius + 1.5f, radius + 1.5f };
            ctx->DrawEllipse(el, borderBr, 1.5f);
        }
    }
}

void NotesPanel::PaintEmptyState(ID2D1DeviceContext* ctx, D2D1_RECT_F r) noexcept {
    auto& brushes = m_ctx->Brushes();
    float cx = (r.left + r.right) * 0.5f;
    float cy = (r.top + r.bottom) * 0.5f;
    float dpr = m_dpr;

    // Decorative circle background
    auto* circleBg = brushes.Get(Theme::BG_ACTIVE);
    if (circleBg) {
        D2D1_ELLIPSE circle = { { cx, cy - 30.0f * dpr }, 36.0f * dpr, 36.0f * dpr };
        ctx->FillEllipse(circle, circleBg);
    }

    // Big note icon
    if (m_iconFmt) {
        D2D1_RECT_F iconR = { cx - 24.0f*dpr, cy - 54.0f*dpr,
                              cx + 24.0f*dpr, cy - 6.0f*dpr };
        auto* br = brushes.Get(Theme::TEXT_DISABLED);
        if (br) ctx->DrawTextW(L"\uE70B", 1, m_iconFmt.Get(), iconR, br);
    }

    // Primary text
    if (m_bodyFmt) {
        D2D1_RECT_F txtR = { r.left + 20.0f*dpr, cy + 12.0f*dpr,
                             r.right - 20.0f*dpr, cy + 32.0f*dpr };
        auto* br = brushes.Get(Theme::TEXT_SECONDARY);
        if (br) {
            const wchar_t* msg = L"No notes yet";
            ctx->DrawTextW(msg, static_cast<UINT32>(wcslen(msg)), m_bodyFmt.Get(), txtR, br);
        }
    }

    // Secondary text
    if (m_metaFmt) {
        D2D1_RECT_F txtR = { r.left + 16.0f*dpr, cy + 38.0f*dpr,
                             r.right - 16.0f*dpr, cy + 60.0f*dpr };
        auto* br = brushes.Get(Theme::TEXT_DISABLED);
        if (br) {
            const wchar_t* hint = L"Select text or press Ctrl+Shift+N";
            ctx->DrawTextW(hint, static_cast<UINT32>(wcslen(hint)), m_metaFmt.Get(), txtR, br);
        }
    }
}

void NotesPanel::PaintNote(ID2D1DeviceContext* ctx, const NoteItem& note,
                            D2D1_RECT_F r, bool hovered, int idx) noexcept {
    auto& brushes = m_ctx->Brushes();
    float dpr = m_dpr;
    bool isEditing = (idx == m_editingNoteIdx);

    // Card background with subtle elevation
    D2D1_COLOR_F cardBgColor = hovered ? Theme::BG_HOVER : Theme::BG_ELEVATED;
    if (isEditing) cardBgColor = Theme::BG_ACTIVE;
    auto* cardBg = brushes.Get(cardBgColor);
    if (cardBg) {
        D2D1_ROUNDED_RECT rr = { r, 8.0f * dpr, 8.0f * dpr };
        ctx->FillRoundedRectangle(rr, cardBg);
    }

    // Left color accent strip (full height, rounded)
    float stripW = (hovered ? 5.0f : STRIP_W) * dpr;
    D2D1_COLOR_F stripColor = { note.color.r, note.color.g, note.color.b, 1.0f };
    auto* stripBr = brushes.Get(stripColor);
    if (stripBr) {
        D2D1_RECT_F strip = { r.left, r.top + 6.0f*dpr,
                              r.left + stripW, r.bottom - 6.0f*dpr };
        D2D1_ROUNDED_RECT rr = { strip, 2.0f * dpr, 2.0f * dpr };
        ctx->FillRoundedRectangle(rr, stripBr);
    }

    // Card border
    D2D1_COLOR_F borderColor = isEditing ? Theme::ACCENT : (hovered ? Theme::BORDER_ACTIVE : Theme::BORDER);
    auto* borderBr = brushes.Get(borderColor);
    if (borderBr) {
        D2D1_ROUNDED_RECT rr = { r, 8.0f * dpr, 8.0f * dpr };
        ctx->DrawRoundedRectangle(rr, borderBr, isEditing ? 1.5f : 0.5f);
    }

    float contentLeft = r.left + stripW + 10.0f * dpr;
    float contentRight = r.right - 10.0f * dpr;
    float y = r.top + 8.0f * dpr;

    // ── Row 1: Page number + timestamp + delete button ─────────────────────────
    // Page number (minimal text)
    if (m_badgeFmt) {
        wchar_t pageBuf[32];
        swprintf_s(pageBuf, L"P.%d", note.page + 1);

        float badgeW = 36.0f * dpr, badgeH = 18.0f * dpr;
        D2D1_RECT_F badgeR = { contentLeft, y, contentLeft + badgeW, y + badgeH };
        auto* badgeTxt = brushes.Get(Theme::TEXT_SECONDARY);
        if (badgeTxt) ctx->DrawTextW(pageBuf, static_cast<UINT32>(wcslen(pageBuf)),
                                      m_badgeFmt.Get(), badgeR, badgeTxt);

        // Timestamp
        std::wstring ts = FormatTimestamp(note.createdAt);
        if (!ts.empty() && m_metaFmt) {
            D2D1_RECT_F tsR = { contentLeft + badgeW + 6.0f * dpr, y,
                                contentRight - 24.0f * dpr, y + badgeH };
            auto* tsBr = brushes.Get(Theme::TEXT_DISABLED);
            if (tsBr) ctx->DrawTextW(ts.c_str(), static_cast<UINT32>(ts.size()),
                                      m_metaFmt.Get(), tsR, tsBr);
        }
    }

    // Delete button (×) — top right
    {
        float delSz = 20.0f * dpr;
        D2D1_RECT_F delR = { contentRight - delSz, y - 2.0f * dpr,
                             contentRight, y + delSz - 2.0f * dpr };
        if (hovered && m_metaFmt) {
            // Show delete icon on hover
            auto* delBr = brushes.Get(Theme::CLOSE_HOVER);
            if (delBr) {
                D2D1_ROUNDED_RECT rr = { delR, 4.0f * dpr, 4.0f * dpr };
                ctx->FillRoundedRectangle(rr, delBr);
            }
            auto* delTxt = brushes.Get(Theme::TEXT_PRIMARY);
            if (delTxt) ctx->DrawTextW(L"✕", 1, m_metaFmt.Get(), delR, delTxt);
        }
    }

    y += 22.0f * dpr;

    // ── Row 2: Color dots ─────────────────────────────────────────────────────
    {
        float dotR = COLOR_DOT_R * dpr;
        float dotGap = COLOR_DOT_GAP * dpr;
        float dotX = contentLeft + dotR;
        float dotY = y + dotR + 2.0f * dpr;
        for (int c = 0; c < NUM_COLORS; ++c) {
            bool sel = (std::abs(note.color.r - s_colors[c].r) < 0.05f &&
                        std::abs(note.color.g - s_colors[c].g) < 0.05f);
            PaintColorDot(ctx, { dotX, dotY }, dotR, s_colors[c], sel);
            dotX += (dotR * 2.0f + dotGap);
        }
        y += dotR * 2.0f + 8.0f * dpr;
    }

    // ── Row 3: Note text (or editing field) ───────────────────────────────────
    D2D1_RECT_F textR = { contentLeft, y, contentRight, r.bottom - 8.0f * dpr };

    if (isEditing) {
        // Edit mode: draw text with caret
        auto* editBg = brushes.Get(Theme::BG_APP);
        if (editBg) {
            D2D1_ROUNDED_RECT rr = { textR, 4.0f * dpr, 4.0f * dpr };
            ctx->FillRoundedRectangle(rr, editBg);
        }
        auto* editBorder = brushes.Get(Theme::ACCENT);
        if (editBorder) {
            D2D1_ROUNDED_RECT rr = { textR, 4.0f * dpr, 4.0f * dpr };
            ctx->DrawRoundedRectangle(rr, editBorder, 1.0f);
        }

        D2D1_RECT_F innerR = { textR.left + 6.0f*dpr, textR.top + 4.0f*dpr,
                               textR.right - 6.0f*dpr, textR.bottom - 4.0f*dpr };

        if (m_bodyFmt && !m_editText.empty()) {
            auto* textBr = brushes.Get(Theme::TEXT_PRIMARY);
            if (textBr)
                ctx->DrawTextW(m_editText.c_str(), static_cast<UINT32>(m_editText.size()),
                               m_bodyFmt.Get(), innerR, textBr, D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }

        // Draw caret
        if (m_caretVisible && m_bodyFmt) {
            // Approximate caret position (character width * caret index)
            float charW = 6.5f * dpr; // Approximation for 11pt font
            float caretX = innerR.left + static_cast<float>(m_editCaret) * charW;
            caretX = std::min(caretX, innerR.right - 1.0f);
            auto* caretBr = brushes.Get(Theme::ACCENT);
            if (caretBr) {
                ctx->DrawLine({ caretX, innerR.top + 2.0f*dpr },
                              { caretX, innerR.bottom - 2.0f*dpr }, caretBr, 1.5f);
            }
        }
    } else {
        // Display mode
        if (m_bodyFmt && !note.text.empty()) {
            auto* br = brushes.Get(Theme::TEXT_PRIMARY);
            if (br) ctx->DrawTextW(note.text.c_str(),
                                   static_cast<UINT32>(note.text.size()),
                                   m_bodyFmt.Get(), textR, br,
                                   D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }
}

// ── Main Paint ────────────────────────────────────────────────────────────────

void NotesPanel::Paint(ID2D1DeviceContext* ctx, D2D1_RECT_F rect) noexcept {
    if (!m_ctx || m_slideT < 0.01f) return;

    auto& brushes = m_ctx->Brushes();
    float dpr = m_dpr;

    // Panel background
    auto* bg = brushes.Get(Theme::BG_PANEL);
    if (bg) ctx->FillRectangle(rect, bg);

    // Left border line
    auto* border = brushes.Get(Theme::BORDER);
    if (border)
        ctx->DrawLine({ rect.left, rect.top },
                      { rect.left, rect.bottom }, border, 1.0f);

    // ── Header ────────────────────────────────────────────────────────────────
    float headerH = HEADER_H * dpr;
    D2D1_RECT_F headerRect = { rect.left, rect.top, rect.right, rect.top + headerH };
    auto* hdrBg = brushes.Get(Theme::BG_ELEVATED);
    if (hdrBg) ctx->FillRectangle(headerRect, hdrBg);

    // Title
    if (m_headerFmt) {
        D2D1_RECT_F titleR = { rect.left + 14.0f*dpr, rect.top,
                               rect.right - 14.0f*dpr, rect.top + headerH };
        auto* br = brushes.Get(Theme::TEXT_PRIMARY);
        if (br) {
            wchar_t titleBuf[32];
            if (m_notes.empty()) {
                wcscpy_s(titleBuf, L"Notes");
            } else {
                swprintf_s(titleBuf, L"Notes (%zu)", m_notes.size());
            }
            ctx->DrawTextW(titleBuf, static_cast<UINT32>(wcslen(titleBuf)),
                           m_headerFmt.Get(), titleR, br);
        }
    }

    // Header buttons: Export + New Note
    float btnSpacing = 4.0f * dpr;
    float exportBtnW = 36.0f * dpr;
    float newNoteBtnW = BTN_W * dpr;
    float btnH = BTN_H * dpr;

    // Export button (↓ icon)
    if (!m_notes.empty()) {
        float exportX = rect.right - newNoteBtnW - btnSpacing - exportBtnW - 8.0f * dpr;
        float exportY = rect.top + (headerH - btnH) * 0.5f;
        D2D1_RECT_F exportR = { exportX, exportY, exportX + exportBtnW, exportY + btnH };
        auto* borderBr = brushes.Get(Theme::TEXT_PRIMARY);
        if (borderBr) {
            D2D1_ROUNDED_RECT rr = { exportR, btnH * 0.5f, btnH * 0.5f };
            ctx->DrawRoundedRectangle(rr, borderBr, 1.0f);
        }
        if (m_btnIconFmt) {
            auto* iconBr = brushes.Get(Theme::TEXT_PRIMARY);
            if (iconBr) ctx->DrawTextW(L"\uE74B", 1, m_btnIconFmt.Get(), exportR, iconBr);
        }
    }

    // "+ New Note" button
    {
        float btnX = rect.right - newNoteBtnW - 8.0f * dpr;
        float btnY = rect.top + (headerH - btnH) * 0.5f;
        D2D1_RECT_F btnR = { btnX, btnY, btnX + newNoteBtnW, btnY + btnH };

        // Ghost pill outline
        auto* borderBr = brushes.Get(Theme::TEXT_PRIMARY);
        if (borderBr) {
            D2D1_ROUNDED_RECT rr = { btnR, btnH * 0.5f, btnH * 0.5f };
            ctx->DrawRoundedRectangle(rr, borderBr, 1.0f);
        }
        if (m_badgeFmt) {
            auto* br = brushes.Get(Theme::TEXT_PRIMARY);
            if (br) ctx->DrawTextW(L"+ New Note", 10, m_badgeFmt.Get(), btnR, br);
        }
    }

    // Header bottom border
    if (border) ctx->DrawLine({ rect.left, rect.top + headerH },
                               { rect.right, rect.top + headerH }, border, 1.0f);

    // ── Content area ──────────────────────────────────────────────────────────
    D2D1_RECT_F content = { rect.left, rect.top + headerH, rect.right, rect.bottom };
    ctx->PushAxisAlignedClip(content, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    if (m_notes.empty()) {
        PaintEmptyState(ctx, content);
    } else {
        float pad  = CARD_GAP * dpr;
        float noteH = CARD_H * dpr;
        float y    = content.top + pad - m_scrollY * dpr;
        int   idx  = 0;

        for (const auto& note : m_notes) {
            if (y + noteH < content.top) { y += noteH + pad; ++idx; continue; }
            if (y > content.bottom) break;

            D2D1_RECT_F noteR = { rect.left + pad, y,
                                  rect.right - pad, y + noteH };
            PaintNote(ctx, note, noteR, m_hoveredNote == idx, idx);
            y += noteH + pad;
            ++idx;
        }
    }

    ctx->PopAxisAlignedClip();
}

// ── Input ─────────────────────────────────────────────────────────────────────

bool NotesPanel::OnLButtonDown(POINT lp, D2D1_RECT_F rect) noexcept {
    if (m_slideT < 0.5f) return false;

    D2D1_POINT_2F pt = { static_cast<float>(lp.x), static_cast<float>(lp.y) };
    if (!Math::RectContains(rect, pt)) return false;

    float ptX = static_cast<float>(lp.x);
    float ptY = static_cast<float>(lp.y);
    float dpr = m_dpr;

    // 1. Check header buttons
    float headerH = HEADER_H * dpr;
    float btnH_px = BTN_H * dpr;
    float newNoteBtnW = BTN_W * dpr;
    float exportBtnW = 36.0f * dpr;
    float btnSpacing = 4.0f * dpr;

    // Export button hit test
    if (!m_notes.empty()) {
        float exportX = rect.right - newNoteBtnW - btnSpacing - exportBtnW - 8.0f * dpr;
        float exportY = rect.top + (headerH - btnH_px) * 0.5f;
        D2D1_RECT_F exportR = { exportX, exportY, exportX + exportBtnW, exportY + btnH_px };
        if (Math::RectContains(exportR, { ptX, ptY })) {
            if (onExportNotes) onExportNotes();
            return true;
        }
    }

    // New Note button hit test
    {
        float btnX = rect.right - newNoteBtnW - 8.0f * dpr;
        float btnY = rect.top + (headerH - btnH_px) * 0.5f;
        D2D1_RECT_F btnR = { btnX, btnY, btnX + newNoteBtnW, btnY + btnH_px };
        if (Math::RectContains(btnR, { ptX, ptY })) {
            CommitEdit();
            if (onNewNote) onNewNote();
            return true;
        }
    }

    // 2. Check note cards in content area
    float contentTop = rect.top + headerH;
    if (ptY < contentTop || ptY > rect.bottom || ptX < rect.left || ptX > rect.right) return false;

    float pad = CARD_GAP * dpr;
    float noteH = CARD_H * dpr;
    float itemH = noteH + pad;
    float relY = (ptY - contentTop) + m_scrollY * dpr;
    int idx = static_cast<int>(relY / itemH);

    if (idx >= 0 && idx < static_cast<int>(m_notes.size())) {
        float cardTop = contentTop + idx * itemH + pad - m_scrollY * dpr;
        D2D1_RECT_F cardR = { rect.left + pad, cardTop, rect.right - pad, cardTop + noteH };

        float stripW_px = STRIP_W * dpr;
        float contentLeft = cardR.left + stripW_px + 10.0f * dpr;
        float contentRight = cardR.right - 10.0f * dpr;

        // Delete button (top right of card)
        float delSz = 20.0f * dpr;
        D2D1_RECT_F delR = { contentRight - delSz, cardR.top + 6.0f * dpr,
                             contentRight, cardR.top + 6.0f * dpr + delSz };
        if (Math::RectContains(delR, { ptX, ptY })) {
            CommitEdit();
            DeleteNote(m_notes[idx].id);
            return true;
        }

        // Color dots hit test
        float dotR = COLOR_DOT_R * dpr;
        float dotGap = COLOR_DOT_GAP * dpr;
        float dotY = cardR.top + 8.0f*dpr + 18.0f*dpr + 2.0f*dpr + dotR + 2.0f*dpr;
        float dotX = contentLeft + dotR;
        for (int c = 0; c < NUM_COLORS; ++c) {
            float dist = std::sqrtf((ptX - dotX) * (ptX - dotX) + (ptY - dotY) * (ptY - dotY));
            if (dist <= dotR + 3.0f * dpr) {
                m_notes[idx].color = s_colors[c];
                if (onNotesChanged) onNotesChanged();
                if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
                return true;
            }
            dotX += (dotR * 2.0f + dotGap);
        }

        // Text area click — enter edit mode
        float textTop = cardR.top + 8.0f*dpr + 18.0f*dpr + 2.0f*dpr + dotR*2.0f + 8.0f*dpr;
        D2D1_RECT_F textR = { contentLeft, textTop, contentRight, cardR.bottom - 8.0f*dpr };
        if (Math::RectContains(textR, { ptX, ptY })) {
            CommitEdit(); // Commit any previous edit
            m_editingNoteIdx = idx;
            m_editText = m_notes[idx].text;
            m_editCaret = static_cast<int>(m_editText.size());
            m_caretBlinkTime = 0;
            m_caretVisible = true;
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
            return true;
        }

        // Card body click -> jump to page
        CommitEdit();
        if (onPageJump) onPageJump(m_notes[idx].page);
        return true;
    }

    // Clicked outside cards: commit edit
    CommitEdit();
    return false;
}

bool NotesPanel::OnMouseMove(POINT lp, D2D1_RECT_F rect) noexcept {
    if (m_slideT < 0.5f) return false;

    float ptX = static_cast<float>(lp.x);
    float ptY = static_cast<float>(lp.y);

    if (ptX < rect.left || ptX > rect.right) {
        if (m_hoveredNote != -1) {
            m_hoveredNote = -1;
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return false;
    }

    float headerH = HEADER_H * m_dpr;
    float contentTop = rect.top + headerH;
    if (ptY < contentTop) {
        if (m_hoveredNote != -1) {
            m_hoveredNote = -1;
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return false;
    }

    float pad = CARD_GAP * m_dpr;
    float noteH = CARD_H * m_dpr;
    float itemH = noteH + pad;
    float relY = (ptY - contentTop) + m_scrollY * m_dpr;
    int idx = static_cast<int>(relY / itemH);

    int newHover = (idx >= 0 && idx < static_cast<int>(m_notes.size())) ? idx : -1;
    if (newHover != m_hoveredNote) {
        m_hoveredNote = newHover;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }
    return newHover != -1;
}

void NotesPanel::OnMouseLeave() noexcept {
    if (m_hoveredNote != -1) {
        m_hoveredNote = -1;
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

bool NotesPanel::OnScroll(float delta) noexcept {
    float maxScrollPx = static_cast<float>(m_notes.size()) * (CARD_H + CARD_GAP) - (m_physicalH - HEADER_H * m_dpr);
    float maxScroll = std::max(0.0f, maxScrollPx / m_dpr);

    m_scrollY -= delta * 3.0f;
    m_scrollY = std::max(0.0f, std::min(m_scrollY, maxScroll));
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    return true;
}

bool NotesPanel::OnChar(wchar_t ch) noexcept {
    if (m_editingNoteIdx < 0) return false;

    if (ch == L'\r' || ch == L'\n') {
        // Enter: add newline
        m_editText.insert(m_editCaret, 1, L'\n');
        m_editCaret++;
    } else if (ch == L'\b') {
        // Backspace
        if (m_editCaret > 0 && !m_editText.empty()) {
            m_editText.erase(m_editCaret - 1, 1);
            m_editCaret--;
        }
    } else if (ch == 27) {
        // Escape: cancel edit
        CancelEdit();
    } else if (ch >= 32) {
        // Normal character
        m_editText.insert(m_editCaret, 1, ch);
        m_editCaret++;
    }

    m_caretBlinkTime = 0;
    m_caretVisible = true;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    return true;
}

bool NotesPanel::OnKeyDown(WPARAM key) noexcept {
    if (m_editingNoteIdx < 0) return false;

    switch (key) {
        case VK_LEFT:
            if (m_editCaret > 0) m_editCaret--;
            break;
        case VK_RIGHT:
            if (m_editCaret < static_cast<int>(m_editText.size())) m_editCaret++;
            break;
        case VK_HOME:
            m_editCaret = 0;
            break;
        case VK_END:
            m_editCaret = static_cast<int>(m_editText.size());
            break;
        case VK_DELETE:
            if (m_editCaret < static_cast<int>(m_editText.size())) {
                m_editText.erase(m_editCaret, 1);
            }
            break;
        case VK_ESCAPE:
            CancelEdit();
            break;
        case VK_TAB:
            CommitEdit();
            break;
        default:
            return false;
    }

    m_caretBlinkTime = 0;
    m_caretVisible = true;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    return true;
}

bool NotesPanel::OnPaste(const std::wstring& text) noexcept {
    if (m_editingNoteIdx < 0 || text.empty()) return false;

    // CRLF/CR -> LF so pasted newlines match typed ones
    std::wstring normalized;
    normalized.reserve(text.size());
    for (wchar_t ch : text) {
        if (ch != L'\r') normalized.push_back(ch);
    }
    if (normalized.empty()) return false;

    m_editText.insert(m_editCaret, normalized);
    m_editCaret += static_cast<int>(normalized.size());

    m_caretBlinkTime = 0;
    m_caretVisible = true;
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    return true;
}

// ── Data manipulation ─────────────────────────────────────────────────────────

void NotesPanel::SetNotes(std::vector<NoteItem>&& notes) noexcept {
    CancelEdit();
    m_notes = std::move(notes);
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void NotesPanel::SetCurrentPage(int page) noexcept {
    m_currentPage = page;
}

void NotesPanel::AddNote(int page, const std::wstring& text, D2D1_COLOR_F color) noexcept {
    NoteItem item;
    item.id = GetTickCount64();
    item.page = page;
    item.text = text;
    item.color = color;
    item.createdAt = GetTickCount64();
    m_notes.push_back(std::move(item));
    if (onNotesChanged) onNotesChanged();
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void NotesPanel::DeleteNote(uint64_t id) noexcept {
    auto it = std::remove_if(m_notes.begin(), m_notes.end(), [id](const NoteItem& n) {
        return n.id == id;
    });
    if (it != m_notes.end()) {
        m_notes.erase(it, m_notes.end());
        if (onDeleteNote) onDeleteNote(id);
        if (onNotesChanged) onNotesChanged();
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

// ── Export ─────────────────────────────────────────────────────────────────────

void NotesPanel::ExportNotesToTxt(HWND hwnd, const std::wstring& docName) noexcept {
    if (m_notes.empty()) return;

    // Use IFileSaveDialog for native Save As
    ComPtr<IFileSaveDialog> pDialog;
    HRESULT hr = CoCreateInstance(CLSID_FileSaveDialog, nullptr,
                                  CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog));
    if (FAILED(hr)) return;

    // Set file types
    COMDLG_FILTERSPEC fileTypes[] = {
        { L"Text Files (*.txt)", L"*.txt" },
        { L"All Files (*.*)",    L"*.*"   }
    };
    pDialog->SetFileTypes(2, fileTypes);
    pDialog->SetFileTypeIndex(1);
    pDialog->SetDefaultExtension(L"txt");

    // Default filename
    std::wstring defaultName = docName;
    if (defaultName.size() > 4 && defaultName.substr(defaultName.size() - 4) == L".pdf") {
        defaultName = defaultName.substr(0, defaultName.size() - 4);
    }
    defaultName += L"_notes";
    pDialog->SetFileName(defaultName.c_str());
    pDialog->SetTitle(L"Export Notes");

    hr = pDialog->Show(hwnd);
    if (FAILED(hr)) return; // User cancelled

    ComPtr<IShellItem> pItem;
    hr = pDialog->GetResult(&pItem);
    if (FAILED(hr)) return;

    PWSTR pszFilePath = nullptr;
    hr = pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath);
    if (FAILED(hr) || !pszFilePath) return;

    std::wstring filePath(pszFilePath);
    CoTaskMemFree(pszFilePath);

    // Format notes content
    std::wstring content;
    content += L"Nighthawk PDF Reader \u2014 Notes Export\r\n";
    content += L"Document: " + docName + L"\r\n";

    // Current date/time
    auto now = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(now);
    struct tm localTime;
    localtime_s(&localTime, &tt);
    wchar_t dateBuf[64];
    wcsftime(dateBuf, 64, L"%Y-%m-%d %H:%M:%S", &localTime);
    content += L"Exported: ";
    content += dateBuf;
    content += L"\r\n";
    content += L"\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\r\n\r\n";

    for (const auto& note : m_notes) {
        wchar_t pageLabel[32];
        swprintf_s(pageLabel, L"[Page %d]", note.page + 1);
        content += pageLabel;
        content += L" \u2014 ";
        content += ColorName(note.color);
        content += L"\r\n";
        content += note.text;
        content += L"\r\n\r\n";
    }

    // Write UTF-8 with BOM
    std::string u8Content;
    int u8len = WideCharToMultiByte(CP_UTF8, 0, content.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (u8len > 0) {
        u8Content.resize(u8len - 1);
        WideCharToMultiByte(CP_UTF8, 0, content.c_str(), -1, u8Content.data(), u8len, nullptr, nullptr);
    }

    std::ofstream file(filePath, std::ios::binary);
    if (file.is_open()) {
        // UTF-8 BOM
        file.write("\xEF\xBB\xBF", 3);
        file.write(u8Content.data(), u8Content.size());
        LOG_INFO("Exported %zu notes to %ls", m_notes.size(), filePath.c_str());
    }
}

} // namespace Nighthawk
