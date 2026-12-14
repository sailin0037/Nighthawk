// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — Settings.cpp
// JSON load/save via nlohmann::json. Unknown keys ignored, missing keys
// fall back to struct defaults, corrupt file → defaults + one warning log.
// ═══════════════════════════════════════════════════════════════════════════════
#include "Settings.hpp"
#include "../utils/Log.hpp"
#include "../utils/String.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <windows.h>

namespace Nighthawk {

namespace {

// UTF-8 (JSON) → std::wstring for persisted file paths.
std::wstring Utf8ToWide(const std::string& s) noexcept {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), len);
    return out;
}

// std::wstring → UTF-8 for JSON.
std::string WideToUtf8(const std::wstring& s) noexcept {
    if (s.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, out.data(), len, nullptr, nullptr);
    return out;
}

// Clamp helper: reject stored values outside the enum's valid range.
int ClampMode(int mode) noexcept {
    if (mode < 0 || mode >= static_cast<int>(ReadingMode::COUNT)) {
        return static_cast<int>(ReadingMode::SmartInvert);
    }
    return mode;
}

} // namespace

void SettingsManager::Load(const std::filesystem::path& configDir) noexcept {
    m_path = configDir / "settings.json";

    try {
        std::ifstream file(m_path);
        if (!file.is_open()) {
            LOG_INFO("Settings: no settings.json — using defaults");
            return;
        }

        nlohmann::json root = nlohmann::json::parse(file);

        AppSettings& s = m_settings;
        s.defaultDarkMode   = root.value("defaultDarkMode",   s.defaultDarkMode);
        s.defaultZoom       = root.value("defaultZoom",       s.defaultZoom);
        s.fitWidthOnOpen    = root.value("fitWidthOnOpen",    s.fitWidthOnOpen);
        s.continuousScroll  = root.value("continuousScroll",  s.continuousScroll);
        s.gpuCacheMB        = std::clamp<size_t>(root.value("gpuCacheMB",   s.gpuCacheMB),   32, 4096);
        s.sysCacheMB        = std::clamp<size_t>(root.value("sysCacheMB",   s.sysCacheMB),   32, 8192);
        s.renderThreads     = std::clamp<int>   (root.value("renderThreads",s.renderThreads), 0, 64);
        if (const auto resolution = root.find("renderResolutionPercent");
            resolution != root.end() && resolution->is_number_integer() &&
            *resolution >= 50 && *resolution <= 150) {
            const int percent = resolution->get<int>();
            if (RenderConfig::IsResolutionPercent(percent)) s.renderResolutionPercent = percent;
        }
        s.customTitlebar    = root.value("customTitlebar",    s.customTitlebar);
        s.showStatusBar     = root.value("showStatusBar",     s.showStatusBar);
        s.showToolbar       = root.value("showToolbar",        s.showToolbar);
        s.restoreLastSession= root.value("restoreLastSession", s.restoreLastSession);
        s.maxRecentFiles    = std::clamp<int>   (root.value("maxRecentFiles", s.maxRecentFiles), 1, 100);

        if (root.contains("session") && root["session"].is_object()) {
            const auto& ses = root["session"];
            s.lastReadingMode = static_cast<ReadingMode>(ClampMode(ses.value("readingMode", static_cast<int>(s.lastReadingMode))));
            s.sidebarVisible  = ses.value("sidebarVisible", s.sidebarVisible);
            s.notesVisible    = ses.value("notesVisible",   s.notesVisible);
            s.lastPage        = ses.value("lastPage",       s.lastPage);
            if (ses.value("lastPage", s.lastPage) < 0) s.lastPage = 0;
            s.lastZoom        = std::clamp(ses.value("lastZoom", s.lastZoom), 0.1f, 8.0f);
            s.lastFitWidth    = ses.value("lastFitWidth", s.fitWidthOnOpen);
            s.lastFile        = Utf8ToWide(ses.value("lastFile", std::string{}));
            s.winMaximized    = ses.value("winMaximized",  s.winMaximized);

            if (ses.contains("placement") && ses["placement"].is_array() &&
                ses["placement"].size() == 4) {
                s.winX = ses["placement"][0];
                s.winY = ses["placement"][1];
                s.winW = ses["placement"][2];
                s.winH = ses["placement"][3];
                // Sanity: reject zero/negative or absurd sizes
                s.placementValid = (s.winW >= 200 && s.winH >= 200);
            }

            if (ses.contains("recentFiles") && ses["recentFiles"].is_array()) {
                s.recentFiles.clear();
                for (const auto& f : ses["recentFiles"]) {
                    if (f.is_string()) {
                        std::wstring w = Utf8ToWide(f.get<std::string>());
                        if (!w.empty()) s.recentFiles.push_back(std::move(w));
                    }
                }
            }
        }

        LOG_INFO("Settings: loaded from %ls", m_path.c_str());
    } catch (const std::exception& ex) {
        LOG_WARN("Settings: parse failed (%s) — using defaults", ex.what());
        m_settings = AppSettings{}; // Reset to defaults on corruption
    }
}

void SettingsManager::Save() noexcept {
    if (m_path.empty()) return;

    try {
        nlohmann::json root;
        AppSettings& s = m_settings;

        root["defaultDarkMode"]    = s.defaultDarkMode;
        root["defaultZoom"]        = s.defaultZoom;
        root["fitWidthOnOpen"]     = s.fitWidthOnOpen;
        root["continuousScroll"]   = s.continuousScroll;
        root["gpuCacheMB"]         = s.gpuCacheMB;
        root["sysCacheMB"]         = s.sysCacheMB;
        root["renderThreads"]      = s.renderThreads;
        root["renderResolutionPercent"] = s.renderResolutionPercent;
        root["customTitlebar"]     = s.customTitlebar;
        root["showStatusBar"]      = s.showStatusBar;
        root["showToolbar"]        = s.showToolbar;
        root["restoreLastSession"] = s.restoreLastSession;
        root["maxRecentFiles"]     = s.maxRecentFiles;

        nlohmann::json ses;
        ses["readingMode"]    = static_cast<int>(s.lastReadingMode);
        ses["sidebarVisible"] = s.sidebarVisible;
        ses["notesVisible"]   = s.notesVisible;
        ses["lastFile"]       = WideToUtf8(s.lastFile);
        ses["lastPage"]       = s.lastPage;
        ses["lastZoom"]       = s.lastZoom;
        ses["lastFitWidth"]   = s.lastFitWidth;
        ses["winMaximized"]   = s.winMaximized;
        if (s.placementValid) {
            ses["placement"]   = { s.winX, s.winY, s.winW, s.winH };
        }
        nlohmann::json rf = nlohmann::json::array();
        size_t rfMax = s.maxRecentFiles > 0 ? static_cast<size_t>(s.maxRecentFiles) : 20;
        for (size_t i = 0; i < s.recentFiles.size() && i < rfMax; ++i) {
            rf.push_back(WideToUtf8(s.recentFiles[i]));
        }
        ses["recentFiles"] = rf;
        root["session"] = ses;

        std::error_code ec;
        std::filesystem::create_directories(m_path.parent_path(), ec);

        std::ofstream file(m_path, std::ios::trunc);
        if (!file.is_open()) {
            LOG_WARN("Settings: cannot open %ls for write", m_path.c_str());
            return;
        }
        file << root.dump(2);
        LOG_INFO("Settings: saved to %ls", m_path.c_str());
    } catch (const std::exception& ex) {
        LOG_WARN("Settings: save failed (%s)", ex.what());
    }
}

} // namespace Nighthawk
