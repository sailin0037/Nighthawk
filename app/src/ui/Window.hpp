#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Window.hpp
// Top-level DPI-aware Win32 window. Orchestrates all UI panels.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <memory>
#include <functional>

#include "Theme.hpp"
#include "TitleBar.hpp"
#include "Toolbar.hpp"
#include "Sidebar.hpp"
#include "Viewer.hpp"
#include "NotesPanel.hpp"
#include "StatusBar.hpp"
#include "CommandPalette.hpp"
#include "ModePicker.hpp"
#include "../render/D2DContext.hpp"
#include "../render/TextureCache.hpp"
#include "../render/RenderCoordinator.hpp"
#include "../thread/ThreadPool.hpp"
#include "../pdf/Document.hpp"
#include "../app/Settings.hpp"
#include "../utils/Timer.hpp"

namespace Nighthawk {

class Window {
public:
    Window() noexcept  = default;
    ~Window()          { Destroy(); }

    Window(const Window&)            = delete;
    Window& operator=(const Window&) = delete;

    // Create & show the window
    bool Create(HINSTANCE hInstance) noexcept;
    void Destroy() noexcept;

    // Run message pump (blocks until WM_QUIT)
    int  RunMessageLoop() noexcept;

    // Programmatic open (called from app after file dialog)
    void OpenFile(const std::wstring& path) noexcept;

    // Reopen last session's file/page/zoom (main() calls this at startup only
    // when no document was supplied on the command line)
    void RestoreLastSession() noexcept;

    // Fullscreen toggle
    void SetFullscreen(bool fullscreen) noexcept;

    [[nodiscard]] HWND Handle() const noexcept { return m_hwnd; }

private:
    // Win32 plumbing
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) noexcept;
    LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM w, LPARAM l) noexcept;

    // Message handlers
    LRESULT OnCreate()   noexcept;
    LRESULT OnDestroy()  noexcept;
    LRESULT OnSize(UINT w, UINT h)      noexcept;
    LRESULT OnPaint()                   noexcept;
    LRESULT OnDpiChanged(UINT dpi, const RECT* suggested) noexcept;
    LRESULT OnNcCalcSize(WPARAM w, LPARAM l) noexcept;
    LRESULT OnNcHitTest(LPARAM l)       noexcept;
    LRESULT OnMouseMove(WPARAM w, LPARAM l) noexcept;
    LRESULT OnLButtonDown(WPARAM w, LPARAM l) noexcept;
    LRESULT OnLButtonUp(WPARAM w, LPARAM l)   noexcept;
    LRESULT OnMouseWheel(WPARAM w, LPARAM l)  noexcept;
    LRESULT OnMouseLeave()              noexcept;
    LRESULT OnKeyDown(WPARAM key, LPARAM flags) noexcept;
    LRESULT OnDropFiles(HDROP hdrop)    noexcept;
    LRESULT OnTimer(UINT_PTR id)        noexcept;

    // Layout computation
    void ComputeLayout() noexcept;
    void Paint()         noexcept;
    void UpdateWindowFrame() noexcept;
    void SetSidebarVisible(bool visible) noexcept;
    void SetNotesVisible(bool visible) noexcept;

    // Animation timer
    void StartAnimTimer() noexcept;
    void StopAnimTimer()  noexcept;
    void OnAnimationFrame(float dt) noexcept;
    void ZoomBy(float factor) noexcept;
    bool m_animTimerRunning = false;
    bool m_frameSignaled = false;
    bool m_inSizeMove = false;
    WheelScrollSettings m_wheelSettings;

    // File dialog
    std::wstring ShowOpenFileDialog() noexcept;
    void ShowSettingsDialog() noexcept;

    // Notes persistence
    void LoadNotesForDocument(const std::wstring& path) noexcept;
    void SaveNotesForDocument(const std::wstring& path) noexcept;

    // Settings / session persistence
    void ApplySettings() noexcept;          // Restore mode + panel visibility at startup
    void SaveSettings() noexcept;           // Snapshot mode, panels, placement, last file/page
    void RefreshRecentCommands() noexcept;  // Sync palette's "recent:" commands with settings

    // ── Members ───────────────────────────────────────────────────────────────
    HWND        m_hwnd      = nullptr;
    HINSTANCE   m_hInstance = nullptr;

    // Settings / session
    SettingsManager m_settings;

    // D2D rendering
    D2DContext  m_d2d;

    // Backend pipeline
    std::unique_ptr<ThreadPool>        m_threadPool;
    std::unique_ptr<TextureCache>      m_textureCache;
    std::unique_ptr<RenderCoordinator> m_renderCoordinator;
    std::shared_ptr<Document>          m_document;

    // Panels
    TitleBar    m_titleBar;
    Toolbar     m_toolbar;
    Sidebar     m_sidebar;
    Viewer      m_viewer;
    NotesPanel     m_notes;
    StatusBar      m_statusBar;
    CommandPalette m_commandPalette;
    ModePicker     m_modePicker;

    // Layout rects (in DEVICE pixels)
    D2D1_RECT_F m_titleRect   = {};
    D2D1_RECT_F m_toolbarRect = {};
    D2D1_RECT_F m_sidebarRect = {};
    D2D1_RECT_F m_viewerRect  = {};
    D2D1_RECT_F m_notesRect   = {};
    D2D1_RECT_F m_statusRect  = {};

    // State
    ToolbarState   m_toolbarState;
    StatusBarState m_statusState;
    bool           m_sidebarVisible = true;
    bool           m_notesVisible   = false;
    bool           m_fullscreen     = false;
    bool           m_fullscreenChromeVisible = false;
    bool           m_mouseTracking  = false;
    bool           m_isActive       = true;
    bool           m_showToolbar    = true;
    bool           m_showStatusBar = true;

    // Timing
    FPSCounter  m_fps;
    uint64_t    m_lastFrameTime = 0;
    static constexpr UINT_PTR ANIM_TIMER_ID = 1;

    // Drag/drop
    bool m_isDragging = false;
    std::wstring m_currentDocPath;

    // Window placement for fullscreen restore
    WINDOWPLACEMENT m_savedPlacement = { sizeof(WINDOWPLACEMENT) };
    LONG m_savedWindowStyle = 0;
};

} // namespace Nighthawk
