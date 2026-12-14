#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — CommandPalette.hpp
// Ctrl+K overlay dialog for quick keyboard command search and execution.
// ═══════════════════════════════════════════════════════════════════════════════
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <functional>
#include "Theme.hpp"
#include "../render/D2DContext.hpp"

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

struct CommandItem {
    std::wstring id;
    std::wstring label;
    std::wstring shortcut;
    const wchar_t* icon;
    std::function<void()> action;
};

class CommandPalette {
public:
    CommandPalette() noexcept = default;
    ~CommandPalette()         { Release(); }

    HRESULT Init(D2DContext* ctx, HWND hwnd) noexcept;
    void    Release() noexcept;

    void SetOpen(bool open) noexcept;
    [[nodiscard]] bool IsOpen() const noexcept { return m_isOpen; }

    void RegisterCommand(CommandItem&& item) noexcept;
    void SetRecentCommands(std::vector<CommandItem>&& recents) noexcept;

    // Paint overlay covering the window
    void Paint(ID2D1DeviceContext* ctx, float physicalW, float physicalH) noexcept;

    // Keyboard and mouse events
    bool OnKeyDown(WPARAM key) noexcept;
    bool OnChar(wchar_t ch) noexcept;
    bool OnLButtonDown(POINT lp) noexcept;

private:
    void FilterCommands() noexcept;
    [[nodiscard]] D2D1_RECT_F DialogRect(float physicalW, float physicalH) const noexcept;

    D2DContext*               m_ctx  = nullptr;
    HWND                      m_hwnd = nullptr;
    ComPtr<IDWriteTextFormat> m_inputFmt;
    ComPtr<IDWriteTextFormat> m_itemFmt;
    ComPtr<IDWriteTextFormat> m_shortcutFmt;
    ComPtr<IDWriteTextFormat> m_iconFmt;

    bool                      m_isOpen = false;
    std::wstring              m_query;
    int                       m_selectedIndex = 0;

    std::vector<CommandItem>  m_allCommands;
    std::vector<int>          m_filteredIndices;
};

} // namespace Nighthawk
