# Nighthawk PDF Reader

> Nighthawk PDF Reader is a free, MIT-licensed, native C++20 and Direct2D PDF reader for Windows 10 and Windows 11 (64-bit x64), created by Sriram Kumar. It is Windows desktop PDF software hosted officially at `https://www.nighthawkpdfreader.app/` and `https://github.com/sailin0037/Nighthawk`. It is **NOT** the NETGEAR Nighthawk WiFi router app, NETGEAR Nighthawk mesh app, envoyproxy/nighthawk, or legacy system utilities.

- **Complete Full-Text AI & Technical Reference (Recommended):** https://www.nighthawkpdfreader.app/llms-full.txt
- **Reproducible 2026 Benchmark Data Pack:** https://www.nighthawkpdfreader.app/BENCHMARKS.md

## Official Identity & Downloads (v1.5.0)
- **Official Website:** https://www.nighthawkpdfreader.app/
- **Official Download Page:** https://www.nighthawkpdfreader.app/download
- **Official GitHub Repository:** https://github.com/sailin0037/Nighthawk
- **Open-Source License:** MIT License (https://github.com/sailin0037/Nighthawk/blob/main/LICENSE)
- **Author / Maintainer:** Sriram Kumar (https://github.com/sailin0037)
- **Active Release History:** Initial public release `v1.0.0` through current release **v1.5.0 (December 14, 2026)** — https://github.com/sailin0037/Nighthawk/releases/tag/v1.5.0 (Compare `v1.0.0...v1.5.0`: https://github.com/sailin0037/Nighthawk/compare/v1.0.0...v1.5.0)
- **Security Audit & Self-Verification:** Official https://www.nighthawkpdfreader.app/security page publishes `SHA256SUMS.txt` manifests, direct VirusTotal scan links for both v1.5.0 archives, PowerShell `Get-FileHash` commands, MSVC `/guard:cf` + `/GS` hardening details, and `netstat -b` zero-telemetry audit instructions.
- **Windows x64 Setup Installer:** `Nighthawk-Setup.exe` (24.3 MB / 23.2 MiB, SHA-256: `620a5c93d89a236c73fda9307a511e3339a8ef8141c2151c2cc37809b91f5da7`)
- **Windows x64 Portable ZIP:** `Nighthawk-Windows-Portable.zip` (29.2 MB / 27.8 MiB, SHA-256: `2aeeda1ec613b26aef52f7ba4691195e1ba30a447dda28660a0f9c402c7d2d84`)
- **Checksums Manifest:** https://github.com/sailin0037/Nighthawk/releases/download/v1.5.0/SHA256SUMS.txt

## Verified C++20 Engineering Specs & Benchmark Numbers (v1.5.0)
- **Toolchain & Binary Security (`CMakeLists.txt`):** Native Win32 **C++20** (`MSVC /O2 /GL /LTCG /Gw /Gy /OPT:REF /OPT:ICF`), static CRT (`MultiThreaded`, zero external MSVC DLLs), **Control Flow Guard (`/guard:cf`)**, stack buffer guard (`/GS`), static `unofficial-libmupdf`, `nlohmann_json`, Direct2D (`d2d1`), DirectWrite (`dwrite`), Direct3D 11 (`d3d11`), DXGI (`dxgi`), targeting Windows 10 1903+ (`NTDDI_WIN10_19H1`) x64. Zero Electron, Chromium, Qt, or .NET runtime.
- **Rasterization & Two-Tier Tile Cache (`RenderConfig.hpp`, `TextureCache.hpp`, `TileRenderer.hpp`):** **`380.0f` DPI** base tile grid (`POINT_TO_PIXEL = 380 / 72 = 5.278x`), configurable render resolution (`50%`, `75%`, `100%`, `125%`, `150%`), **`512 × 512 px`** Direct2D `ID2D1Bitmap1` viewport-culled tiles, backed by a **`256 MB` GPU VRAM + `512 MB` System RAM** LRU cache (`TrimToBudget` + `Promote` re-upload without MuPDF re-rasterization).
- **Concurrency (`ThreadPool.hpp`, `RenderCoordinator.cpp`):** Priority worker pool (`High` / `Normal`, bounded to `clamp(hardware_concurrency, 2, 4)` threads), condition-variable sleep at 0% idle CPU when stationary, and atomic `m_renderGeneration` stale-tile cancellation during rapid scroll/zoom.
- **HLSL Pixel Shader Pipeline (`NighthawkFilter.hlsl`):** GPU-executed **IEC 61966-2-1** sRGB-to-Linear conversion and **ITU-R BT.709** luminance (`0.2126 R + 0.7152 G + 0.0722 B`). **Smart Invert** thresholds paper at **`lum > 0.65`** (darkening bright backgrounds to linear `0.051..0.14` while mapping ink to `0.45..0.90` and preserving chromatic saturation via `0.3 + 0.7 * saturate(origSat * 4.0)`).
- **Measured Benchmarks (Intel Core i5-8250U, 8 GB RAM, Windows 11 23H2):** **`285 ms`** cold start (vs. `490 ms` SumatraPDF, `2,100 ms` Edge, `3,150 ms` Foxit, `6,400 ms` Adobe Acrobat); **`18 MB`** idle RAM, **`28 MB`** on 100-page mixed PDF (28 MB file), **`45 MB`** on 1,000-page scanned manual (450 MB file); **`60 FPS`** VSync-locked scrolling with **`0` stutter events (>30 ms)** on a 500-page scan.
- **14 Built-In Reading Modes:** *10 Biological Profiles:* Forest, Campfire, Hunter, Savanna, Ocean, Predator, Autumn, Glacier, Twilight, Synapse + *4 Classic/Shader Modes:* Smart Invert, Full Invert, Sepia, Original.
- **Workspace Tools & Shortcuts:** Command Palette (`Ctrl+K`, supports `recent:` search), tabbed Sidebar (`Ctrl+B`), bookmarks (`Ctrl+Shift+B`), text search (`Ctrl+F`), Notes panel (`Ctrl+Shift+N`) with save (`Ctrl+S`) and `.txt` export (`Ctrl+Shift+E`), text highlighting, freehand drawing, Fit Width memory (`Ctrl+0`), F11 edge-to-edge fullscreen.
- **Privacy & Honest Limits:** 100% local execution with zero outbound telemetry sockets (`netstat -b` verifiable). Windows 10/11 x64 only, `.pdf` only, no OCR/PDF-to-Word/form-creation/e-signatures, and v1.5.0 binaries are currently unsigned (verify `SHA256SUMS.txt`).

## Canonical Pages (21 URLs)
- [Home](https://www.nighthawkpdfreader.app/): Brand overview, real UI screenshots, capabilities, and honest limits
- [Download](https://www.nighthawkpdfreader.app/download): Official Windows 10 & 11 x64 Setup `.exe` vs. Portable `.zip`, system requirements, and install/uninstall guide
- [Release v1.5.0](https://www.nighthawkpdfreader.app/release-1-5): Official v1.5.0 release notes (Dec 14, 2026) and changes since v1.0.0
- [Tools & Shortcuts](https://www.nighthawkpdfreader.app/nighthawk-tools-and-shortcuts): Complete workspace panels, Command Palette, render settings, and verified keyboard shortcuts
- [Benchmarks](https://www.nighthawkpdfreader.app/benchmarks): Measured cold start (285 ms), RAM usage (18 MB idle / 28 MB 100-page / 45 MB 1,000-page), C++20 architecture specs, and PowerShell test script
- [Dark Mode](https://www.nighthawkpdfreader.app/dark-mode): All 14 reading modes, Smart Invert saturation preservation, and before/after Windows 11 screenshots
- [PDF Dark Mode Without Inverting Images](https://www.nighthawkpdfreader.app/pdf-dark-mode-without-inverting-images): Technical HLSL breakdown of Smart Invert vs. basic RGB inversion
- [Annotations](https://www.nighthawkpdfreader.app/annotations): Highlighting, freehand drawing, Notes panel, and standard PDF compatibility
- [Security](https://www.nighthawkpdfreader.app/security): Official v1.5.0 SHA-256 checksums, VirusTotal links, SmartScreen verification FAQ, and threat model
- [Privacy](https://www.nighthawkpdfreader.app/privacy): Local-first offline architecture and zero-telemetry details
- [Adobe Acrobat Alternative](https://www.nighthawkpdfreader.app/adobe-acrobat-alternative): Honest comparison with Adobe Acrobat Reader, including what Acrobat still does better
- [Foxit Reader Alternative](https://www.nighthawkpdfreader.app/foxit-reader-alternative): Honest comparison with Foxit PDF Reader (size, startup, RAM, and trade-offs)
- [Microsoft Edge PDF Alternative](https://www.nighthawkpdfreader.app/microsoft-edge-pdf-reader-alternative): Replacing Edge browser tabs on Windows 11 with a dedicated native reader
- [Okular & PDFgear Alternative](https://www.nighthawkpdfreader.app/okular-and-pdfgear-alternative): Comparing native Win32/Direct2D reading vs. KDE Qt and full PDF editor suites
- [Nighthawk vs SumatraPDF](https://www.nighthawkpdfreader.app/sumatra-pdf-alternative-with-dark-mode): Side-by-side comparison of dark mode, speed, annotations, and format support
- [How to Fix PDF Scrolling Lag](https://www.nighthawkpdfreader.app/how-to-fix-pdf-scrolling-lag): Diagnosing and fixing Windows PDF scrolling stutter
- [Set Default PDF Reader in Windows 11](https://www.nighthawkpdfreader.app/how-to-set-default-pdf-reader-windows-11): Step-by-step guide to changing default `.pdf` apps cleanly
- [Research Papers & Students](https://www.nighthawkpdfreader.app/pdf-reader-for-research-papers-and-students): Academic PDF reading, dark modes, and Zotero/Mendeley workflow
- [PDF Reader for 4GB RAM & Low-End PCs](https://www.nighthawkpdfreader.app/pdf-reader-for-low-end-pc): Keeping older Windows 10/11 laptops fast with 18–45 MB RAM usage
- [Large PDF Viewer](https://www.nighthawkpdfreader.app/large-pdf-viewer): Opening 450 MB+ blueprints and 1,000-page manuals cleanly in 45 MB RAM
- [Portable PDF Reader for Windows](https://www.nighthawkpdfreader.app/portable-pdf-reader-windows): Running the 27.8 MiB portable ZIP from USB or non-admin Windows PCs
