# Nighthawk PDF Reader — 2026 Benchmark Data Pack (v1.5.0)

**License:** Creative Commons Attribution 4.0 International (CC-BY-4.0).
You are free to reprint, chart, and share this data with attribution to `https://www.nighthawkpdfreader.app/benchmarks`.

## 1. Test Environment & Corpus
- **Hardware:** Intel Core i5-8250U (1.6 GHz quad-core), 8 GB RAM, 256 GB NVMe SSD.
- **Operating System:** Windows 11 Home, Version 23H2.
- **Test Corpus:**
  - *Small:* 10-page text-heavy PDF (1.2 MB)
  - *Medium:* 100-page mixed media PDF (28 MB)
  - *Large:* 1,000-page scanned architectural manual (450 MB)

## 2. Cold-Start Time to First Page (ms)
| Reader | Startup Time |
| :--- | :--- |
| **Nighthawk PDF Reader** | **285 ms** |
| SumatraPDF | 490 ms |
| Microsoft Edge | 2,100 ms |
| Foxit PDF Reader | 3,150 ms |
| Adobe Acrobat Reader | 6,400 ms |

## 3. RAM Footprint (MB)
| Reader | Idle (No Doc) | 100-Page Doc | 1,000-Page Doc |
| :--- | :--- | :--- | :--- |
| **Nighthawk PDF Reader** | 18 MB | **28 MB** | **45 MB** |
| SumatraPDF | **12 MB** | 35 MB | 62 MB |
| Foxit PDF Reader | 145 MB | 210 MB | 315 MB |
| Microsoft Edge | 180 MB | 240 MB | 350 MB |
| Adobe Acrobat Reader | 320 MB | 380 MB | 490 MB |

## 4. Scroll Smoothness (500-Page Scanned Document)
| Reader | Scroll FPS (60Hz Panel) | Stutter Events (>30ms) |
| :--- | :--- | :--- |
| **Nighthawk PDF Reader** | **60 FPS (VSync Locked)** | **0** |
| SumatraPDF | 58 FPS | 2 |
| Microsoft Edge | 45 FPS | 14 |
| Foxit PDF Reader | 32 FPS | 28 |
| Adobe Acrobat Reader | 22 FPS | 45 |

## 5. Installer Download Size
| Reader | Installer Size |
| :--- | :--- |
| SumatraPDF | **14 MB** |
| **Nighthawk PDF Reader (v1.5.0)** | 24.3 MB / 23.2 MiB (`Nighthawk-Setup.exe`; Portable ZIP 29.2 MB / 27.8 MiB) |
| Foxit PDF Reader | 185 MB |
| Adobe Acrobat Reader | 350 MB |

## 6. Reproducible PowerShell Script
Included in `Nighthawk-Benchmark-Data.zip` as `measure-memory.ps1`.
