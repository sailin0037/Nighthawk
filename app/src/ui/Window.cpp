// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Window.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <dwmapi.h>
#include <fstream>
#include <algorithm>
#include <nlohmann/json.hpp>

#include "Window.hpp"
#include "../utils/Log.hpp"
#include "../utils/Math.hpp"

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comdlg32.lib")

namespace Nighthawk {

// ── Class registration + creation ────────────────────────────────────────────
static constexpr wchar_t CLASS_NAME[] = L"Nighthawk_Window";

bool Window::Create(HINSTANCE hInstance) noexcept {
    m_hInstance = hInstance;

    WNDCLASSEXW wc = {};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProc;
    wc.cbWndExtra    = sizeof(Window*);
    wc.hInstance     = hInstance;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr; // We paint everything
    wc.lpszClassName = CLASS_NAME;
    wc.hIcon         = LoadIcon(hInstance, MAKEINTRESOURCE(101));
    wc.hIconSm       = LoadIcon(hInstance, MAKEINTRESOURCE(101));

    if (!RegisterClassExW(&wc)) {
        LOG_ERROR("RegisterClassExW failed: %lu", GetLastError());
        return false;
    }

    // Initial size: 80% of primary monitor, or last saved placement
    wchar_t appdata[MAX_PATH] = {};
    DWORD appdataLen = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    if (appdataLen > 0 && appdataLen < MAX_PATH) {
        m_settings.Load(std::filesystem::path(appdata) / L"Nighthawk");
    } else {
        m_settings.Load(std::filesystem::path(L"."));
    }
    const AppSettings& cfg = m_settings.Settings();

    int ix = 0, iy = 0, iw = 0, ih = 0;
    if (cfg.placementValid) {
        iw = cfg.winW; ih = cfg.winH; ix = cfg.winX; iy = cfg.winY;

        // Reject placement that no longer intersects any monitor
        RECT proposed = { ix, iy, ix + iw, iy + ih };
        if (MonitorFromRect(&proposed, MONITOR_DEFAULTTONULL) == nullptr) {
            iw = ih = ix = iy = 0;
        }
    }
    if (iw == 0) {
        int sw = GetSystemMetrics(SM_CXSCREEN);
        int sh = GetSystemMetrics(SM_CYSCREEN);
        iw = static_cast<int>(sw * 0.80f);
        ih = static_cast<int>(sh * 0.82f);
        ix = (sw - iw) / 2;
        iy = (sh - ih) / 2;
    }

    m_hwnd = CreateWindowExW(
        WS_EX_APPWINDOW | WS_EX_ACCEPTFILES,
        CLASS_NAME,
        L"Nighthawk PDF Reader",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        ix, iy, iw, ih,
        nullptr, nullptr, hInstance, this
    );

    if (!m_hwnd) {
        LOG_ERROR("CreateWindowExW failed: %lu", GetLastError());
        return false;
    }

    // Enable dark mode title bar (Win10 1903+)
    BOOL useDark = TRUE;
    DwmSetWindowAttribute(m_hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
    UpdateWindowFrame();

    // Inform DWM and Windows to recalculate non-client area
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    // Accept drag & drop
    DragAcceptFiles(m_hwnd, TRUE);

    ShowWindow(m_hwnd, cfg.winMaximized ? SW_MAXIMIZE : SW_SHOWDEFAULT);
    UpdateWindow(m_hwnd);

    StartAnimTimer();

    LOG_INFO("Window created: %p (%dx%d)", m_hwnd, iw, ih);
    return true;
}

void Window::Destroy() noexcept {
    StopAnimTimer();
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    UnregisterClassW(CLASS_NAME, m_hInstance);
}

int Window::RunMessageLoop() noexcept {
    MSG msg = {};
    auto dispatch = [](const MSG& message) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    };

    for (;;) {
        HANDLE frame = m_animTimerRunning ? m_d2d.FrameReadyEvent() : nullptr;
        if (!frame) {
            const BOOL received = GetMessageW(&msg, nullptr, 0, 0);
            if (received <= 0) return received == 0 ? static_cast<int>(msg.wParam) : -1;
            dispatch(msg);
            continue;
        }

        // Apply queued input before drawing, with a bound for sustained input streams.
        for (int i = 0; i < 32 && PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE); ++i) {
            if (msg.message == WM_QUIT) return static_cast<int>(msg.wParam);
            dispatch(msg);
        }
        if (!m_animTimerRunning) continue;

        const DWORD wake = MsgWaitForMultipleObjectsEx(1, &frame, 50, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wake == WAIT_OBJECT_0 || wake == WAIT_TIMEOUT || wake == WAIT_FAILED) {
            m_frameSignaled = true;
            RedrawWindow(m_hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE);
            m_frameSignaled = false;
        }
    }
}

// ── WndProc dispatch ──────────────────────────────────────────────────────────
LRESULT CALLBACK Window::WndProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) noexcept {
    Window* self = nullptr;

    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        self = static_cast<Window*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, 0, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, 0));
    }

    if (self) return self->HandleMessage(hwnd, msg, w, l);
    return DefWindowProcW(hwnd, msg, w, l);
}

LRESULT Window::HandleMessage(HWND hwnd, UINT msg, WPARAM w, LPARAM l) noexcept {
    switch (msg) {
        case WM_CREATE:         return OnCreate();
        case WM_DESTROY:        return OnDestroy();
        case WM_SIZE:
            if (w == SIZE_MINIMIZED) {
                StopAnimTimer();
                return 0;
            }
            if (m_notes.IsAnimating() || m_viewer.IsZoomAnimating() ||
                m_viewer.IsScrollAnimating() || m_sidebar.IsScrollAnimating()) StartAnimTimer();
            return OnSize(LOWORD(l), HIWORD(l));
        case WM_PAINT:          return OnPaint();
        case WM_ENTERSIZEMOVE:  m_inSizeMove = true; return 0;
        case WM_EXITSIZEMOVE:   m_inSizeMove = false; return 0;
        case WM_DPICHANGED:     return OnDpiChanged(HIWORD(w), reinterpret_cast<RECT*>(l));
        case WM_DISPLAYCHANGE:
            if (m_fullscreen && !IsIconic(hwnd)) {
                MONITORINFO monitor = { sizeof(monitor) };
                if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor)) {
                    const RECT& rect = monitor.rcMonitor;
                    SetWindowPos(hwnd, nullptr, rect.left, rect.top,
                                 rect.right - rect.left, rect.bottom - rect.top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
            }
            return DefWindowProcW(hwnd, msg, w, l);
        case WM_NCCALCSIZE:     return OnNcCalcSize(w, l);
        case WM_NCHITTEST:      return OnNcHitTest(l);
        case WM_MOUSEMOVE:      return OnMouseMove(w, l);
        case WM_LBUTTONDOWN:    return OnLButtonDown(w, l);
        case WM_LBUTTONUP:      return OnLButtonUp(w, l);
        case WM_MOUSEWHEEL:     return OnMouseWheel(w, l);
        case WM_SETTINGCHANGE:
            m_wheelSettings.Refresh();
            return DefWindowProcW(hwnd, msg, w, l);
        case WM_MOUSELEAVE:     return OnMouseLeave();
        case WM_KEYDOWN:            return OnKeyDown(w, l);
        case WM_CHAR:
            if (m_commandPalette.IsOpen()) {
                m_commandPalette.OnChar(static_cast<wchar_t>(w));
                return 0;
            }
            // Forward to notes panel for inline editing
            if (m_notesVisible && m_notes.OnChar(static_cast<wchar_t>(w))) {
                return 0;
            }
            if (m_sidebarVisible && m_sidebar.ActiveTab() == SidebarTab::Search) {
                if (m_sidebar.OnChar(static_cast<wchar_t>(w))) return 0;
            }
            return DefWindowProcW(hwnd, msg, w, l);
        case WM_DROPFILES:      return OnDropFiles(reinterpret_cast<HDROP>(w));
        case WM_TIMER:          return OnTimer(w);
        case WM_NIGHTHAWK_TILE_READY:
            if (m_renderCoordinator) {
                m_renderCoordinator->ProcessCompletedTiles(&m_d2d);
            }
            return 0;
        case WM_NIGHTHAWK_THUMBNAIL_READY:
            if (m_renderCoordinator) {
                auto thumbs = m_renderCoordinator->ProcessCompletedThumbnails(&m_d2d);
                for (auto& t : thumbs) {
                    m_sidebar.SetThumbnailBitmap(t.first, std::move(t.second));
                }
            }
            return 0;
        case WM_NIGHTHAWK_SEARCH_READY:
            if (m_renderCoordinator) {
                auto matches = m_renderCoordinator->TakeSearchResults();
                std::vector<SearchResultItem> res;
                res.reserve(matches.size());
                for (const auto& m : matches) {
                    res.push_back({ m.pageIndex, m.snippet, m.rectPt });
                }
                m_viewer.SetSearchHighlights(matches, -1);
                m_sidebar.SetSearchResults(std::move(res));
                InvalidateRect(m_hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_ACTIVATE:
            m_isActive = (LOWORD(w) != WA_INACTIVE);
            if (m_hwnd) InvalidateRect(m_hwnd, nullptr, FALSE);
            return 0;
        case WM_ERASEBKGND:     return 1; // We paint everything
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_SYSCOMMAND:
            // Allow system menu (Alt+Space) for accessibility
            return DefWindowProcW(hwnd, msg, w, l);
        default:
            return DefWindowProcW(hwnd, msg, w, l);
    }
}

// ── Window message handlers ───────────────────────────────────────────────────
LRESULT Window::OnCreate() noexcept {
    HRESULT hr = m_d2d.Init(m_hwnd);
    if (FAILED(hr)) {
        LOG_ERROR("D2DContext::Init failed: 0x%08X", hr);
        return -1;
    }

    // Init panels
    m_titleBar.Init(&m_d2d, m_hwnd);
    m_toolbar.Init(&m_d2d, m_hwnd);
    m_sidebar.Init(&m_d2d, m_hwnd);
    m_viewer.Init(&m_d2d, m_hwnd);
    m_notes.Init(&m_d2d, m_hwnd);
    m_statusBar.Init(&m_d2d, m_hwnd);
    m_modePicker.Init(&m_d2d, m_hwnd);

    // Init backend pipeline
    const AppSettings& cfg = m_settings.Settings();
    // Zero uses the pool's automatic worker count.
    const size_t renderThreads = cfg.renderThreads > 0
        ? static_cast<size_t>(cfg.renderThreads)
        : 0;
    m_threadPool = std::make_unique<ThreadPool>(renderThreads);
    m_textureCache = std::make_unique<TextureCache>(cfg.gpuCacheMB, cfg.sysCacheMB);
    m_renderCoordinator = std::make_unique<RenderCoordinator>(m_hwnd, m_threadPool.get(), m_textureCache.get());
    m_viewer.SetCoordinator(m_renderCoordinator.get());
    m_sidebar.SetCoordinator(m_renderCoordinator.get());
    m_wheelSettings.Refresh();
    m_viewer.SetTextureCache(m_textureCache.get());

    // Sidebar callbacks
    m_sidebar.onPageJump = [this](int page) {
        m_viewer.ScrollToPage(page);
    };
    m_sidebar.onSearchHitJump = [this](int index, int /*page*/, D2D1_RECT_F /*rectPt*/) {
        m_viewer.ScrollToMatch(index);
    };
    m_sidebar.onSearch = [this](const std::wstring& query) {
        if (m_renderCoordinator) m_renderCoordinator->SearchAsync(query);
    };
    m_sidebar.onBookmarksChanged = [this] {
        SaveNotesForDocument(m_currentDocPath);
    };

    // Notes callbacks
    m_notes.onNewNote = [this] {
        SetNotesVisible(true);
        std::wstring text = m_viewer.HasSelection() ? m_viewer.SelectedText() : (L"Note on page " + std::to_wstring(m_viewer.CurrentPage() + 1));
        m_notes.AddNote(m_viewer.CurrentPage(), text);
        m_viewer.SetNotes(m_notes.GetNotes());
        SaveNotesForDocument(m_currentDocPath);
        InvalidateRect(m_hwnd, nullptr, FALSE);
    };
    m_notes.onDeleteNote = [this](uint64_t /*id*/) {
        m_viewer.SetNotes(m_notes.GetNotes());
        SaveNotesForDocument(m_currentDocPath);
        InvalidateRect(m_hwnd, nullptr, FALSE);
    };
    m_notes.onNotesChanged = [this] {
        m_viewer.SetNotes(m_notes.GetNotes());
        SaveNotesForDocument(m_currentDocPath);
        InvalidateRect(m_hwnd, nullptr, FALSE);
    };
    m_notes.onPageJump = [this](int page) {
        m_viewer.ScrollToPage(page);
    };
    m_notes.onExportNotes = [this] {
        // Extract document filename for export dialog
        std::wstring docName = m_currentDocPath;
        auto lastSlash = docName.find_last_of(L"\\/");
        if (lastSlash != std::wstring::npos) docName = docName.substr(lastSlash + 1);
        m_notes.ExportNotesToTxt(m_hwnd, docName);
    };

    // Viewer callbacks
    m_viewer.onExternalLink = [](const std::wstring& uri) {
        ShellExecuteW(nullptr, L"open", uri.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    m_viewer.onInternalLink = [this](int page) {
        m_viewer.ScrollToPage(page);
    };
    m_viewer.onNoteClicked = [this](int page) {
        m_notes.SetCurrentPage(page);
        SetNotesVisible(true);
    };

    // Toolbar callbacks
    m_toolbar.onOpenFile = [this] {
        std::wstring path = ShowOpenFileDialog();
        if (!path.empty()) OpenFile(path);
    };
    m_toolbar.onZoom = [this](float factor) {
        if (factor < 0.0f) m_viewer.FitWidth(m_viewerRect);
        else ZoomBy(factor);
    };
    m_toolbar.onModePickerToggle = [this](D2D1_RECT_F anchorRect) {
        if (m_modePicker.IsVisible()) {
            m_modePicker.Hide();
        } else {
            m_modePicker.Show(anchorRect, m_d2d.Metrics().dpr);
        }
        InvalidateRect(m_hwnd, nullptr, FALSE);
    };

    m_modePicker.onModeSelected = [this](ReadingMode mode) {
        if (m_toolbarState.readingMode != mode) m_sidebar.ClearThumbnailBitmaps();
        Theme::ActiveProfile = Profiles::GetProfile(mode);
        m_toolbarState.readingMode = mode;
        if (m_renderCoordinator) {
            m_renderCoordinator->SetReadingMode(mode);
        }
        m_viewer.SetReadingMode(mode);
        m_statusState.filterName = Theme::ActiveProfile->name;
        m_modePicker.Hide();
        InvalidateRect(m_hwnd, nullptr, FALSE);
    };
    m_toolbar.onToggleSidebar = [this] {
        SetSidebarVisible(!m_sidebarVisible);
    };
    m_toolbar.onToggleNotes = [this] {
        SetNotesVisible(!m_notesVisible);
    };
    m_toolbar.onSettings = [this] {
        ShowSettingsDialog();
    };

    // Viewer callbacks
    m_viewer.onPageChanged = [this](int page) {
        m_toolbarState.currentPage = page;
        m_statusState.currentPage  = page;
        m_sidebar.SetCurrentPage(page);
        m_notes.SetCurrentPage(page);
        InvalidateRect(m_hwnd, nullptr, FALSE);
    };
    m_viewer.onZoomChanged = [this](float zoom) {
        m_toolbarState.zoomLevel = zoom;
        m_statusState.zoomLevel  = zoom;
    };

    // Command palette init & registration
    m_commandPalette.Init(&m_d2d, m_hwnd);
    m_commandPalette.RegisterCommand({ L"render_resolution", L"PDF Render Resolution...", L"", L"\uE713", [this] {
        ShowSettingsDialog();
    }});
    m_commandPalette.RegisterCommand({ L"open", L"Open Document...", L"Ctrl+O", L"\uE8E5", [this] {
        std::wstring path = ShowOpenFileDialog();
        if (!path.empty()) OpenFile(path);
    }});
    m_commandPalette.RegisterCommand({ L"dark_mode", L"Toggle Dark Mode", L"Ctrl+D", L"\uE793", [this] {
        auto next = static_cast<ReadingMode>((static_cast<int>(m_toolbarState.readingMode) + 1) % static_cast<int>(ReadingMode::COUNT));
        m_sidebar.ClearThumbnailBitmaps();
        Theme::ActiveProfile = Profiles::GetProfile(next);
        m_toolbarState.readingMode = next;
        if (m_renderCoordinator) { m_renderCoordinator->SetReadingMode(next); }
        m_viewer.SetReadingMode(next);
        m_statusState.filterName = Theme::ActiveProfile->name;
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }});
    m_commandPalette.RegisterCommand({ L"fit_width", L"Fit to Width", L"Ctrl+0", L"\uE9E9", [this] {
        m_viewer.FitWidth(m_viewerRect);
        m_toolbarState.zoomLevel = m_viewer.ZoomLevel();
    }});
    m_commandPalette.RegisterCommand({ L"zoom_in", L"Zoom In", L"Ctrl++", L"\uE1A3", [this] {
        ZoomBy(1.25f);
    }});
    m_commandPalette.RegisterCommand({ L"zoom_out", L"Zoom Out", L"Ctrl+-", L"\uE1D6", [this] {
        ZoomBy(0.80f);
    }});
    m_commandPalette.RegisterCommand({ L"sidebar", L"Toggle Sidebar", L"Ctrl+B", L"\uE70B", [this] {
        SetSidebarVisible(!m_sidebarVisible);
    }});
    m_commandPalette.RegisterCommand({ L"notes", L"Toggle Notes Panel", L"Ctrl+Shift+N", L"\uE70D", [this] {
        SetNotesVisible(!m_notesVisible);
    }});
    m_commandPalette.RegisterCommand({ L"find", L"Find in Document", L"Ctrl+F", L"\uE721", [this] {
        m_sidebar.FocusSearch();
        SetSidebarVisible(true);
    }});
    m_commandPalette.RegisterCommand({ L"bookmark", L"Toggle Bookmark on Page", L"Ctrl+Shift+B", L"\uE734", [this] {
        m_sidebar.ToggleBookmark(m_viewer.CurrentPage());
    }});
    m_commandPalette.RegisterCommand({ L"save", L"Save Notes & Bookmarks", L"Ctrl+S", L"\uE74E", [this] {
        SaveNotesForDocument(m_currentDocPath);
    }});
    m_commandPalette.RegisterCommand({ L"export_notes", L"Export Notes to Text File", L"Ctrl+Shift+E", L"\uE74B", [this] {
        if (m_notes.onExportNotes) m_notes.onExportNotes();
    }});
    m_commandPalette.RegisterCommand({ L"next_page", L"Next Page", L"PgDn", L"\uE76C", [this] { m_viewer.NextPage(); }});
    m_commandPalette.RegisterCommand({ L"prev_page", L"Previous Page", L"PgUp", L"\uE76B", [this] { m_viewer.PrevPage(); }});
    m_commandPalette.RegisterCommand({ L"fullscreen", L"Toggle Fullscreen", L"F11", L"\uE740", [this] { SetFullscreen(!m_fullscreen); }});

    RefreshRecentCommands();

    m_lastFrameTime = QPCNow();

    ApplySettings();

    LOG_INFO("Window::OnCreate complete");
    return 0;
}

LRESULT Window::OnDestroy() noexcept {
    if (!m_currentDocPath.empty()) {
        SaveNotesForDocument(m_currentDocPath);
    }
    SaveSettings();
    m_modePicker.Release();
    PostQuitMessage(0);
    return 0;
}

LRESULT Window::OnSize(UINT w, UINT h) noexcept {
    if (w == 0 || h == 0) return 0;
    if (!m_d2d.IsValid()) return 0;

    const auto& metrics = m_d2d.Metrics();
    if (w != metrics.physicalW || h != metrics.physicalH)
        m_d2d.OnResize(w, h);

    float dpr = m_d2d.Metrics().dpr;
    float pw  = static_cast<float>(w);
    float ph  = static_cast<float>(h);

    m_titleBar.OnResize(pw, dpr);
    m_toolbar.OnResize(pw, dpr);
    m_sidebar.OnResize(ph, dpr);
    m_notes.OnResize(ph, dpr);
    m_statusBar.OnResize(pw, dpr);

    ComputeLayout();

    InvalidateRect(m_hwnd, nullptr, FALSE);
    return 0;
}

void Window::SetSidebarVisible(bool visible) noexcept {
    m_sidebarVisible = visible;
    m_toolbarState.sidebarVisible = visible;
    ComputeLayout();
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Window::SetNotesVisible(bool visible) noexcept {
    if (m_notesVisible == visible) return;
    m_notesVisible = visible;
    m_toolbarState.notesVisible = visible;
    m_notes.SetVisible(visible);
    if (m_notes.IsAnimating()) {
        StartAnimTimer();
        if (!m_animTimerRunning && !IsIconic(m_hwnd))
            m_notes.Update(Theme::ANIM_PANEL_SLIDE);
    }
    ComputeLayout();
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void Window::ComputeLayout() noexcept {
    float dpr = m_d2d.Metrics().dpr;
    float pw  = static_cast<float>(m_d2d.Metrics().physicalW);
    float ph  = static_cast<float>(m_d2d.Metrics().physicalH);

    // Auto-size sidebar based on available window width and DPR:
    // 20% of logical width, clamped comfortably between 280.0f and 380.0f DIP
    float logicalW = (dpr > 0.0f) ? (pw / dpr) : pw;
    float baseSidebarDip = std::clamp(logicalW * 0.20f, 280.0f, 380.0f);
    float sideW   = m_sidebarVisible ? std::min(baseSidebarDip * dpr, pw * 0.35f) : 0.0f;
    float titleH  = m_fullscreen ? 0.0f : Theme::TITLEBAR_H  * dpr;
    float toolH   = m_showToolbar    ? Theme::TOOLBAR_H   * dpr : 0.0f;
    float statusH = m_showStatusBar ? Theme::STATUSBAR_H * dpr : 0.0f;
    const float expandedNotesW = Theme::NOTES_W * dpr;
    const float notesW = std::min(expandedNotesW, pw * 0.35f);
    const float notesSlide = m_notes.CurrentWidthPx() / expandedNotesW;
    // Slide the panel over the PDF. Refit once when it docks or starts to close.
    const float dockedNotesW = m_notesVisible && !m_notes.IsAnimating() ? notesW : 0.0f;

    float contentTop    = titleH + (m_fullscreen ? 0.0f : toolH);
    float contentBottom = std::max(contentTop, ph - (m_fullscreen ? 0.0f : statusH));

    m_titleRect   = { 0.0f, 0.0f, pw, titleH };

    if (m_fullscreen) {
        // In fullscreen, toolbar and statusbar act as overlays
        m_toolbarRect = { 0.0f, 0.0f, pw, toolH };
        m_statusRect  = { 0.0f, ph - statusH, pw, ph };
    } else {
        m_toolbarRect = { 0.0f, titleH, pw, titleH + toolH };
        m_statusRect  = { 0.0f, contentBottom, pw, ph };
    }

    m_sidebarRect = { 0.0f, contentTop, sideW, contentBottom };
    m_viewerRect  = { sideW, contentTop, pw - dockedNotesW, contentBottom };
    const float notesLeft = pw - notesW * notesSlide;
    m_notesRect = { notesLeft, contentTop, notesLeft + notesW, contentBottom };
    m_viewer.OnResize(m_viewerRect, dpr);
}

LRESULT Window::OnPaint() noexcept {
    PAINTSTRUCT ps;
    BeginPaint(m_hwnd, &ps);

    if (!m_d2d.IsValid() || IsIconic(m_hwnd)) {
        EndPaint(m_hwnd, &ps);
        return 0;
    }

    if (HANDLE frame = m_d2d.FrameReadyEvent(); frame && !m_frameSignaled) {
        if (m_animTimerRunning && !m_inSizeMove) {
            EndPaint(m_hwnd, &ps);
            return 0;
        }
        WaitForSingleObject(frame, 16);
    }

    uint64_t now = QPCNow();
    float dt = static_cast<float>(QPCToMs(now - m_lastFrameTime)) / 1000.0f;
    dt = std::clamp(dt, 0.001f, 0.05f);
    m_lastFrameTime = now;
    m_fps.OnFrame();

    // Update animations
    OnAnimationFrame(dt);

    m_d2d.BeginFrame();
    Paint();
    m_d2d.EndFrame();

    EndPaint(m_hwnd, &ps);
    return 0;
}

void Window::Paint() noexcept {
    ID2D1DeviceContext* ctx = m_d2d.Ctx();
    float pw = static_cast<float>(m_d2d.Metrics().physicalW);
    float ph = static_cast<float>(m_d2d.Metrics().physicalH);

    // ── Viewer (largest area — paint first) ───────────────────────────────────
    m_viewer.Paint(ctx);

    // ── Sidebar ───────────────────────────────────────────────────────────────
    if (m_sidebarVisible) {
        m_sidebar.Paint(ctx, m_sidebarRect);
    } else if (m_renderCoordinator) {
        m_renderCoordinator->SetThumbnailRange(0, 0);
    }

    // ── Notes panel ───────────────────────────────────────────────────────────
    if (m_notesRect.left < pw - 0.5f) {
        m_notes.Paint(ctx, m_notesRect);
    }

    // ── Toolbar ───────────────────────────────────────────────────────────────
    if (m_showToolbar && (!m_fullscreen || m_fullscreenChromeVisible)) {
        m_toolbar.Paint(ctx, m_toolbarRect.top, m_isActive, m_toolbarState);
    }

    // ── Status bar ────────────────────────────────────────────────────────────
    if (m_showStatusBar && (!m_fullscreen || m_fullscreenChromeVisible)) {
        m_statusState.fps      = m_fps.AverageFPS();
        m_statusState.renderMs = QPCToMs(QPCNow() - m_lastFrameTime);
        m_statusState.noteCount = static_cast<int>(m_notes.GetNotes().size());
        m_statusBar.Paint(ctx, m_statusRect.top, m_statusState);
    }

    // ── Title bar (paint above panels) ──────────────────────────────────────
    if (!m_fullscreen) {
        m_titleBar.Paint(ctx, pw, m_isActive, IsZoomed(m_hwnd));
    }

    // ── Command palette modal overlay (paint on top of everything) ───────────
    if (m_commandPalette.IsOpen()) {
        m_commandPalette.Paint(ctx, pw, ph);
    }

    // ── Mode Picker ──────────────────────────────────────────────────────────
    if (m_modePicker.IsVisible()) {
        m_modePicker.Paint(ctx);
    }
}

void Window::OnAnimationFrame(float dt) noexcept {
    m_notes.Update(dt);
    ComputeLayout();
    m_viewer.AdvanceZoom(dt);
    m_viewer.AdvanceScroll(dt);
    m_sidebar.AdvanceScroll(dt);
    if (!m_notes.IsAnimating() && !m_viewer.IsZoomAnimating() &&
        !m_viewer.IsScrollAnimating() && !m_sidebar.IsScrollAnimating()) {
        StopAnimTimer();
    }
}

// ── DPI change ────────────────────────────────────────────────────────────────
LRESULT Window::OnDpiChanged(UINT dpi, const RECT* suggested) noexcept {
    if (!suggested) return 0;

    RECT bounds = *suggested;
    if (m_fullscreen) {
        MONITORINFO monitor = { sizeof(monitor) };
        if (GetMonitorInfoW(MonitorFromRect(suggested, MONITOR_DEFAULTTONEAREST), &monitor))
            bounds = monitor.rcMonitor;
    }
    UINT w = bounds.right - bounds.left;
    UINT h = bounds.bottom - bounds.top;

    m_d2d.OnDpiChanged(dpi, dpi, w, h);

    // Refresh UI text formats for new DPI
    m_titleBar.Init(&m_d2d, m_hwnd);
    m_toolbar.Init(&m_d2d, m_hwnd);
    m_sidebar.Init(&m_d2d, m_hwnd);
    m_notes.Init(&m_d2d, m_hwnd);
    m_statusBar.Init(&m_d2d, m_hwnd);
    m_viewer.Init(&m_d2d, m_hwnd);
    m_commandPalette.Init(&m_d2d, m_hwnd);
    m_modePicker.Init(&m_d2d, m_hwnd);

    SetWindowPos(m_hwnd, nullptr,
                 bounds.left, bounds.top, w, h,
                 SWP_NOZORDER | SWP_NOACTIVATE);

    InvalidateRect(m_hwnd, nullptr, FALSE);
    return 0;
}

// ── Non-client area ───────────────────────────────────────────────────────────
LRESULT Window::OnNcCalcSize(WPARAM w, LPARAM l) noexcept {
    if (m_fullscreen) return 0;
    return m_titleBar.OnNcCalcSize(m_hwnd, w, l);
}

LRESULT Window::OnNcHitTest(LPARAM l) noexcept {
    if (m_fullscreen) return HTCLIENT;
    return m_titleBar.HitTest(m_hwnd, l, IsZoomed(m_hwnd) != 0);
}

// ── Mouse tracking ────────────────────────────────────────────────────────────
static void TrackMouseLeave(HWND hwnd) noexcept {
    TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
    TrackMouseEvent(&tme);
}

static std::wstring ReadClipboardText(HWND hwnd) noexcept {
    std::wstring out;
    if (!OpenClipboard(hwnd)) return out;

    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        if (const wchar_t* raw = static_cast<const wchar_t*>(GlobalLock(h))) {
            if (raw[0] != L'\0') out.assign(raw, wcslen(raw));
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

LRESULT Window::OnMouseMove(WPARAM /*w*/, LPARAM l) noexcept {
    if (!m_mouseTracking) {
        TrackMouseLeave(m_hwnd);
        m_mouseTracking = true;
    }

    POINT pt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    POINT screenPt = pt;
    ClientToScreen(m_hwnd, &screenPt);

    if (m_fullscreen && m_d2d.IsValid()) {
        float fptY = static_cast<float>(pt.y);
        float dpr = m_d2d.Metrics().dpr;
        bool nearTop    = m_showToolbar &&
                          (fptY <= Theme::TOOLBAR_H * dpr);
        bool nearBottom = m_showStatusBar &&
                          (fptY >= static_cast<float>(m_d2d.Metrics().physicalH) - Theme::STATUSBAR_H * dpr);
        bool chromeShouldBeVisible = nearTop || nearBottom || m_modePicker.IsVisible();
        if (chromeShouldBeVisible != m_fullscreenChromeVisible) {
            m_fullscreenChromeVisible = chromeShouldBeVisible;
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
    }

    if (m_modePicker.IsVisible() && m_modePicker.Contains(pt)) {
        if (m_modePicker.OnMouseMove(pt)) return 0;
    }

    if (!m_fullscreen) m_titleBar.OnMouseMove(m_hwnd, screenPt);
    if (m_showToolbar) {
        m_toolbar.OnMouseMove(pt, m_toolbarState);
    }
    if (m_sidebarVisible) {
        m_sidebar.OnMouseMove(pt, m_sidebarRect);
    }
    if (m_notesVisible) {
        m_notes.OnMouseMove(pt, m_notesRect);
    }
    m_viewer.OnMouseMove(m_hwnd, pt);

    return 0;
}

LRESULT Window::OnLButtonDown(WPARAM /*w*/, LPARAM l) noexcept {
    POINT pt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };

    if (m_commandPalette.IsOpen()) {
        if (m_commandPalette.OnLButtonDown(pt)) {
            InvalidateRect(m_hwnd, nullptr, FALSE);
            UpdateWindow(m_hwnd);
            return 0;
        }
    }

    if (m_modePicker.IsVisible()) {
        if (m_modePicker.Contains(pt)) {
            if (m_modePicker.OnLButtonDown(pt)) return 0;
        } else {
            m_modePicker.Hide();
            InvalidateRect(m_hwnd, nullptr, FALSE);
            return 0;
        }
    }

    POINT screenPt = pt;
    ClientToScreen(m_hwnd, &screenPt);

    // Title bar buttons
    if (!m_fullscreen && m_titleBar.OnLButtonDown(m_hwnd, screenPt)) {
        InvalidateRect(m_hwnd, nullptr, FALSE);
        UpdateWindow(m_hwnd);
        return 0;
    }

    D2D1_POINT_2F fpt = { static_cast<float>(pt.x), static_cast<float>(pt.y) };

    // Toolbar
    if ((!m_fullscreen || m_fullscreenChromeVisible) && Math::RectContains(m_toolbarRect, fpt)) {
        if (m_showToolbar && m_toolbar.OnLButtonDown(pt, m_toolbarState)) {
            InvalidateRect(m_hwnd, nullptr, FALSE);
            UpdateWindow(m_hwnd);
            return 0;
        }
    }

    // Sidebar tabs & items
    if (m_sidebarVisible && Math::RectContains(m_sidebarRect, fpt)) {
        if (m_sidebar.OnLButtonDown(pt, m_sidebarRect)) {
            InvalidateRect(m_hwnd, nullptr, FALSE);
            UpdateWindow(m_hwnd);
            return 0;
        }
    }

    // Notes Panel
    if (Math::RectContains(m_notesRect, fpt)) {
        if (m_notesVisible && m_notes.OnLButtonDown(pt, m_notesRect)) {
            InvalidateRect(m_hwnd, nullptr, FALSE);
            UpdateWindow(m_hwnd);
        }
        return 0;
    }

    // Viewer
    if (Math::RectContains(m_viewerRect, fpt)) {
        m_viewer.OnLButtonDown(m_hwnd, pt);
    }
    return 0;
}

LRESULT Window::OnLButtonUp(WPARAM /*w*/, LPARAM l) noexcept {
    POINT pt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    POINT screenPt = pt;
    ClientToScreen(m_hwnd, &screenPt);

    if (!m_fullscreen) m_titleBar.OnLButtonUp(m_hwnd, screenPt);

    if (!m_fullscreen || m_fullscreenChromeVisible) {
        if (m_toolbar.OnLButtonUp(pt, m_toolbarState)) {
            InvalidateRect(m_hwnd, nullptr, FALSE);
            UpdateWindow(m_hwnd);
        }
    }

    m_viewer.OnLButtonUp(m_hwnd, pt);
    return 0;
}

LRESULT Window::OnMouseWheel(WPARAM w, LPARAM l) noexcept {
    int delta = GET_WHEEL_DELTA_WPARAM(w);
    UINT flags = GET_KEYSTATE_WPARAM(w);

    POINT screenPt = { GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    POINT clientPt = screenPt;
    ScreenToClient(m_hwnd, &clientPt);

    // Sidebar & Notes scroll in physical device pixels
    D2D1_POINT_2F px = { static_cast<float>(clientPt.x),
                         static_cast<float>(clientPt.y) };

    if (m_modePicker.IsVisible() && m_modePicker.Contains(clientPt)) {
        if (m_modePicker.OnMouseWheel(delta)) return 0;
    }
    if (m_sidebarVisible && Math::RectContains(m_sidebarRect, px)) {
        m_sidebar.OnScroll(delta, m_wheelSettings);
        if (m_sidebar.IsScrollAnimating()) {
            StartAnimTimer();
            if (!m_animTimerRunning) m_sidebar.AdvanceScroll(1.0f);
        }
        return 0;
    }
    if (Math::RectContains(m_notesRect, px)) {
        if (m_notesVisible) m_notes.OnScroll(static_cast<float>(delta) / WHEEL_DELTA);
        return 0;
    }

    m_viewer.OnMouseWheel(clientPt, delta, flags, m_wheelSettings);
    if (m_viewer.IsScrollAnimating() || m_viewer.IsZoomAnimating()) {
        StartAnimTimer();
        if (!m_animTimerRunning) {
            m_viewer.AdvanceZoom(1.0f);
            m_viewer.AdvanceScroll(1.0f);
        }
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
    m_toolbarState.zoomLevel = m_viewer.ZoomLevel();
    m_statusState.zoomLevel  = m_viewer.ZoomLevel();
    return 0;
}

LRESULT Window::OnMouseLeave() noexcept {
    m_mouseTracking = false;
    m_titleBar.OnMouseLeave();
    m_toolbar.OnMouseLeave();
    m_sidebar.OnMouseLeave();
    m_notes.OnMouseLeave();
    return 0;
}

LRESULT Window::OnKeyDown(WPARAM key, LPARAM flags) noexcept {
    if (key == VK_F11) {
        if ((flags & (1LL << 30)) == 0) SetFullscreen(!m_fullscreen);
        return 0;
    }
    bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT)   & 0x8000) != 0;

    if (m_commandPalette.IsOpen()) {
        if (m_commandPalette.OnKeyDown(key)) return 0;
    }

    if (m_modePicker.IsVisible()) {
        if (m_modePicker.OnKeyDown(key)) return 0;
    }

    if (m_sidebarVisible && m_sidebar.ActiveTab() == SidebarTab::Search) {
        if (m_sidebar.OnKeyDown(key)) return 0;
    }

    // Forward to notes panel for inline editing navigation
    if (m_notesVisible && m_notes.OnKeyDown(key)) {
        return 0;
    }

    if (ctrl) {
        switch (key) {
            case 'C':
                if (m_viewer.HasSelection()) {
                    m_viewer.CopySelectionToClipboard();
                    return 0;
                }
                break;
            case 'V':
            {
                std::wstring text = ReadClipboardText(m_hwnd);
                if (!text.empty()) {
                    if (m_notesVisible && m_notes.OnPaste(text)) return 0;
                    if (m_sidebarVisible && m_sidebar.OnPaste(text)) return 0;
                }
                break;
            }
            case 'F':
                m_sidebar.FocusSearch();
                SetSidebarVisible(true);
                return 0;
            case 'S':
                SaveNotesForDocument(m_currentDocPath);
                return 0;
            case 'N':
                if (shift) {
                    if (m_notes.onNewNote) m_notes.onNewNote();
                    return 0;
                }
                break;
            case 'E':
                if (shift) {
                    // Ctrl+Shift+E: Export notes to .txt
                    if (m_notes.onExportNotes) m_notes.onExportNotes();
                    return 0;
                }
                break;
            case 'K':
                m_commandPalette.SetOpen(!m_commandPalette.IsOpen());
                return 0;
            case 'B':
                if (shift) {
                    m_sidebar.ToggleBookmark(m_viewer.CurrentPage());
                    return 0;
                }
                SetSidebarVisible(!m_sidebarVisible);
                return 0;
            case 'O':
            {
                std::wstring path = ShowOpenFileDialog();
                if (!path.empty()) OpenFile(path);
                return 0;
            }
            case 'D':
            {
                auto next = static_cast<ReadingMode>((static_cast<int>(m_toolbarState.readingMode) + 1) % static_cast<int>(ReadingMode::COUNT));
                m_sidebar.ClearThumbnailBitmaps();
                Theme::ActiveProfile = Profiles::GetProfile(next);
                m_toolbarState.readingMode = next;
                if (m_renderCoordinator) {
                    m_renderCoordinator->SetReadingMode(next);
                }
                m_viewer.SetReadingMode(next);
                m_statusState.filterName = Theme::ActiveProfile->name;
                InvalidateRect(m_hwnd, nullptr, FALSE);
                return 0;
            }
            case VK_OEM_PLUS:  // Ctrl++
            case VK_ADD:
                ZoomBy(1.25f);
                return 0;
            case VK_OEM_MINUS: // Ctrl+-
            case VK_SUBTRACT:
                ZoomBy(0.80f);
                return 0;
            case '0':
                m_viewer.FitWidth(m_viewerRect);
                m_toolbarState.zoomLevel = m_viewer.ZoomLevel();
                return 0;
        }
    }

    switch (key) {
        case VK_F3:
            if (m_viewer.MatchCount() > 0) {
                int cur = m_viewer.ActiveMatchIndex();
                int next = shift ? (cur <= 0 ? m_viewer.MatchCount() - 1 : cur - 1)
                                 : ((cur + 1) % m_viewer.MatchCount());
                m_viewer.ScrollToMatch(next);
            }
            return 0;
        case VK_UP:
            m_viewer.ScrollBy(0, -80.0f * m_d2d.Metrics().dpr);
            return 0;
        case VK_DOWN:
            m_viewer.ScrollBy(0, 80.0f * m_d2d.Metrics().dpr);
            return 0;
        case VK_LEFT:
            m_viewer.ScrollBy(-80.0f * m_d2d.Metrics().dpr, 0);
            return 0;
        case VK_RIGHT:
            m_viewer.ScrollBy(80.0f * m_d2d.Metrics().dpr, 0);
            return 0;
        case VK_HOME:
            m_viewer.ScrollToPage(0);
            return 0;
        case VK_END:
            m_viewer.ScrollToPage(m_toolbarState.totalPages - 1);
            return 0;
        case VK_ESCAPE:
            if (m_commandPalette.IsOpen()) {
                m_commandPalette.SetOpen(false);
                return 0;
            }
            if (m_fullscreen) {
                SetFullscreen(false);
                return 0;
            }
            if (m_notesVisible) {
                SetNotesVisible(false);
                return 0;
            }
            if (m_viewer.HasSelection()) {
                m_viewer.ClearSelection();
                return 0;
            }
            if (m_viewer.MatchCount() > 0) {
                m_viewer.ClearSearchHighlights();
                return 0;
            }
            break;
        case VK_NEXT:  // Page Down
        case VK_SPACE:
            if (!shift) m_viewer.NextPage(); return 0;
        case VK_PRIOR: // Page Up
            m_viewer.PrevPage(); return 0;
    }

    if (shift && key == VK_SPACE) { m_viewer.PrevPage(); return 0; }

    return DefWindowProcW(m_hwnd, WM_KEYDOWN, key, 0);
}

LRESULT Window::OnDropFiles(HDROP hdrop) noexcept {
    wchar_t buf[MAX_PATH] = {};
    if (DragQueryFileW(hdrop, 0, buf, MAX_PATH) > 0) {
        OpenFile(buf);
    }
    DragFinish(hdrop);
    return 0;
}

LRESULT Window::OnTimer(UINT_PTR id) noexcept {
    if (id == ANIM_TIMER_ID && m_animTimerRunning) {
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
    return 0;
}

// ── File dialog ───────────────────────────────────────────────────────────────
std::wstring Window::ShowOpenFileDialog() noexcept {
    wchar_t buf[MAX_PATH] = {};

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = m_hwnd;
    ofn.lpstrFilter = L"PDF Files\0*.pdf\0All Files\0*.*\0";
    ofn.lpstrFile   = buf;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = L"pdf";

    if (GetOpenFileNameW(&ofn)) {
        return buf;
    }
    return {};
}

// ── Open file ─────────────────────────────────────────────────────────────────
void Window::OpenFile(const std::wstring& path) noexcept {
    LOG_INFO("Opening file: %ls", path.c_str());

    const AppSettings& openCfg = m_settings.Settings();

    if (!m_currentDocPath.empty() && m_currentDocPath != path) {
        SaveNotesForDocument(m_currentDocPath);
    }

    // Update window title
    wchar_t fname[MAX_PATH] = {};
    wcscpy_s(fname, PathFindFileNameW(path.c_str()));
    wchar_t title[MAX_PATH + 16];
    swprintf_s(title, L"%s — Nighthawk PDF Reader", fname);
    SetWindowTextW(m_hwnd, title);

    auto previousDoc  = m_document;
    auto previousPath = m_currentDocPath;

    m_document = std::make_shared<Document>();
    bool opened = m_document->Open(path);

    int totalPages = 10;
    if (opened) {
        m_currentDocPath = path;

        // Update recent-files list (most recent first, deduped, capped)
        {
            AppSettings& s = m_settings.Settings();
            s.recentFiles.erase(std::remove_if(s.recentFiles.begin(), s.recentFiles.end(),
                                [&](const std::wstring& p) { return _wcsicmp(p.c_str(), path.c_str()) == 0; }),
                                s.recentFiles.end());
            s.recentFiles.insert(s.recentFiles.begin(), path);
            size_t cap = s.maxRecentFiles > 0 ? static_cast<size_t>(s.maxRecentFiles) : 20;
            if (s.recentFiles.size() > cap) s.recentFiles.resize(cap);
            RefreshRecentCommands();
        }

        if (m_renderCoordinator) {
            m_renderCoordinator->SetDocument(m_document);
        }
        m_viewer.SetDocument(m_document);

        totalPages = m_document->PageCount();
        auto pageSizes = m_document->GetAllPageSizes();
        m_viewer.SetPageSizes(pageSizes);
        m_sidebar.SetThumbnails(pageSizes);

        if (!openCfg.fitWidthOnOpen) {
            m_viewer.SetAutoFitWidth(false);
            m_viewer.ZoomTo(openCfg.defaultZoom);
            m_toolbarState.zoomLevel = m_viewer.ZoomLevel();
        }

        // Populate outline
        auto outline = m_document->GetOutline();
        std::vector<OutlineNode> nodes;
        std::function<void(const std::vector<OutlineItem>&, int)> flatten;
        flatten = [&](const std::vector<OutlineItem>& items, int depth) {
            for (const auto& it : items) {
                OutlineNode n;
                n.label = it.title;
                n.page  = it.pageIndex;
                n.depth = depth;
                nodes.push_back(n);
                if (!it.children.empty()) flatten(it.children, depth + 1);
            }
        };
        flatten(outline, 0);
        m_sidebar.SetOutline(std::move(nodes));
    } else {
        LOG_WARN("Failed to open document: %ls", path.c_str());
        // Restore the previously open document (if any) — it is still on screen.
        m_document = previousDoc;
        m_currentDocPath = previousPath;
        if (!previousPath.empty()) {
            wchar_t prevName[MAX_PATH] = {};
            wcscpy_s(prevName, PathFindFileNameW(previousPath.c_str()));
            swprintf_s(title, L"%s — Nighthawk PDF Reader", prevName);
            SetWindowTextW(m_hwnd, title);
        }
        MessageBoxW(m_hwnd,
            L"Could not open the selected PDF file.\nPlease ensure it is a valid, uncorrupted PDF document.",
            L"Nighthawk PDF Reader — Cannot Open Document",
            MB_ICONWARNING | MB_OK);
        return;
    }

    // Update toolbar/status state
    m_toolbarState.hasDocument  = true;
    m_toolbarState.totalPages   = totalPages;
    m_toolbarState.currentPage  = 0;
    m_toolbarState.zoomLevel    = 1.0f;

    m_statusState.currentPage   = 0;
    m_statusState.totalPages    = totalPages;
    m_statusState.zoomLevel     = 1.0f;

    WIN32_FILE_ATTRIBUTE_DATA fad = {};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
        LARGE_INTEGER size;
        size.HighPart = fad.nFileSizeHigh;
        size.LowPart = fad.nFileSizeLow;
        m_statusState.fileSizeBytes = size.QuadPart;
    } else {
        m_statusState.fileSizeBytes = 1024 * 1024 * 5;
    }

    // Load persistent notes
    LoadNotesForDocument(path);

    if (openCfg.fitWidthOnOpen) {
        m_viewer.FitWidth(m_viewerRect);
    }
    m_toolbarState.zoomLevel = m_viewer.ZoomLevel();

    InvalidateRect(m_hwnd, nullptr, FALSE);
}

// ── Fullscreen ────────────────────────────────────────────────────────────────
void Window::UpdateWindowFrame() noexcept {
    const MARGINS margins = { 0, 0, m_fullscreen ? 0 : 1, 0 };
    DwmExtendFrameIntoClientArea(m_hwnd, &margins);
    const DWM_WINDOW_CORNER_PREFERENCE corners = m_fullscreen ? DWMWCP_DONOTROUND : DWMWCP_ROUND;
    DwmSetWindowAttribute(m_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
    const COLORREF border = m_fullscreen ? DWMWA_COLOR_NONE : DWMWA_COLOR_DEFAULT;
    DwmSetWindowAttribute(m_hwnd, DWMWA_BORDER_COLOR, &border, sizeof(border));
}

void Window::SetFullscreen(bool fullscreen) noexcept {
    if (m_fullscreen == fullscreen) return;

    if (fullscreen) {
        MONITORINFO monitor = { sizeof(monitor) };
        if (!GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &monitor) ||
            !GetWindowPlacement(m_hwnd, &m_savedPlacement)) return;

        m_savedWindowStyle = GetWindowLongW(m_hwnd, GWL_STYLE);
        m_fullscreen = true;
        m_fullscreenChromeVisible = false;
        m_titleBar.OnMouseLeave();
        m_modePicker.Hide();
        SetWindowLongW(m_hwnd, GWL_STYLE,
                       (m_savedWindowStyle & ~(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE)) | WS_POPUP);
        UpdateWindowFrame();
        const RECT& rect = monitor.rcMonitor;
        SetWindowPos(m_hwnd, HWND_TOP, rect.left, rect.top,
                     rect.right - rect.left, rect.bottom - rect.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        m_fullscreen = false;
        m_modePicker.Hide();
        SetWindowLongW(m_hwnd, GWL_STYLE, m_savedWindowStyle & ~WS_MAXIMIZE);
        UpdateWindowFrame();
        SetWindowPlacement(m_hwnd, &m_savedPlacement);
        SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

// ── Animation timer ───────────────────────────────────────────────────────────
void Window::ZoomBy(float factor) noexcept {
    m_viewer.ZoomBy(factor, m_wheelSettings.animate);
    if (m_viewer.IsZoomAnimating()) {
        StartAnimTimer();
        if (!m_animTimerRunning) m_viewer.AdvanceZoom(1.0f);
    }
}

void Window::StartAnimTimer() noexcept {
    if (m_animTimerRunning || IsIconic(m_hwnd)) return;
    m_animTimerRunning = m_d2d.FrameReadyEvent() || SetTimer(m_hwnd, ANIM_TIMER_ID, 10, nullptr) != 0;
    if (m_animTimerRunning) m_lastFrameTime = QPCNow();
}

void Window::StopAnimTimer() noexcept {
    if (!m_animTimerRunning) return;
    if (!m_d2d.FrameReadyEvent()) KillTimer(m_hwnd, ANIM_TIMER_ID);
    m_animTimerRunning = false;
}

// ── Settings / session persistence ───────────────────────────────────────────
void Window::ShowSettingsDialog() noexcept {
    static constexpr TASKDIALOG_BUTTON resolutions[] = {
        { 50, L"50% (lowest rendering cost)" },
        { 75, L"75%" },
        { RenderConfig::DEFAULT_RESOLUTION_PERCENT, L"100% (default)" },
        { 125, L"125%" },
        { 150, L"150% (highest detail)" }
    };

    auto& settings = m_settings.Settings();
    TASKDIALOGCONFIG dialog = { sizeof(dialog) };
    dialog.hwndParent = m_hwnd;
    dialog.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.dwCommonButtons = TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON;
    dialog.pszWindowTitle = L"Nighthawk Settings";
    dialog.pszMainInstruction = L"PDF render resolution";
    dialog.pszContent = L"Higher values sharpen fine text and graphics. Lower values reduce rendering work.";
    dialog.cRadioButtons = ARRAYSIZE(resolutions);
    dialog.pRadioButtons = resolutions;
    dialog.nDefaultRadioButton = settings.renderResolutionPercent;

    int button = IDCANCEL;
    int percent = settings.renderResolutionPercent;
    const HRESULT hr = TaskDialogIndirect(&dialog, &button, &percent, nullptr);
    if (FAILED(hr)) {
        LOG_ERROR("Settings dialog failed: 0x%08X", hr);
        MessageBoxW(m_hwnd, L"The settings window could not be opened.", L"Nighthawk Settings",
                    MB_OK | MB_ICONERROR);
        return;
    }
    if (button != IDOK || !RenderConfig::IsResolutionPercent(percent) ||
        percent == settings.renderResolutionPercent) return;

    settings.renderResolutionPercent = percent;
    m_viewer.SetRenderResolutionPercent(percent);
    m_settings.Save();
}

void Window::ApplySettings() noexcept {
    AppSettings& s = m_settings.Settings();
    m_viewer.SetRenderResolutionPercent(s.renderResolutionPercent);

    // Reading mode from last session
    Theme::ActiveProfile        = Profiles::GetProfile(s.lastReadingMode);
    m_toolbarState.readingMode  = s.lastReadingMode;
    m_statusState.filterName    = Theme::ActiveProfile->name;
    if (m_renderCoordinator)    m_renderCoordinator->SetReadingMode(s.lastReadingMode);
    m_viewer.SetReadingMode(s.lastReadingMode);

    // Panel visibility
    m_sidebarVisible              = s.sidebarVisible;
    m_toolbarState.sidebarVisible = s.sidebarVisible;
    m_notesVisible                = s.notesVisible;
    m_toolbarState.notesVisible   = s.notesVisible;
    m_notes.SetVisible(s.notesVisible);
    m_showToolbar                 = s.showToolbar;
    m_showStatusBar               = s.showStatusBar;
}

void Window::RefreshRecentCommands() noexcept {
    const auto& recent = m_settings.Settings().recentFiles;
    std::vector<CommandItem> items;
    items.reserve(recent.size());
    for (const auto& path : recent) {
        CommandItem item;
        item.id       = L"recent:" + path;
        item.label    = L"Open Recent: " + std::wstring(PathFindFileNameW(path.c_str()));
        item.icon     = L"\uE8E5";
        item.action   = [this, path] { OpenFile(path); };
        items.push_back(std::move(item));
    }
    m_commandPalette.SetRecentCommands(std::move(items));
}

void Window::SaveSettings() noexcept {
    AppSettings& s = m_settings.Settings();

    s.lastReadingMode = m_toolbarState.readingMode;
    s.sidebarVisible  = m_sidebarVisible;
    s.notesVisible    = m_notesVisible;
    s.lastFile        = m_currentDocPath;
    s.lastPage        = m_viewer.CurrentPage();
    s.lastZoom        = m_viewer.ZoomLevel();
    s.lastFitWidth    = m_viewer.IsAutoFitWidth();

    // Window placement — only snapshot when not fullscreen/minimized so the
    // last "normal" geometry survives fullscreen sessions.
    if (m_hwnd) {
        WINDOWPLACEMENT wp = m_savedPlacement;
        if (!m_fullscreen) GetWindowPlacement(m_hwnd, &wp);
        if (wp.showCmd != SW_SHOWMINIMIZED) {
            s.winX = wp.rcNormalPosition.left;
            s.winY = wp.rcNormalPosition.top;
            s.winW = wp.rcNormalPosition.right  - wp.rcNormalPosition.left;
            s.winH = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
            s.winMaximized  = (wp.showCmd == SW_SHOWMAXIMIZED);
            s.placementValid = true;
        }
    }

    m_settings.Save();
}

void Window::RestoreLastSession() noexcept {
    AppSettings& s = m_settings.Settings();
    if (!s.restoreLastSession || s.lastFile.empty()) return;

    DWORD attrs = GetFileAttributesW(s.lastFile.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        LOG_INFO("Session restore: last file gone (%ls) — skipping", s.lastFile.c_str());
        return;
    }

    LOG_INFO("Session restore: reopening %ls (page %d)", s.lastFile.c_str(), s.lastPage);
    OpenFile(s.lastFile);
    if (s.lastFitWidth) {
        m_viewer.FitWidth(m_viewerRect);
    } else {
        m_viewer.SetAutoFitWidth(false);
        m_viewer.ZoomTo(s.lastZoom);
    }
    m_toolbarState.zoomLevel = m_viewer.ZoomLevel();
    if (s.lastPage > 0) {
        m_viewer.ScrollToPage(s.lastPage);
    }
}

// ── Notes & Bookmarks persistence ─────────────────────────────────────────────
void Window::SaveNotesForDocument(const std::wstring& path) noexcept {
    if (path.empty()) return;
    std::wstring notesPath = path + L".nighthawk_notes.json";

    try {
        nlohmann::json root;
        nlohmann::json notesArr = nlohmann::json::array();
        const auto& notes = m_notes.GetNotes();
        for (const auto& n : notes) {
            nlohmann::json item;
            item["id"] = n.id;
            item["page"] = n.page;
            int u8len = WideCharToMultiByte(CP_UTF8, 0, n.text.c_str(), -1, nullptr, 0, nullptr, nullptr);
            std::string u8Text(u8len > 0 ? u8len - 1 : 0, '\0');
            if (u8len > 0) {
                WideCharToMultiByte(CP_UTF8, 0, n.text.c_str(), -1, u8Text.data(), u8len, nullptr, nullptr);
            }
            item["text"] = u8Text;
            item["color"] = { n.color.r, n.color.g, n.color.b, n.color.a };
            item["createdAt"] = n.createdAt;
            notesArr.push_back(item);
        }
        root["notes"] = notesArr;

        nlohmann::json bmArr = nlohmann::json::array();
        const auto& bookmarks = m_sidebar.GetBookmarks();
        for (const auto& bm : bookmarks) {
            nlohmann::json item;
            item["page"] = bm.page;
            int u8len = WideCharToMultiByte(CP_UTF8, 0, bm.label.c_str(), -1, nullptr, 0, nullptr, nullptr);
            std::string u8Label(u8len > 0 ? u8len - 1 : 0, '\0');
            if (u8len > 0) {
                WideCharToMultiByte(CP_UTF8, 0, bm.label.c_str(), -1, u8Label.data(), u8len, nullptr, nullptr);
            }
            item["label"] = u8Label;
            item["createdAt"] = bm.createdAt;
            bmArr.push_back(item);
        }
        root["bookmarks"] = bmArr;

        std::ofstream file(notesPath);
        if (file.is_open()) {
            file << root.dump(2);
            LOG_INFO("Saved %zu notes and %zu bookmarks to %ls", notes.size(), bookmarks.size(), notesPath.c_str());
        }
    } catch (const std::exception& ex) {
        LOG_WARN("Failed to save notes/bookmarks: %s", ex.what());
    }
}



void Window::LoadNotesForDocument(const std::wstring& path) noexcept {
    if (path.empty()) return;
    std::wstring notesPath = path + L".nighthawk_notes.json";

    std::vector<NoteItem> loadedNotes;
    std::vector<BookmarkItem> loadedBookmarks;
    try {
        std::ifstream file(notesPath);
        if (file.is_open()) {
            nlohmann::json root;
            file >> root;

            nlohmann::json notesArr = nlohmann::json::array();
            nlohmann::json bmArr = nlohmann::json::array();

            if (root.is_array()) {
                notesArr = root;
            } else if (root.is_object()) {
                if (root.contains("notes") && root["notes"].is_array()) {
                    notesArr = root["notes"];
                }
                if (root.contains("bookmarks") && root["bookmarks"].is_array()) {
                    bmArr = root["bookmarks"];
                }
            }

            for (const auto& item : notesArr) {
                NoteItem n;
                n.id = item.value("id", (uint64_t)0);
                n.page = item.value("page", 0);
                std::string u8Text = item.value("text", "");
                if (!u8Text.empty()) {
                    int wlen = MultiByteToWideChar(CP_UTF8, 0, u8Text.c_str(), -1, nullptr, 0);
                    if (wlen > 0) {
                        n.text.resize(wlen - 1);
                        MultiByteToWideChar(CP_UTF8, 0, u8Text.c_str(), -1, n.text.data(), wlen);
                    }
                }
                if (item.contains("color") && item["color"].is_array() && item["color"].size() >= 4) {
                    n.color = { item["color"][0], item["color"][1], item["color"][2], item["color"][3] };
                } else {
                    n.color = Theme::HIGHLIGHT_YELLOW;
                }
                n.createdAt = item.value("createdAt", (uint64_t)0);
                loadedNotes.push_back(std::move(n));
            }

            for (const auto& item : bmArr) {
                BookmarkItem bm;
                bm.page = item.value("page", 0);
                std::string u8Label = item.value("label", "");
                if (!u8Label.empty()) {
                    int wlen = MultiByteToWideChar(CP_UTF8, 0, u8Label.c_str(), -1, nullptr, 0);
                    if (wlen > 0) {
                        bm.label.resize(wlen - 1);
                        MultiByteToWideChar(CP_UTF8, 0, u8Label.c_str(), -1, bm.label.data(), wlen);
                    }
                }
                bm.createdAt = item.value("createdAt", (uint64_t)0);
                loadedBookmarks.push_back(std::move(bm));
            }
            LOG_INFO("Loaded %zu notes and %zu bookmarks from %ls", loadedNotes.size(), loadedBookmarks.size(), notesPath.c_str());
        }
    } catch (const std::exception& ex) {
        LOG_WARN("Failed to load notes/bookmarks: %s", ex.what());
    }

    m_viewer.SetNotes(loadedNotes);
    m_notes.SetNotes(std::move(loadedNotes));
    m_sidebar.SetBookmarks(std::move(loadedBookmarks));
}

} // namespace Nighthawk
