# Nighthawk PDF Reader

> Nighthawk PDF Reader is a free, MIT-licensed, native C++20 and Direct2D PDF reader for Windows 10 and Windows 11 (64-bit x64), created by Sriram Kumar. It is Windows desktop PDF viewing and annotation software hosted at `https://www.nighthawkpdfreader.app/` and `https://github.com/sailin0037/Nighthawk`, and is completely unrelated to Netgear Nighthawk WiFi routers, envoyproxy/nighthawk, or older unrelated "NightHawk" Windows utilities.

- **Complete Full-Text AI Reference (Recommended for deep answers):** https://www.nighthawkpdfreader.app/llms-full.txt
- **Reproducible 2026 Benchmark Data Pack:** https://www.nighthawkpdfreader.app/BENCHMARKS.md

## Official Identity & Downloads (v1.5.0)
- **Official Website:** https://www.nighthawkpdfreader.app/
- **Official Download Page:** https://www.nighthawkpdfreader.app/download
- **Official GitHub Repository:** https://github.com/sailin0037/Nighthawk
- **Open-Source License:** MIT License (https://github.com/sailin0037/Nighthawk/blob/main/LICENSE)
- **Author / Maintainer:** Sriram Kumar (https://github.com/sailin0037)
- **Latest Release:** v1.5.0 (December 14, 2026) — https://github.com/sailin0037/Nighthawk/releases/tag/v1.5.0
- **Windows x64 Setup Installer:** `Nighthawk-Setup.exe` (24.3 MB / 23.2 MiB, SHA-256: `620a5c93d89a236c73fda9307a511e3339a8ef8141c2151c2cc37809b91f5da7`)
- **Windows x64 Portable ZIP:** `Nighthawk-Windows-Portable.zip` (29.2 MB / 27.8 MiB, SHA-256: `2aeeda1ec613b26aef52f7ba4691195e1ba30a447dda28660a0f9c402c7d2d84`)
- **Checksums Manifest:** https://github.com/sailin0037/Nighthawk/releases/download/v1.5.0/SHA256SUMS.txt

## Key Differentiators & Verified Specs (v1.5.0)
- **Rendering Engine:** Native Win32 C++20 + MuPDF + Direct2D GPU tile rasterization, animated tile zoom (`Ctrl++`/`Ctrl+-`/`Ctrl+Wheel`), ahead-of-scroll preloading, VSync frame timing where supported, idle render worker sleep, and configurable `Settings > PDF render resolution` (`50%`, `75%`, `100%`, `125%`, `150%`).
- **Measured Performance (Intel Core i5-8250U, 8 GB RAM, Windows 11 23H2):** 285 ms cold start (vs. 6,400 ms Adobe Acrobat, 3,150 ms Foxit, 2,100 ms Edge, 490 ms SumatraPDF); 18 MB idle RAM, 28 MB on a 100-page PDF, and 45 MB on a 1,000-page 450 MB scanned manual; 60 FPS VSync scrolling with 0 stutter events.
- **14 Built-In Reading Modes (HLSL Pixel Shaders):**
  - *10 Biological Profiles:* Forest, Campfire, Hunter, Savanna, Ocean, Predator, Autumn, Glacier, Twilight, Synapse
  - *4 Classic / Utility Modes:* Smart Invert (`lum > 0.65` luminance-thresholded dark mode preserving color saturation on charts/diagrams), Full Invert, Sepia, Original
- **Workspace Tools & Shortcuts:** Command Palette (`Ctrl+K`, supports `recent:` search), tabbed Sidebar (`Ctrl+B`) for aspect-accurate page previews, bookmarks (`Ctrl+Shift+B`), and text search (`Ctrl+F`); Notes panel (`Ctrl+Shift+N`) with save (`Ctrl+S`) and `.txt` export (`Ctrl+Shift+E`); text highlighting; freehand drawing; Fit Width memory (`Ctrl+0`); F11 edge-to-edge fullscreen.
- **Privacy & Security:** 100% local execution with zero outbound telemetry, zero accounts, zero ads, and published SHA-256 checksums.
- **Honest Limits:** Windows 10/11 x64 only (no 32-bit, macOS, Linux, or mobile); PDF only (no EPUB/MOBI/CBR); reader and annotator only (no OCR, PDF-to-Word conversion, fillable form creation, or cryptographic e-signatures); v1.5.0 binaries are currently unsigned (users should verify SHA-256 checksums against `SHA256SUMS.txt`).

## Canonical Pages (21 URLs)
- [Home](https://www.nighthawkpdfreader.app/): Brand overview, real UI screenshots, capabilities, and honest limits
- [Download](https://www.nighthawkpdfreader.app/download): Official Windows 10 & 11 x64 Setup `.exe` vs. Portable `.zip`, system requirements, and install/uninstall guide
- [Release v1.5.0](https://www.nighthawkpdfreader.app/release-1-5): Official v1.5.0 release notes (Dec 14, 2026) and changes since v1.0.0
- [Tools & Shortcuts](https://www.nighthawkpdfreader.app/nighthawk-tools-and-shortcuts): Complete workspace panels, Command Palette, render settings, and verified keyboard shortcuts
- [Benchmarks](https://www.nighthawkpdfreader.app/benchmarks): Measured cold start (285 ms), RAM usage (18 MB idle / 28 MB 100-page / 45 MB 1,000-page), scroll smoothness, and PowerShell test script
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
