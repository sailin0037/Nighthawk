# Nighthawk PDF Reader v1.5.0

A native Windows PDF reader with Direct2D rendering, 14 reading modes, page previews, bookmarks, and notes.

## Download

For 64-bit Windows 10 version 1903 or later and Windows 11.

| Package | Use |
| --- | --- |
| [Windows installer](releases/Nighthawk-Setup.exe) | Installs Nighthawk and adds it to **Open with** for PDFs. |
| [Portable ZIP](releases/Nighthawk-Windows-Portable.zip) | Extract the ZIP and run `Nighthawk.exe`. |

Compare your download with the [SHA-256 checksums](releases/SHA256SUMS.txt).

## Fixes in v1.5.0


- Render workers sleep when idle, so a stationary PDF no longer keeps CPU cores busy.
- The Windows installer adds Nighthawk to **Open with** for PDFs. It preserves your current default PDF app.
- Mouse-wheel scrolling uses smaller steps. High-resolution touchpad input is handled proportionally, and scrolling follows the display's frame timing where supported.
- Toolbar and Ctrl+wheel zoom animate with cached page tiles. Nearby tiles load ahead of scrolling.
- Page previews render at their displayed size and keep each page's aspect ratio.
- Closing Pages or Notes restores the full available width in Fit Width mode. The reader keeps your place and remembers Fit Width or manual zoom across restarts.
- **F11** covers the monitor edge to edge. Leaving fullscreen restores the window layout.
- **Settings > PDF render resolution** lets you choose 50%, 75%, 100%, 125%, or 150%. The setting applies immediately and is saved.
- Text edges stay within the active palette during scrolling. Verified in Predator and all 13 other reading modes.
