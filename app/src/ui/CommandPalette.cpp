// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — CommandPalette.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "CommandPalette.hpp"
#include "../utils/Math.hpp"
#include <algorithm>
#include <cwctype>
#include <iterator>

namespace Nighthawk {

HRESULT CommandPalette::Init(D2DContext* ctx, HWND hwnd) noexcept {
    m_ctx  = ctx;
    m_hwnd = hwnd;

    ctx->GetTextFormat(Theme::FONT_SIZE_MEDIUM, DWRITE_FONT_WEIGHT_NORMAL,
                       m_inputFmt.GetAddressOf());
    if (m_inputFmt) {
        m_inputFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_inputFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetTextFormat(Theme::FONT_SIZE_BODY, DWRITE_FONT_WEIGHT_NORMAL,
                       m_itemFmt.GetAddressOf());
    if (m_itemFmt) {
        m_itemFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_itemFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetTextFormat(Theme::FONT_SIZE_SMALL, DWRITE_FONT_WEIGHT_NORMAL,
                       m_shortcutFmt.GetAddressOf());
    if (m_shortcutFmt) {
        m_shortcutFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        m_shortcutFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    ctx->GetIconFormat(Theme::FONT_SIZE_MEDIUM, m_iconFmt.GetAddressOf());
    if (m_iconFmt) {
        m_iconFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_iconFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    FilterCommands();
    return S_OK;
}

void CommandPalette::Release() noexcept {
    m_inputFmt.Reset();
    m_itemFmt.Reset();
    m_shortcutFmt.Reset();
    m_iconFmt.Reset();
    m_allCommands.clear();
    m_filteredIndices.clear();
}

void CommandPalette::SetOpen(bool open) noexcept {
    m_isOpen = open;
    if (open) {
        m_query.clear();
        m_selectedIndex = 0;
        FilterCommands();
    }
    if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
}

void CommandPalette::RegisterCommand(CommandItem&& item) noexcept {
    m_allCommands.push_back(std::move(item));
    FilterCommands();
}

void CommandPalette::SetRecentCommands(std::vector<CommandItem>&& recents) noexcept {
    const std::wstring prefix = L"recent:";
    m_allCommands.erase(
        std::remove_if(m_allCommands.begin(), m_allCommands.end(),
            [&prefix](const CommandItem& c) {
                return c.id.compare(0, prefix.size(), prefix) == 0;
            }),
        m_allCommands.end());
    m_allCommands.insert(m_allCommands.end(),
                         std::make_move_iterator(recents.begin()),
                         std::make_move_iterator(recents.end()));
    FilterCommands();
}

void CommandPalette::FilterCommands() noexcept {
    m_filteredIndices.clear();
    if (m_query.empty()) {
        for (int i = 0; i < static_cast<int>(m_allCommands.size()); ++i) {
            m_filteredIndices.push_back(i);
        }
    } else {
        std::wstring lowerQ = m_query;
        std::transform(lowerQ.begin(), lowerQ.end(), lowerQ.begin(), ::towlower);

        for (int i = 0; i < static_cast<int>(m_allCommands.size()); ++i) {
            std::wstring lowerL = m_allCommands[i].label;
            std::transform(lowerL.begin(), lowerL.end(), lowerL.begin(), ::towlower);
            if (lowerL.find(lowerQ) != std::wstring::npos) {
                m_filteredIndices.push_back(i);
            }
        }
    }
    m_selectedIndex = Math::Clamp(m_selectedIndex, 0, std::max(0, static_cast<int>(m_filteredIndices.size()) - 1));
}

D2D1_RECT_F CommandPalette::DialogRect(float physicalW, float physicalH) const noexcept {
    float dpr = m_ctx ? m_ctx->Metrics().dpr : 1.0f;
    float dlgW = std::clamp(physicalW * 0.45f, 520.0f * dpr, 750.0f * dpr);
    float dlgH = std::clamp(physicalH * 0.48f, 380.0f * dpr, 600.0f * dpr);
    float x = (physicalW - dlgW) * 0.5f;
    float y = physicalH * 0.12f;
    return { x, y, x + dlgW, y + dlgH };
}

void CommandPalette::Paint(ID2D1DeviceContext* ctx, float physicalW, float physicalH) noexcept {
    if (!m_isOpen || !m_ctx) return;
    auto& brushes = m_ctx->Brushes();
    float dpr = m_ctx->Metrics().dpr;

    // Scrim overlay over the entire window
    D2D1_COLOR_F dimColor = { 0.0f, 0.0f, 0.0f, 0.55f };
    auto* scrimBr = brushes.Get(dimColor);
    if (scrimBr) {
        ctx->FillRectangle({ 0.0f, 0.0f, physicalW, physicalH }, scrimBr);
    }

    D2D1_RECT_F dr = DialogRect(physicalW, physicalH);

    // Dialog card shadow
    for (int i = 6; i >= 1; --i) {
        float off = static_cast<float>(i) * 2.0f * dpr;
        float alpha = 0.04f * (7 - i);
        auto* shBr = brushes.Get({ 0.0f, 0.0f, 0.0f, alpha });
        if (shBr) {
            D2D1_ROUNDED_RECT rr = { { dr.left - off * 0.5f, dr.top + off * 0.5f,
                                      dr.right + off * 0.5f, dr.bottom + off },
                                     10.0f * dpr, 10.0f * dpr };
            ctx->FillRoundedRectangle(rr, shBr);
        }
    }

    // Dialog background
    auto* bgBr = brushes.Get(Theme::BG_ELEVATED);
    if (bgBr) {
        D2D1_ROUNDED_RECT rr = { dr, 8.0f * dpr, 8.0f * dpr };
        ctx->FillRoundedRectangle(rr, bgBr);
    }

    // Border
    auto* borderBr = brushes.Get(Theme::BORDER_ACTIVE);
    if (borderBr) {
        D2D1_ROUNDED_RECT rr = { dr, 8.0f * dpr, 8.0f * dpr };
        ctx->DrawRoundedRectangle(rr, borderBr, 1.5f * dpr);
    }

    // Input box header
    float inputH = 48.0f * dpr;
    D2D1_RECT_F inputRect = { dr.left, dr.top, dr.right, dr.top + inputH };

    // Search icon
    if (m_iconFmt) {
        D2D1_RECT_F iconR = { dr.left + 12.0f * dpr, dr.top, dr.left + 36.0f * dpr, dr.top + inputH };
        auto* iconBr = brushes.Get(Theme::TEXT_PRIMARY);
        if (iconBr) ctx->DrawTextW(L"\uE721", 1, m_iconFmt.Get(), iconR, iconBr);
    }

    // Input text or placeholder
    if (m_inputFmt) {
        D2D1_RECT_F textR = { dr.left + 42.0f * dpr, dr.top, dr.right - 12.0f * dpr, dr.top + inputH };
        if (m_query.empty()) {
            auto* phBr = brushes.Get(Theme::TEXT_DISABLED);
            if (phBr) ctx->DrawTextW(L"Type a command or search...", 26, m_inputFmt.Get(), textR, phBr);
        } else {
            auto* txtBr = brushes.Get(Theme::TEXT_PRIMARY);
            if (txtBr) ctx->DrawTextW(m_query.c_str(), static_cast<UINT32>(m_query.size()), m_inputFmt.Get(), textR, txtBr);
        }
    }

    // Divider line
    auto* sepBr = brushes.Get(Theme::BORDER);
    if (sepBr) {
        ctx->DrawLine({ dr.left, dr.top + inputH }, { dr.right, dr.top + inputH }, sepBr, 1.0f);
    }

    // Command list
    float itemH = 38.0f * dpr;
    float curY  = dr.top + inputH + 6.0f * dpr;
    float padX  = 8.0f * dpr;

    for (int i = 0; i < static_cast<int>(m_filteredIndices.size()); ++i) {
        if (curY + itemH > dr.bottom - 4.0f * dpr) break;

        int cmdIdx = m_filteredIndices[i];
        const auto& cmd = m_allCommands[cmdIdx];
        bool selected = (i == m_selectedIndex);

        D2D1_RECT_F itemR = { dr.left + padX, curY, dr.right - padX, curY + itemH };

        if (selected) {
            auto* selBg = brushes.Get(Theme::BG_ACTIVE);
            if (selBg) {
                D2D1_ROUNDED_RECT rr = { itemR, 4.0f * dpr, 4.0f * dpr };
                ctx->FillRoundedRectangle(rr, selBg);
            }
            // Accent left bar
            auto* accBr = brushes.Get(Theme::TEXT_PRIMARY);
            if (accBr) {
                D2D1_RECT_F bar = { itemR.left, itemR.top + 4.0f * dpr, itemR.left + 3.0f * dpr, itemR.bottom - 4.0f * dpr };
                D2D1_ROUNDED_RECT brr = { bar, 1.5f * dpr, 1.5f * dpr };
                ctx->FillRoundedRectangle(brr, accBr);
            }
        }

        // Icon
        if (m_iconFmt && cmd.icon) {
            D2D1_RECT_F iconR = { itemR.left + 8.0f * dpr, itemR.top, itemR.left + 28.0f * dpr, itemR.bottom };
            auto* iconBr = brushes.Get(selected ? Theme::TEXT_PRIMARY : Theme::TEXT_SECONDARY);
            if (iconBr) ctx->DrawTextW(cmd.icon, 1, m_iconFmt.Get(), iconR, iconBr);
        }

        // Label
        if (m_itemFmt) {
            D2D1_RECT_F lblR = { itemR.left + 34.0f * dpr, itemR.top, itemR.right - 90.0f * dpr, itemR.bottom };
            auto* lblBr = brushes.Get(selected ? Theme::TEXT_PRIMARY : Theme::TEXT_SECONDARY);
            if (lblBr) ctx->DrawTextW(cmd.label.c_str(), static_cast<UINT32>(cmd.label.size()), m_itemFmt.Get(), lblR, lblBr);
        }

        // Shortcut
        if (m_shortcutFmt && !cmd.shortcut.empty()) {
            D2D1_RECT_F scR = { itemR.right - 84.0f * dpr, itemR.top, itemR.right - 8.0f * dpr, itemR.bottom };
            auto* scBr = brushes.Get(Theme::TEXT_DISABLED);
            if (scBr) ctx->DrawTextW(cmd.shortcut.c_str(), static_cast<UINT32>(cmd.shortcut.size()), m_shortcutFmt.Get(), scR, scBr);
        }

        curY += itemH + 2.0f * dpr;
    }
}

bool CommandPalette::OnKeyDown(WPARAM key) noexcept {
    if (!m_isOpen) return false;

    switch (key) {
        case VK_ESCAPE:
            SetOpen(false);
            return true;
        case VK_UP:
            if (!m_filteredIndices.empty()) {
                m_selectedIndex = (m_selectedIndex - 1 + static_cast<int>(m_filteredIndices.size())) % static_cast<int>(m_filteredIndices.size());
                if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
            }
            return true;
        case VK_DOWN:
            if (!m_filteredIndices.empty()) {
                m_selectedIndex = (m_selectedIndex + 1) % static_cast<int>(m_filteredIndices.size());
                if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
            }
            return true;
        case VK_RETURN:
            if (!m_filteredIndices.empty() && m_selectedIndex >= 0 && m_selectedIndex < static_cast<int>(m_filteredIndices.size())) {
                int cmdIdx = m_filteredIndices[m_selectedIndex];
                auto action = m_allCommands[cmdIdx].action;
                SetOpen(false);
                if (action) action();
            }
            return true;
        case VK_BACK:
            if (!m_query.empty()) {
                m_query.pop_back();
                FilterCommands();
                if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
            }
            return true;
        default:
            break;
    }
    return true; // Absorb keystrokes while palette is open
}

bool CommandPalette::OnChar(wchar_t ch) noexcept {
    if (!m_isOpen) return false;

    if (ch >= 32 && ch != 127) {
        m_query.push_back(ch);
        FilterCommands();
        if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
        return true;
    }
    return false;
}

bool CommandPalette::OnLButtonDown(POINT lp) noexcept {
    if (!m_isOpen || !m_ctx) return false;

    float dpr = m_ctx->Metrics().dpr;
    float px = static_cast<float>(lp.x);
    float py = static_cast<float>(lp.y);

    float pw = static_cast<float>(m_ctx->Metrics().physicalW);
    float ph = static_cast<float>(m_ctx->Metrics().physicalH);
    D2D1_RECT_F dr = DialogRect(pw, ph);

    if (!Math::RectContains(dr, { px, py })) {
        // Click outside closes the palette
        SetOpen(false);
        return true;
    }

    // Check click on items
    float inputH = 44.0f * dpr;
    float itemH  = 34.0f * dpr;
    float curY   = dr.top + inputH + 6.0f * dpr;

    for (int i = 0; i < static_cast<int>(m_filteredIndices.size()); ++i) {
        if (curY + itemH > dr.bottom - 4.0f * dpr) break;

        D2D1_RECT_F itemR = { dr.left + 8.0f * dpr, curY, dr.right - 8.0f * dpr, curY + itemH };
        if (Math::RectContains(itemR, { px, py })) {
            int cmdIdx = m_filteredIndices[i];
            auto action = m_allCommands[cmdIdx].action;
            SetOpen(false);
            if (action) action();
            return true;
        }
        curY += itemH + 2.0f * dpr;
    }

    return true;
}

} // namespace Nighthawk
