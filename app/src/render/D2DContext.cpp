// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — D2DContext.cpp
// ═══════════════════════════════════════════════════════════════════════════════
#include "D2DContext.hpp"
#include "../utils/Log.hpp"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwrite.lib")

#define RETURN_IF_FAILED(hr) do { if (FAILED(hr)) { LOG_ERROR("HR failed: 0x%08X at %s:%d", hr, __FILE__, __LINE__); return hr; } } while(0)

namespace Nighthawk {

HRESULT D2DContext::Init(HWND hwnd) noexcept {
    m_hwnd = hwnd;
    return CreateDeviceResources(hwnd);
}

HRESULT D2DContext::CreateDeviceResources(HWND hwnd) noexcept {
    HRESULT hr = S_OK;

    // ── D2D1 Factory ──────────────────────────────────────────────────────────
    D2D1_FACTORY_OPTIONS opts = {};
#ifdef NIGHTHAWK_DEBUG
    opts.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;
#endif
    hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, __uuidof(ID2D1Factory1),
                           &opts, reinterpret_cast<void**>(m_d2dFactory.GetAddressOf()));
    RETURN_IF_FAILED(hr);

    // ── DirectWrite Factory ───────────────────────────────────────────────────
    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                             __uuidof(IDWriteFactory3),
                             reinterpret_cast<IUnknown**>(m_dwriteFactory.GetAddressOf()));
    RETURN_IF_FAILED(hr);

    // ── D3D11 Device ──────────────────────────────────────────────────────────
    UINT creationFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef NIGHTHAWK_DEBUG
    creationFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };
    D3D_FEATURE_LEVEL achievedLevel = {};

    ComPtr<ID3D11Device>        d3dDev;
    ComPtr<ID3D11DeviceContext> d3dCtx;
    hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                           creationFlags, featureLevels, ARRAYSIZE(featureLevels),
                           D3D11_SDK_VERSION, &d3dDev, &achievedLevel, &d3dCtx);
    if (FAILED(hr)) {
        // Fallback: WARP software rasterizer
        LOG_WARN("Hardware D3D11 failed (0x%08X), falling back to WARP", hr);
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
                               creationFlags, featureLevels, ARRAYSIZE(featureLevels),
                               D3D11_SDK_VERSION, &d3dDev, &achievedLevel, &d3dCtx);
        RETURN_IF_FAILED(hr);
    }

    hr = d3dDev.As(&m_d3dDevice);   RETURN_IF_FAILED(hr);
    hr = d3dCtx.As(&m_d3dCtx);     RETURN_IF_FAILED(hr);

    LOG_INFO("D3D11 feature level: 0x%04X", achievedLevel);

    // ── D2D Device from D3D ───────────────────────────────────────────────────
    {
        ComPtr<IDXGIDevice1> dxgiDevice;
        hr = m_d3dDevice.As(&dxgiDevice);  RETURN_IF_FAILED(hr);
        dxgiDevice->SetMaximumFrameLatency(1);

        hr = m_d2dFactory->CreateDevice(dxgiDevice.Get(), &m_d2dDevice);
        RETURN_IF_FAILED(hr);
    }

    // ── D2D Device Context ────────────────────────────────────────────────────
    hr = m_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_d2dCtx);
    RETURN_IF_FAILED(hr);

    m_d2dCtx->SetUnitMode(D2D1_UNIT_MODE_PIXELS);   // We work in physical pixels
    m_d2dCtx->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); // Better for dark backgrounds

    // ── Swap Chain ────────────────────────────────────────────────────────────
    {
        UINT dpiX = 96, dpiY = 96;
        // GetDpiForWindow is Win10 1607+
        UINT dpi = GetDpiForWindow(hwnd);
        dpiX = dpiY = dpi > 0 ? dpi : 96;

        RECT rc = {};
        GetClientRect(hwnd, &rc);

        m_metrics.dpiX      = dpiX;
        m_metrics.dpiY      = dpiY;
        m_metrics.dpr       = dpiX / 96.0f;
        m_metrics.invDpr    = 96.0f / static_cast<float>(dpiX);
        m_metrics.physicalW = static_cast<UINT>(rc.right);
        m_metrics.physicalH = static_cast<UINT>(rc.bottom);
        m_metrics.logicalW  = static_cast<UINT>(rc.right / m_metrics.dpr);
        m_metrics.logicalH  = static_cast<UINT>(rc.bottom / m_metrics.dpr);

        ComPtr<IDXGIAdapter> dxgiAdapter;
        ComPtr<IDXGIFactory2> dxgiFactory;
        {
            ComPtr<IDXGIDevice> dxgiDev;
            m_d3dDevice.As(&dxgiDev);
            dxgiDev->GetAdapter(&dxgiAdapter);
            dxgiAdapter->GetParent(IID_PPV_ARGS(&dxgiFactory));
        }

        DXGI_SWAP_CHAIN_DESC1 scd = {};
        scd.Width             = m_metrics.physicalW;
        scd.Height            = m_metrics.physicalH;
        scd.Format            = DXGI_FORMAT_B8G8R8A8_UNORM;
        scd.SampleDesc.Count  = 1;
        scd.BufferUsage       = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        scd.BufferCount       = 2;
        scd.SwapEffect        = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        scd.AlphaMode         = DXGI_ALPHA_MODE_IGNORE;
        scd.Flags             = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

        hr = dxgiFactory->CreateSwapChainForHwnd(
            m_d3dDevice.Get(), hwnd, &scd, nullptr, nullptr, &m_swapChain);
        if (FAILED(hr)) {
            // Keep the timer-based path for drivers without a waitable swap chain.
            scd.Flags = 0;
            hr = dxgiFactory->CreateSwapChainForHwnd(
                m_d3dDevice.Get(), hwnd, &scd, nullptr, nullptr, &m_swapChain);
            RETURN_IF_FAILED(hr);
        }

        m_swapChainFlags = scd.Flags;
        if (scd.Flags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) {
            ComPtr<IDXGISwapChain2> pacedChain;
            if (SUCCEEDED(m_swapChain.As(&pacedChain))) {
                pacedChain->SetMaximumFrameLatency(1);
                m_frameReady = pacedChain->GetFrameLatencyWaitableObject();
            }
        }

        // Prevent DXGI from intercepting Alt+Enter
        dxgiFactory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    }

    hr = CreateSwapChainResources();
    RETURN_IF_FAILED(hr);

    m_brushCache.Init(m_d2dCtx.Get());

    LOG_INFO("D2DContext initialized (DPR=%.2f, %ux%u physical)",
             m_metrics.dpr, m_metrics.physicalW, m_metrics.physicalH);
    return S_OK;
}

HRESULT D2DContext::CreateSwapChainResources() noexcept {
    HRESULT hr = S_OK;

    // Get back buffer as DXGI surface
    ComPtr<IDXGISurface> backBuffer;
    hr = m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    RETURN_IF_FAILED(hr);

    // Create D2D bitmap targeting it
    D2D1_BITMAP_PROPERTIES1 bmpProps = {};
    bmpProps.pixelFormat.format    = DXGI_FORMAT_B8G8R8A8_UNORM;
    bmpProps.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
    bmpProps.dpiX                  = static_cast<float>(m_metrics.dpiX);
    bmpProps.dpiY                  = static_cast<float>(m_metrics.dpiY);
    bmpProps.bitmapOptions         = D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;

    hr = m_d2dCtx->CreateBitmapFromDxgiSurface(backBuffer.Get(), &bmpProps, &m_targetBitmap);
    RETURN_IF_FAILED(hr);

    m_d2dCtx->SetTarget(m_targetBitmap.Get());
    return S_OK;
}

HRESULT D2DContext::BeginFrame() noexcept {
    m_d2dCtx->BeginDraw();
    m_d2dCtx->SetTransform(D2D1::Matrix3x2F::Identity());
    m_d2dCtx->Clear(Theme::BG_APP);
    return S_OK;
}

HRESULT D2DContext::EndFrame() noexcept {
    HRESULT hr = m_d2dCtx->EndDraw();
    if (FAILED(hr)) {
        LOG_ERROR("EndDraw failed: 0x%08X", hr);
        if (hr == D2DERR_RECREATE_TARGET) {
            LOG_WARN("D2D device lost, need recreation");
        }
        return hr;
    }

    hr = m_swapChain->Present(1, 0);
    return hr;
}

HRESULT D2DContext::OnResize(UINT physicalW, UINT physicalH) noexcept {
    if (!m_swapChain) return S_OK;
    if (physicalW == 0 || physicalH == 0) return S_OK;

    m_metrics.physicalW = physicalW;
    m_metrics.physicalH = physicalH;
    m_metrics.logicalW  = static_cast<UINT>(physicalW / m_metrics.dpr);
    m_metrics.logicalH  = static_cast<UINT>(physicalH / m_metrics.dpr);

    // Release D2D target before resize
    m_brushCache.Release();
    m_d2dCtx->SetTarget(nullptr);
    m_targetBitmap.Reset();

    HRESULT hr = m_swapChain->ResizeBuffers(
        0, m_metrics.physicalW, m_metrics.physicalH,
        DXGI_FORMAT_UNKNOWN, m_swapChainFlags);
    RETURN_IF_FAILED(hr);

    hr = CreateSwapChainResources();
    m_brushCache.Init(m_d2dCtx.Get());
    return hr;
}

void D2DContext::OnDpiChanged(UINT dpiX, UINT dpiY,
                              UINT logicalW, UINT logicalH) noexcept {
    m_metrics.dpiX   = dpiX;
    m_metrics.dpiY   = dpiY;
    m_metrics.dpr    = dpiX / 96.0f;
    m_metrics.invDpr = 96.0f / static_cast<float>(dpiX);

    // Update DPI on D2D context (not strictly needed in pixel-unit mode, but correct)
    m_d2dCtx->SetDpi(static_cast<float>(dpiX), static_cast<float>(dpiY));

    OnResize(logicalW, logicalH);

    LOG_INFO("DPI changed: %u (%ux%u logical)", dpiX, logicalW, logicalH);
}

HRESULT D2DContext::GetTextFormat(float size, DWRITE_FONT_WEIGHT weight,
                                  IDWriteTextFormat** ppFmt) noexcept {
    if (!ppFmt) return E_INVALIDARG;

    float dpr = (m_metrics.dpr > 0.0f) ? m_metrics.dpr : 1.0f;
    float scaledSize = size * dpr;

    HRESULT hr = m_dwriteFactory->CreateTextFormat(
        Theme::FONT_FAMILY_PRIMARY,
        nullptr,
        weight,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        scaledSize,
        L"en-us",
        ppFmt);

    if (FAILED(hr)) {
        // Fallback font
        hr = m_dwriteFactory->CreateTextFormat(
            Theme::FONT_FAMILY_FALLBACK,
            nullptr, weight,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            scaledSize, L"en-us", ppFmt);
    }
    return hr;
}

HRESULT D2DContext::GetIconFormat(float size, IDWriteTextFormat** ppFmt) noexcept {
    if (!ppFmt) return E_INVALIDARG;

    float dpr = (m_metrics.dpr > 0.0f) ? m_metrics.dpr : 1.0f;
    float scaledSize = size * dpr;

    HRESULT hr = m_dwriteFactory->CreateTextFormat(
        Theme::FONT_FAMILY_ICON,
        nullptr,
        DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        scaledSize,
        L"en-us",
        ppFmt);

    if (FAILED(hr)) {
        hr = m_dwriteFactory->CreateTextFormat(
            Theme::FONT_FAMILY_ICON_FB,
            nullptr,
            DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            scaledSize,
            L"en-us",
            ppFmt);
    }
    return hr;
}

void D2DContext::ReleaseResources() noexcept {
    m_brushCache.Release();
    m_d2dCtx->SetTarget(nullptr);
    m_targetBitmap.Reset();
    if (m_frameReady) {
        CloseHandle(m_frameReady);
        m_frameReady = nullptr;
    }
    m_swapChain.Reset();
    m_d2dCtx.Reset();
    m_d2dDevice.Reset();
    m_d3dCtx.Reset();
    m_d3dDevice.Reset();
    m_d2dFactory.Reset();
    m_dwriteFactory.Reset();
}

} // namespace Nighthawk
