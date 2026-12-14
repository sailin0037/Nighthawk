#include "ModePicker.hpp"
#include <algorithm>

namespace Nighthawk {

HRESULT ModePicker::Init(D2DContext* ctx, HWND hwnd) noexcept {
    m_ctx = ctx;
    m_hwnd = hwnd;

    auto dw = ctx->DWrite();
    float dpr = ctx->Metrics().dpr;
    dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.0f * dpr, L"en-us", &m_nameFmt);
    dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.5f * dpr, L"en-us", &m_descFmt);
    dw->CreateTextFormat(L"Segoe MDL2 Assets", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 14.0f * dpr, L"en-us", &m_iconFmt);
    dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f * dpr, L"en-us", &m_headerFmt);

    m_descFmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    m_descFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_nameFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_iconFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    m_iconFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    m_headerFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    ctx->Ctx()->CreateSolidColorBrush(D2D1::ColorF(0), &m_brush);
    return S_OK;
}

void ModePicker::Release() noexcept {
    m_nameFmt.Reset();
    m_descFmt.Reset();
    m_iconFmt.Reset();
    m_headerFmt.Reset();
    m_brush.Reset();
}

void ModePicker::Show(D2D1_RECT_F anchorRect, float dpr) noexcept {
    m_dpr = dpr;
    m_visible = true;
    m_hovered = -1;
    m_scrollY = 0.0f;
    UpdateLayout();

    float width = DROPDOWN_WIDTH * dpr;
    float height = std::min(m_contentHeight, 520.0f * dpr);

    m_rect.left = anchorRect.left;
    m_rect.top = anchorRect.bottom + (4.0f * dpr);
    m_rect.right = m_rect.left + width;
    m_rect.bottom = m_rect.top + height;

    RECT rcClient;
    GetClientRect(m_hwnd, &rcClient);
    if (m_rect.right > rcClient.right - 10.0f) {
        float shift = m_rect.right - (rcClient.right - 10.0f);
        m_rect.left -= shift;
        m_rect.right -= shift;
    }
}

void ModePicker::Hide() noexcept {
    m_visible = false;
}

bool ModePicker::Contains(POINT pt) const noexcept {
    if (!m_visible) return false;
    return (pt.x >= m_rect.left && pt.x <= m_rect.right && pt.y >= m_rect.top && pt.y <= m_rect.bottom);
}

void ModePicker::UpdateLayout() noexcept {
    m_rows.clear();
    float y = 0.0f;
    float w = DROPDOWN_WIDTH * m_dpr;

    auto addBioMode = [&](ReadingMode mode) {
        m_rows.push_back({ D2D1::RectF(0, y, w, y + ROW_HEIGHT_BIO * m_dpr), mode, false });
        y += ROW_HEIGHT_BIO * m_dpr;
    };

    auto addClassicMode = [&](ReadingMode mode) {
        m_rows.push_back({ D2D1::RectF(0, y, w, y + ROW_HEIGHT_CLASSIC * m_dpr), mode, false });
        y += ROW_HEIGHT_CLASSIC * m_dpr;
    };

    addBioMode(ReadingMode::Forest);
    addBioMode(ReadingMode::Campfire);
    addBioMode(ReadingMode::Hunter);
    addBioMode(ReadingMode::Savanna);
    addBioMode(ReadingMode::Ocean);
    addBioMode(ReadingMode::Predator);
    addBioMode(ReadingMode::Autumn);
    addBioMode(ReadingMode::Glacier);
    addBioMode(ReadingMode::Twilight);
    addBioMode(ReadingMode::Synapse);

    m_rows.push_back({ D2D1::RectF(0, y, w, y + HEADER_HEIGHT * m_dpr), ReadingMode::COUNT, true });
    y += HEADER_HEIGHT * m_dpr;

    if (m_classicExpanded) {
        addClassicMode(ReadingMode::SmartInvert);
        addClassicMode(ReadingMode::FullInvert);
        addClassicMode(ReadingMode::Sepia);
        addClassicMode(ReadingMode::Original);
    }
    m_contentHeight = y;
}

int ModePicker::HitRow(POINT pt) const noexcept {
    if (!Contains(pt)) return -1;
    float localY = (pt.y - m_rect.top) + m_scrollY;
    for (size_t i = 0; i < m_rows.size(); ++i) {
        if (localY >= m_rows[i].rect.top && localY < m_rows[i].rect.bottom) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void ModePicker::PaintColorSwatch(ID2D1DeviceContext* ctx, D2D1_RECT_F rect, const BioModeProfile* profile) noexcept {
    // Top half background, bottom half text
    D2D1_RECT_F topHalf = { rect.left, rect.top, rect.right, rect.top + (rect.bottom - rect.top) / 2.0f };
    D2D1_RECT_F bottomHalf = { rect.left, topHalf.bottom, rect.right, rect.bottom };

    m_brush->SetColor(profile->pageBg);
    ctx->FillRectangle(topHalf, m_brush.Get());
    m_brush->SetColor(profile->pageText);
    ctx->FillRectangle(bottomHalf, m_brush.Get());

    // Border
    m_brush->SetColor(D2D1::ColorF(0.5f, 0.5f, 0.5f, 0.5f));
    ctx->DrawRectangle(rect, m_brush.Get(), 1.0f);
}

void ModePicker::PaintHeader(ID2D1DeviceContext* ctx, const RowLayout& row, bool hovered) noexcept {
    if (hovered) {
        m_brush->SetColor(Theme::ActiveProfile->chromeHover);
        ctx->FillRectangle(row.rect, m_brush.Get());
    }

    D2D1_RECT_F iconRect = { row.rect.left + 16.0f * m_dpr, row.rect.top, row.rect.left + 36.0f * m_dpr, row.rect.bottom };
    D2D1_RECT_F textRect = { iconRect.right + 4.0f * m_dpr, row.rect.top, row.rect.right, row.rect.bottom };

    m_brush->SetColor(Theme::ActiveProfile->chromeText);
    ctx->DrawTextW(m_classicExpanded ? L"\uE70D" : L"\uE76C", 1, m_iconFmt.Get(), iconRect, m_brush.Get());
    ctx->DrawTextW(L"Classic Modes", 13, m_headerFmt.Get(), textRect, m_brush.Get());
}

void ModePicker::PaintRow(ID2D1DeviceContext* ctx, const RowLayout& row, bool hovered, bool active) noexcept {
    if (hovered) {
        m_brush->SetColor(Theme::ActiveProfile->chromeHover);
        ctx->FillRectangle(row.rect, m_brush.Get());
    }

    const BioModeProfile* profile = Profiles::GetProfile(row.mode);

    if (active) {
        // Accent bar on left
        D2D1_RECT_F accent = { row.rect.left, row.rect.top, row.rect.left + 3.0f * m_dpr, row.rect.bottom };
        m_brush->SetColor(profile->chromeHover); // Use mode's accent
        ctx->FillRectangle(accent, m_brush.Get());
    }

    float p = 12.0f * m_dpr;

    // Swatch
    D2D1_RECT_F swatchRect = { row.rect.left + p, row.rect.top + (row.rect.bottom - row.rect.top)/2.0f - 8.0f * m_dpr,
                               row.rect.left + p + 16.0f * m_dpr, row.rect.top + (row.rect.bottom - row.rect.top)/2.0f + 8.0f * m_dpr };
    PaintColorSwatch(ctx, swatchRect, profile);

    // Icon
    D2D1_RECT_F iconRect = { swatchRect.right + 8.0f * m_dpr, row.rect.top, swatchRect.right + 32.0f * m_dpr, row.rect.bottom };
    m_brush->SetColor(Theme::ActiveProfile->chromeText);
    ctx->DrawTextW(profile->icon, static_cast<UINT32>(wcslen(profile->icon)), m_iconFmt.Get(), iconRect, m_brush.Get());

    // Text
    D2D1_RECT_F textRect = { iconRect.right + 4.0f * m_dpr, row.rect.top, row.rect.right - 36.0f * m_dpr, row.rect.bottom };

    if (!profile->isLegacy) {
        // Two lines
        D2D1_RECT_F titleRect = textRect; titleRect.bottom -= 14.0f * m_dpr;
        D2D1_RECT_F descRect  = textRect; descRect.top += 16.0f * m_dpr;

        ctx->DrawTextW(profile->name, static_cast<UINT32>(wcslen(profile->name)), m_nameFmt.Get(), titleRect, m_brush.Get());
        m_brush->SetColor(D2D1::ColorF(Theme::ActiveProfile->chromeText.r, Theme::ActiveProfile->chromeText.g, Theme::ActiveProfile->chromeText.b, 0.7f));
        ctx->DrawTextW(profile->description, static_cast<UINT32>(wcslen(profile->description)), m_descFmt.Get(), descRect, m_brush.Get());
    } else {
        // One line
        ctx->DrawTextW(profile->name, static_cast<UINT32>(wcslen(profile->name)), m_nameFmt.Get(), textRect, m_brush.Get());
    }

    // Checkmark if active
    if (active) {
        D2D1_RECT_F checkRect = { textRect.right, row.rect.top, row.rect.right - p, row.rect.bottom };
        m_brush->SetColor(Theme::ActiveProfile->chromeText);
        ctx->DrawTextW(L"\uE73E", 1, m_iconFmt.Get(), checkRect, m_brush.Get());
    }
}

void ModePicker::Paint(ID2D1DeviceContext* ctx) noexcept {
    if (!m_visible) return;

    // Dropdown Background
    m_brush->SetColor(Theme::ActiveProfile->chromeBg);
    D2D1_ROUNDED_RECT bgRect = { m_rect, 6.0f * m_dpr, 6.0f * m_dpr };
    ctx->FillRoundedRectangle(bgRect, m_brush.Get());

    m_brush->SetColor(Theme::ActiveProfile->chromeBorder);
    ctx->DrawRoundedRectangle(bgRect, m_brush.Get(), 1.0f);

    // Clip to rounded rect
    ComPtr<ID2D1Layer> layer;
    ctx->CreateLayer(&layer);

    D2D1_LAYER_PARAMETERS params = D2D1::LayerParameters(
        m_rect, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
        D2D1::IdentityMatrix(), 1.0f, nullptr,
        D2D1_LAYER_OPTIONS_NONE
    );

    ctx->PushLayer(params, layer.Get());

    // Setup transform for scroll
    D2D1_MATRIX_3X2_F transform;
    ctx->GetTransform(&transform);
    D2D1_MATRIX_3X2_F scrollTrans = transform * D2D1::Matrix3x2F::Translation(m_rect.left, m_rect.top - m_scrollY);
    ctx->SetTransform(scrollTrans);

    // Paint rows
    for (size_t i = 0; i < m_rows.size(); ++i) {
        bool hovered = (m_hovered == static_cast<int>(i));
        const auto& row = m_rows[i];

        if (row.isHeader) {
            PaintHeader(ctx, row, hovered);
        } else {
            bool active = (Profiles::GetProfile(row.mode) == Theme::ActiveProfile);
            PaintRow(ctx, row, hovered, active);
        }
    }

    ctx->SetTransform(transform);
    ctx->PopLayer();
}

bool ModePicker::OnLButtonDown(POINT pt) noexcept {
    if (!Contains(pt)) return false;
    int hit = HitRow(pt);
    if (hit >= 0) {
        if (m_rows[hit].isHeader) {
            m_classicExpanded = !m_classicExpanded;
            UpdateLayout();
            InvalidateRect(m_hwnd, nullptr, FALSE);
        } else {
            if (onModeSelected) onModeSelected(m_rows[hit].mode);
        }
    }
    return true;
}

bool ModePicker::OnMouseMove(POINT pt) noexcept {
    if (!Contains(pt)) {
        if (m_hovered != -1) {
            m_hovered = -1;
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return false;
    }
    int hit = HitRow(pt);
    if (hit != m_hovered) {
        m_hovered = hit;
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
    return true;
}

bool ModePicker::OnMouseWheel(int delta) noexcept {
    if (!m_visible) return false;
    float maxScroll = std::max(0.0f, m_contentHeight - (m_rect.bottom - m_rect.top));
    m_scrollY -= delta * 0.5f;
    m_scrollY = std::clamp(m_scrollY, 0.0f, maxScroll);
    InvalidateRect(m_hwnd, nullptr, FALSE);
    return true;
}

bool ModePicker::OnKeyDown(UINT vk) noexcept {
    if (!m_visible) return false;
    if (vk == VK_ESCAPE) {
        Hide();
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return true;
    }
    return false;
}

} // namespace Nighthawk
