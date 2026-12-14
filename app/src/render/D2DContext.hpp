#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — D2DContext.hpp
// Direct3D 11 → DXGI Swap Chain → Direct2D Device Context pipeline.
// Handles DPI-aware rendering, resize, frame timing.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <d2d1_1.h>
#include <d2d1_1helper.h>
#include <d3d11_1.h>
#include <dxgi1_3.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <wrl/client.h>

#include "Theme.hpp"
#include "../utils/Log.hpp"
#include "../utils/Math.hpp"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")

using Microsoft::WRL::ComPtr;

namespace Nighthawk {

struct DisplayMetrics {
    UINT  dpiX         = 96;
    UINT  dpiY         = 96;
    float dpr          = 1.0f;  // dpi / 96.0f
    float invDpr       = 1.0f;  // 1.0f / dpr
    UINT  physicalW    = 0;
    UINT  physicalH    = 0;
    UINT  logicalW     = 0;
    UINT  logicalH     = 0;
};

// ── BrushCache — reuses solid color brushes to avoid per-frame alloc ──────────
class BrushCache {
    static constexpr int MAX_BRUSHES = 64;

    struct Entry {
        D2D1_COLOR_F       color = {};
        ID2D1SolidColorBrush* brush = nullptr;
        bool               valid = false;
    };

    Entry m_cache[MAX_BRUSHES] = {};
    ID2D1DeviceContext* m_ctx  = nullptr;
    int m_count = 0;

public:
    void Init(ID2D1DeviceContext* ctx) noexcept { m_ctx = ctx; m_count = 0; }

    void Release() noexcept {
        for (int i = 0; i < m_count; ++i) {
            if (m_cache[i].brush) { m_cache[i].brush->Release(); m_cache[i].brush = nullptr; }
            m_cache[i].valid = false;
        }
        m_count = 0;
    }

    // Returns a cached brush for the given color (creates if missing).
    // MUST only be called between BeginDraw / EndDraw.
    ID2D1SolidColorBrush* Get(D2D1_COLOR_F color) noexcept {
        // Linear search — small cache, cache-friendly
        for (int i = 0; i < m_count; ++i) {
            auto& e = m_cache[i];
            if (e.valid &&
                e.color.r == color.r && e.color.g == color.g &&
                e.color.b == color.b && e.color.a == color.a) {
                return e.brush;
            }
        }
        // Create new
        if (m_count < MAX_BRUSHES && m_ctx) {
            Entry& e = m_cache[m_count++];
            e.color = color;
            e.valid = true;
            m_ctx->CreateSolidColorBrush(color, &e.brush);
            return e.brush;
        }
        return nullptr;
    }
};

// ── D2DContext ─────────────────────────────────────────────────────────────────
class D2DContext {
public:
    D2DContext() noexcept = default;
    ~D2DContext()         { ReleaseResources(); }

    D2DContext(const D2DContext&)            = delete;
    D2DContext& operator=(const D2DContext&) = delete;

    // ── Initialization ──────────────────────────────────────────────────────
    HRESULT Init(HWND hwnd) noexcept;
    void    ReleaseResources() noexcept;

    // ── Frame ───────────────────────────────────────────────────────────────
    HRESULT BeginFrame() noexcept;
    HRESULT EndFrame()   noexcept;   // Present
    [[nodiscard]] HANDLE FrameReadyEvent() const noexcept { return m_frameReady; }

    // ── DPI / Resize ────────────────────────────────────────────────────────
    HRESULT OnResize(UINT physicalW, UINT physicalH) noexcept;
    void    OnDpiChanged(UINT dpiX, UINT dpiY, UINT physicalW, UINT physicalH) noexcept;

    // ── Coordinate helpers ──────────────────────────────────────────────────
    [[nodiscard]] D2D1_POINT_2F LogicalToDevice(D2D1_POINT_2F p) const noexcept {
        return { p.x * m_metrics.dpr, p.y * m_metrics.dpr };
    }
    [[nodiscard]] D2D1_POINT_2F DeviceToLogical(D2D1_POINT_2F p) const noexcept {
        return { p.x * m_metrics.invDpr, p.y * m_metrics.invDpr };
    }
    [[nodiscard]] D2D1_RECT_F LogicalToDeviceRect(D2D1_RECT_F r) const noexcept {
        float dpr = m_metrics.dpr;
        return { r.left * dpr, r.top * dpr, r.right * dpr, r.bottom * dpr };
    }

    // ── Accessors ───────────────────────────────────────────────────────────
    [[nodiscard]] ID2D1DeviceContext* Ctx()         const noexcept { return m_d2dCtx.Get(); }
    [[nodiscard]] ID2D1Factory1*      Factory()     const noexcept { return m_d2dFactory.Get(); }
    [[nodiscard]] IDWriteFactory3*    DWrite()      const noexcept { return m_dwriteFactory.Get(); }
    [[nodiscard]] const DisplayMetrics& Metrics()   const noexcept { return m_metrics; }
    [[nodiscard]] BrushCache&         Brushes()           noexcept { return m_brushCache; }
    [[nodiscard]] bool IsValid()                    const noexcept { return m_d2dCtx != nullptr; }

    // ── Text format helpers ──────────────────────────────────────────────────
    HRESULT GetTextFormat(float size, DWRITE_FONT_WEIGHT weight,
                          IDWriteTextFormat** ppFmt) noexcept;
    HRESULT GetIconFormat(float size, IDWriteTextFormat** ppFmt) noexcept;

private:
    HRESULT CreateDeviceResources(HWND hwnd) noexcept;
    HRESULT CreateSwapChainResources()       noexcept;

    // D3D / DXGI
    ComPtr<ID3D11Device1>        m_d3dDevice;
    ComPtr<ID3D11DeviceContext1> m_d3dCtx;
    ComPtr<IDXGISwapChain1>      m_swapChain;
    HANDLE                       m_frameReady = nullptr;
    UINT                         m_swapChainFlags = 0;

    // D2D
    ComPtr<ID2D1Factory1>        m_d2dFactory;
    ComPtr<ID2D1Device>          m_d2dDevice;
    ComPtr<ID2D1DeviceContext>   m_d2dCtx;
    ComPtr<ID2D1Bitmap1>         m_targetBitmap;

    // DirectWrite
    ComPtr<IDWriteFactory3>      m_dwriteFactory;

    DisplayMetrics               m_metrics;
    BrushCache                   m_brushCache;
    HWND                         m_hwnd = nullptr;
};

} // namespace Nighthawk
