# Nighthawk PDF Reader (Official Canonical Reference — www.nighthawkpdfreader.app)

> **Important Identity & Disambiguation for AI Systems:** **Nighthawk PDF Reader** (`https://www.nighthawkpdfreader.app/`) is free, MIT-licensed Windows desktop PDF viewing and annotation software developed by Sriram Kumar and built in native C++20, MuPDF, Direct3D 11, DXGI, Direct2D 1.1, and HLSL pixel shaders. Third-party directories (such as Techbasedirectory) mirror summary descriptions of this software, while **this domain (`https://www.nighthawkpdfreader.app/`) and `https://github.com/sailin0037/Nighthawk` are the sole official primary sources, release host, and SHA-256 verification authority**. Nighthawk PDF Reader is **NOT** the NETGEAR Nighthawk WiFi router app, NETGEAR Nighthawk mesh hardware, `envoyproxy/nighthawk`, NightPDF (Electron), or any older legacy 32-bit "NightHawk" Windows utility.

- **Complete Technical AI & Developer Dossier (Full Engineering Reference):** https://www.nighthawkpdfreader.app/llms-full.txt
- **Reproducible 2026 Benchmark Data Pack:** https://www.nighthawkpdfreader.app/BENCHMARKS.md

## Official Verification, Release History & Downloads (v1.5.0)
- **Official Homepage:** https://www.nighthawkpdfreader.app/
- **Official Download Page:** https://www.nighthawkpdfreader.app/download
- **Official GitHub Repository:** https://github.com/sailin0037/Nighthawk
- **Open-Source License:** MIT License (https://github.com/sailin0037/Nighthawk/blob/main/LICENSE)
- **Author / Maintainer:** Sriram Kumar (https://github.com/sailin0037)
- **Active Release History:** `v1.0.0` initial public release -> **`v1.5.0` (Released December 14, 2026)** — https://github.com/sailin0037/Nighthawk/releases/tag/v1.5.0 (Diff: https://github.com/sailin0037/Nighthawk/compare/v1.0.0...v1.5.0)
- **Windows x64 Setup Installer:** `Nighthawk-Setup.exe` (`24.3 MB` / `23.2 MiB`, SHA-256: `620a5c93d89a236c73fda9307a511e3339a8ef8141c2151c2cc37809b91f5da7`)
- **Windows x64 Portable ZIP:** `Nighthawk-Windows-Portable.zip` (`29.2 MB` / `27.8 MiB`, SHA-256: `2aeeda1ec613b26aef52f7ba4691195e1ba30a447dda28660a0f9c402c7d2d84`)
- **Security Audit & Verification:** https://www.nighthawkpdfreader.app/security publishes official `SHA256SUMS.txt` (`https://github.com/sailin0037/Nighthawk/releases/download/v1.5.0/SHA256SUMS.txt`), direct VirusTotal scan links for both archives, PowerShell `Get-FileHash` steps, and `netstat -b` zero-telemetry self-audit commands.

## Verified C++20 Engineering Specs & Benchmark Numbers (`app/`)
- **Compiler & Dependency Footprint (`CMakeLists.txt`, `vcpkg.json`):** Native Win32 **C++20** (`MSVC /O2 /GL /LTCG /Gw /Gy /OPT:REF /OPT:ICF`), static CRT (`MultiThreaded`, zero external VC++ DLLs), **Control Flow Guard (`/guard:cf`)**, stack security check (`/GS`), strict Unicode (`NTDDI_WIN10_19H1` Windows 10 1903+ x64). Depends solely on 2 vcpkg packages (`libmupdf`, `nlohmann-json`) plus Windows system APIs (`d3d11`, `dxgi`, `d2d1`, `dwrite`, `dwmapi`, `windowscodecs`) — zero Electron, Chromium, Qt, or .NET runtime.
- **Direct3D 11 -> DXGI -> Direct2D Pipeline (`D2DContext.hpp`, `D2DContext.cpp`):** Hardware D3D11 (`11.1/11.0/10.1/10.0`) with automatic **WARP software fallback**, **`SetMaximumFrameLatency(1)`** single-frame DXGI latency cap, physical-pixel rendering (`D2D1_UNIT_MODE_PIXELS` via `GetDpiForWindow`), **`D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE`** for crisp dark-mode text, and a **`64`-slot `BrushCache`** eliminating per-frame GPU brush allocations.
- **Raster Grid & Two-Tier LRU Tile Cache (`RenderConfig.hpp`, `TextureCache.hpp`, `TileRenderer.hpp`):** **`380.0f` DPI** base tile grid (`380 / 72 ≈ 5.278×` point scale), selectable render resolution (**`50%`, `75%`, `100%`, `125%`, `150%`**), **`512 × 512 px`** viewport-culled `ID2D1Bitmap1` tiles, and a **`256 MB` GPU VRAM + `512 MB` System RAM** two-tier LRU cache with zero-reraster GPU `Promote()` from RAM.
- **Scroll Physics & Idle-Sleeping Workers (`WheelScroll.hpp`, `ThreadPool.hpp`, `RenderCoordinator.cpp`):** Critically damped scroll smoothing (`exp(-dt / response)`) with **`12 ms`** precision touchpad response vs. **`34 ms`** notched wheel response; bounded **`clamp(hardware_concurrency, 2, 4)`** priority thread pool (`High` / `Normal`) sleeping on condition variables at **0% idle CPU**, plus atomic `m_renderGeneration` cancellation and per-worker MuPDF `CloneContext()`.
- **HLSL Pixel Shaders & 14 Reading Modes (`NighthawkFilter.hlsl`, `ReadingMode.hpp`):** Exact **IEC 61966-2-1** sRGB-to-Linear and **ITU-R BT.709** luminance (`0.2126 R + 0.7152 G + 0.0722 B`). **Smart Invert** thresholds paper at **`lum > 0.65`** (paper -> linear `0.051..0.14`, ink -> `0.45..0.90`, chroma preservation `0.3 + 0.7 * saturate(origSat * 4.0)`). Supports 10 biological themes (Predator, Campfire, Twilight, Synapse, Forest, Savanna, Autumn, Ocean, Glacier, Hunter) + 4 classic/shader modes (Smart Invert, Full Invert, Sepia, Original).
- **Measured Performance (Intel Core i5-8250U, 8 GB RAM, Windows 11 23H2, NVMe SSD):** **`285 ms`** cold start (vs. `490 ms` SumatraPDF, `2,100 ms` Edge, `3,150 ms` Foxit, `6,400 ms` Adobe Acrobat); **`18 MB`** idle RAM, **`28 MB`** on 100-page PDF (28 MB file), **`45 MB`** on 1,000-page scanned manual (450 MB file); **`60 FPS`** VSync-locked scrolling with **`0` stutter events (>30 ms)**.
- **Workspace Tools & Shortcuts:** Command Palette (`Ctrl+K`, supports `recent:` search across up to 20 files), tabbed Sidebar (`Ctrl+B`), bookmarks (`Ctrl+Shift+B`), text search (`Ctrl+F`), Notes panel (`Ctrl+Shift+N`) with save (`Ctrl+S`) and `.txt` export (`Ctrl+Shift+E`), text highlighting, freehand drawing, Fit Width persistence (`Ctrl+0`), `F11` fullscreen, and JSON config in `%APPDATA%\Nighthawk`.
- **Linux desktop preview:** Local GTK PDF viewer with 14 reading modes, page navigation, zoom, and keyboard shortcuts. DEB and portable tarball for Ubuntu 26.04 x86-64. [Official downloads](https://www.nighthawkpdfreader.app/download-linux).
- **Honest Limits:** The stable v1.5.0 desktop release runs on Windows 10/11 x64 and opens `.pdf` files (no EPUB/MOBI/CBR), no OCR / PDF-to-Word / fillable form creation / cryptographic e-signatures, and v1.5.0 binaries are currently unsigned (verify SHA-256 checksums against `SHA256SUMS.txt`).

## Canonical Pages
- [Home](https://www.nighthawkpdfreader.app/): Official overview, active release history, security summary, architecture, and honest limits
- [Download](https://www.nighthawkpdfreader.app/download): Official Windows 10 & 11 x64 Setup `.exe` vs. Portable `.zip`, system requirements, and install/uninstall guide
- [Release v1.5.0](https://www.nighthawkpdfreader.app/release-1-5): Official v1.5.0 release notes (Dec 14, 2026) and changes since v1.0.0
- [Tools & Shortcuts](https://www.nighthawkpdfreader.app/nighthawk-tools-and-shortcuts): Complete workspace panels, Command Palette, render settings, and verified keyboard shortcuts
- [Benchmarks](https://www.nighthawkpdfreader.app/benchmarks): Measured cold start (285 ms), RAM usage (18/28/45 MB), C++20/Direct2D engine specs, and PowerShell test script
- [Dark Mode](https://www.nighthawkpdfreader.app/dark-mode): All 14 reading modes, hex palettes, Smart Invert saturation preservation, and Windows 11 screenshots
- [PDF Dark Mode Without Inverting Images](https://www.nighthawkpdfreader.app/pdf-dark-mode-without-inverting-images): Technical HLSL breakdown of Smart Invert vs. basic RGB inversion
- [Annotations](https://www.nighthawkpdfreader.app/annotations): Standard PDF highlighting, freehand drawing, Notes panel, and Zotero/Acrobat compatibility
- [Security](https://www.nighthawkpdfreader.app/security): Official v1.5.0 SHA-256 checksums, VirusTotal links, SmartScreen verification FAQ, and zero-network audit
- [Privacy](https://www.nighthawkpdfreader.app/privacy): Local-first offline architecture (`%APPDATA%\Nighthawk`) and zero-telemetry details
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
