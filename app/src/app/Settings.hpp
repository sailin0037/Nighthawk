// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Settings.hpp
// User preferences + session state, persisted as JSON in %APPDATA%\Nighthawk.
// ═══════════════════════════════════════════════════════════════════════════════
#pragma once
#include <string>
#include <vector>
#include <filesystem>
#include "ui/ReadingMode.hpp"
#include "render/RenderConfig.hpp"

namespace Nighthawk {

struct AppSettings {
    // Display
    int  defaultDarkMode    = 0;   // SmartInvert
    float defaultZoom       = 1.0f;
    bool fitWidthOnOpen     = true;
    bool continuousScroll   = true;

    // Performance
    size_t gpuCacheMB       = 256;
    size_t sysCacheMB       = 512;
    int    renderThreads    = 0;   // 0 = auto
    int    renderResolutionPercent = RenderConfig::DEFAULT_RESOLUTION_PERCENT;

    // Appearance
    bool customTitlebar     = true;
    bool showStatusBar      = true;
    bool showToolbar        = true;

    // Behavior
    bool restoreLastSession = true;
    int  maxRecentFiles     = 20;

    // Recent files (most-recent first, capped at maxRecentFiles)
    std::vector<std::wstring> recentFiles;

    // ── Session state (persisted so relaunch resumes where you left off) ──────
    ReadingMode    lastReadingMode   = ReadingMode::SmartInvert;
    bool           sidebarVisible     = true;
    bool           notesVisible       = false;
    std::wstring   lastFile;              // last opened PDF (empty = none)
    int            lastPage           = 0;
    float          lastZoom           = 1.0f;
    bool           lastFitWidth       = true;
    // Window placement (persisted only when not fullscreen)
    bool           placementValid      = false;
    int            winX = 0, winY = 0, winW = 0, winH = 0;
    bool           winMaximized       = false;
};

class SettingsManager {
public:
    SettingsManager() noexcept = default;

    void Load(const std::filesystem::path& configDir) noexcept;
    void Save() noexcept;

    [[nodiscard]] AppSettings& Settings() noexcept       { return m_settings; }
    [[nodiscard]] const AppSettings& Settings() const noexcept { return m_settings; }

private:
    std::filesystem::path m_path;
    AppSettings           m_settings;
};

} // namespace Nighthawk
