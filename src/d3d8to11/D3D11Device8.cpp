#include "D3D11Device8.h"
#include "Direct3D8.h"
#include "../core/Config.h"
#include "../core/Logger.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace vcdx11 {

namespace {

Direct3DDevice8_11* g_activeDevice = nullptr;

inline void SetIdentityMatrix(D3DMATRIX& m) {
    std::memset(&m, 0, sizeof(m));
    m._11 = 1.0f; m._22 = 1.0f; m._33 = 1.0f; m._44 = 1.0f;
}

inline void MultiplyMatrix(const D3DMATRIX& a, const D3DMATRIX& b, D3DMATRIX& out) {
    D3DMATRIX r{};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] +
                        a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
        }
    }
    out = r;
}

inline void ComputeUpper3x3InvTranspose(const D3DMATRIX& m, float out[16]) {
    const float a = m._11, b = m._12, c = m._13;
    const float d = m._21, e = m._22, f = m._23;
    const float g = m._31, h = m._32, i = m._33;

    const float c00 =  (e * i - f * h);
    const float c01 = -(d * i - f * g);
    const float c02 =  (d * h - e * g);

    const float c10 = -(b * i - c * h);
    const float c11 =  (a * i - c * g);
    const float c12 = -(a * h - b * g);

    const float c20 =  (b * f - c * e);
    const float c21 = -(a * f - c * d);
    const float c22 =  (a * e - b * d);

    const float det = a * c00 + b * c01 + c * c02;
    std::memset(out, 0, sizeof(float) * 16);
    if (std::fabs(det) > 1e-8f) {
        const float inv = 1.0f / det;
        out[0]  = c00 * inv; out[1]  = c01 * inv; out[2]  = c02 * inv;
        out[4]  = c10 * inv; out[5]  = c11 * inv; out[6]  = c12 * inv;
        out[8]  = c20 * inv; out[9]  = c21 * inv; out[10] = c22 * inv;
        out[15] = 1.0f;
    } else {
        std::memcpy(out, &m, sizeof(float) * 16);
    }
}

inline void UnpackD3DColor(D3DCOLOR c, float out[4]) {
    out[0] = ((c >> 16) & 0xFFu) / 255.0f;
    out[1] = ((c >>  8) & 0xFFu) / 255.0f;
    out[2] = ((c >>  0) & 0xFFu) / 255.0f;
    out[3] = ((c >> 24) & 0xFFu) / 255.0f;
}

inline float BitsToFloat(DWORD v) {
    float f = 0.0f;
    std::memcpy(&f, &v, sizeof(float));
    return f;
}

inline uint32_t PrimToVertexCount(D3DPRIMITIVETYPE pt, uint32_t primCount) {
    switch (pt) {
        case D3DPT_POINTLIST:     return primCount;
        case D3DPT_LINELIST:      return primCount * 2u;
        case D3DPT_LINESTRIP:     return primCount + 1u;
        case D3DPT_TRIANGLELIST:  return primCount * 3u;
        case D3DPT_TRIANGLESTRIP: return primCount + 2u;
        case D3DPT_TRIANGLEFAN:   return primCount + 2u;
        default:                  return 0;
    }
}

inline D3D11_PRIMITIVE_TOPOLOGY ToD3D11Topology(D3DPRIMITIVETYPE pt) {
    switch (pt) {
        case D3DPT_POINTLIST:     return D3D11_PRIMITIVE_TOPOLOGY_POINTLIST;
        case D3DPT_LINELIST:      return D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
        case D3DPT_LINESTRIP:     return D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP;
        case D3DPT_TRIANGLELIST:  return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
        case D3DPT_TRIANGLESTRIP: return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
        case D3DPT_TRIANGLEFAN:   return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
        default:                  return D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    }
}

bool InvertMat4(const float m[16], float invOut[16]) {
    float inv[16];
    inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
    inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];

    float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if (std::fabs(det) < 1e-12f) return false;
    det = 1.0f / det;
    for (int i = 0; i < 16; ++i) invOut[i] = inv[i] * det;
    return true;
}

} // namespace

Direct3DDevice8_11* Direct3DDevice8_11::GetActiveDevice() {
    return g_activeDevice;
}

Direct3DDevice8_11::Direct3DDevice8_11(Direct3D8_11* parentD3D, UINT adapter, D3DDEVTYPE devType,
                                       HWND focusWnd, DWORD behaviorFlags)
    : m_parentD3D(parentD3D)
    , m_adapter(adapter)
    , m_devType(devType)
    , m_focusWnd(focusWnd)
    , m_behaviorFlags(behaviorFlags) {
    if (m_parentD3D) m_parentD3D->AddRef();
    m_palettes.resize(MAX_PALETTES * 256u);
    for (uint32_t i = 0; i < 256; ++i) {
        m_gammaRamp.red[i] = static_cast<WORD>(i * 257);
        m_gammaRamp.green[i] = static_cast<WORD>(i * 257);
        m_gammaRamp.blue[i] = static_cast<WORD>(i * 257);
    }
    QueryPerformanceFrequency(&m_qpcFreq);
    QueryPerformanceCounter(&m_lastTelemetryQpc);
}

Direct3DDevice8_11::~Direct3DDevice8_11() {
    Shutdown();
    if (m_parentD3D) {
        m_parentD3D->Release();
        m_parentD3D = nullptr;
    }
}

void Direct3DDevice8_11::InitDefaultRenderStates() {
    std::memset(m_renderStates, 0, sizeof(m_renderStates));
    m_renderStates[D3DRS_ZENABLE]                  = m_pp.EnableAutoDepthStencil ? D3DZB_TRUE : D3DZB_FALSE;
    m_renderStates[D3DRS_FILLMODE]                 = D3DFILL_SOLID;
    m_renderStates[D3DRS_SHADEMODE]                = D3DSHADE_GOURAUD;
    m_renderStates[D3DRS_ZWRITEENABLE]             = TRUE;
    m_renderStates[D3DRS_ALPHATESTENABLE]          = FALSE;
    m_renderStates[D3DRS_LASTPIXEL]                = TRUE;
    m_renderStates[D3DRS_SRCBLEND]                 = D3DBLEND_ONE;
    m_renderStates[D3DRS_DESTBLEND]                = D3DBLEND_ZERO;
    m_renderStates[D3DRS_CULLMODE]                 = D3DCULL_CCW;
    m_renderStates[D3DRS_ZFUNC]                    = D3DCMP_LESSEQUAL;
    m_renderStates[D3DRS_ALPHAREF]                 = 0;
    m_renderStates[D3DRS_ALPHAFUNC]                = D3DCMP_ALWAYS;
    m_renderStates[D3DRS_DITHERENABLE]             = FALSE;
    m_renderStates[D3DRS_ALPHABLENDENABLE]         = FALSE;
    m_renderStates[D3DRS_FOGENABLE]                = FALSE;
    m_renderStates[D3DRS_SPECULARENABLE]           = FALSE;
    m_renderStates[D3DRS_FOGCOLOR]                 = 0;
    m_renderStates[D3DRS_FOGTABLEMODE]             = D3DFOG_NONE;
    m_renderStates[D3DRS_FOGSTART]                 = 0;
    {
        float one = 1.0f;
        std::memcpy(&m_renderStates[D3DRS_FOGEND], &one, sizeof(float));
        std::memcpy(&m_renderStates[D3DRS_FOGDENSITY], &one, sizeof(float));
    }
    m_renderStates[VCD3DRS_ZBIAS]                  = 0;
    m_renderStates[D3DRS_RANGEFOGENABLE]           = FALSE;
    m_renderStates[D3DRS_STENCILENABLE]            = FALSE;
    m_renderStates[D3DRS_TEXTUREFACTOR]            = 0xFFFFFFFFu;
    m_renderStates[D3DRS_CLIPPING]                 = TRUE;
    m_renderStates[D3DRS_LIGHTING]                 = TRUE;
    m_renderStates[D3DRS_AMBIENT]                  = 0;
    m_renderStates[D3DRS_FOGVERTEXMODE]            = D3DFOG_NONE;
    m_renderStates[D3DRS_COLORVERTEX]              = TRUE;
    m_renderStates[D3DRS_LOCALVIEWER]              = TRUE;
    m_renderStates[D3DRS_NORMALIZENORMALS]         = FALSE;
    m_renderStates[D3DRS_DIFFUSEMATERIALSOURCE]    = D3DMCS_COLOR1;
    m_renderStates[D3DRS_SPECULARMATERIALSOURCE]   = D3DMCS_COLOR2;
    m_renderStates[D3DRS_AMBIENTMATERIALSOURCE]    = D3DMCS_MATERIAL;
    m_renderStates[D3DRS_EMISSIVEMATERIALSOURCE]   = D3DMCS_MATERIAL;
    m_renderStates[D3DRS_VERTEXBLEND]              = D3DVBF_DISABLE;
    m_renderStates[D3DRS_INDEXEDVERTEXBLENDENABLE] = FALSE;
    m_renderStates[D3DRS_COLORWRITEENABLE]         = 0x0Fu;
    m_renderStates[D3DRS_BLENDOP]                  = D3DBLENDOP_ADD;

    std::memset(m_tss, 0, sizeof(m_tss));
    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        m_tss[s][D3DTSS_COLOROP]               = (s == 0) ? D3DTOP_MODULATE : D3DTOP_DISABLE;
        m_tss[s][D3DTSS_COLORARG1]             = D3DTA_TEXTURE;
        m_tss[s][D3DTSS_COLORARG2]             = D3DTA_CURRENT;
        m_tss[s][D3DTSS_ALPHAOP]               = (s == 0) ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE;
        m_tss[s][D3DTSS_ALPHAARG1]             = D3DTA_TEXTURE;
        m_tss[s][D3DTSS_ALPHAARG2]             = D3DTA_CURRENT;
        m_tss[s][D3DTSS_TEXCOORDINDEX]         = s;
        m_tss[s][VCD3DTSS_ADDRESSU]            = D3DTADDRESS_WRAP;
        m_tss[s][VCD3DTSS_ADDRESSV]            = D3DTADDRESS_WRAP;
        m_tss[s][VCD3DTSS_ADDRESSW]            = D3DTADDRESS_WRAP;
        m_tss[s][VCD3DTSS_BORDERCOLOR]         = 0;
        m_tss[s][VCD3DTSS_MAGFILTER]           = D3DTEXF_POINT;
        m_tss[s][VCD3DTSS_MINFILTER]           = D3DTEXF_POINT;
        m_tss[s][VCD3DTSS_MIPFILTER]           = D3DTEXF_NONE;
        m_tss[s][VCD3DTSS_MIPMAPLODBIAS]       = 0;
        m_tss[s][VCD3DTSS_MAXMIPLEVEL]         = 0;
        m_tss[s][VCD3DTSS_MAXANISOTROPY]       = 1;
        m_tss[s][D3DTSS_TEXTURETRANSFORMFLAGS] = D3DTTFF_DISABLE;
        m_tss[s][D3DTSS_COLORARG0]             = D3DTA_CURRENT;
        m_tss[s][D3DTSS_ALPHAARG0]             = D3DTA_CURRENT;
        m_tss[s][D3DTSS_RESULTARG]             = D3DTA_CURRENT;
        SetIdentityMatrix(m_texMat[s]);
    }

    SetIdentityMatrix(m_viewMat);
    SetIdentityMatrix(m_projMat);
    for (uint32_t i = 0; i < MAX_WORLD_MATS; ++i) SetIdentityMatrix(m_worldMats[i]);

    std::memset(&m_material, 0, sizeof(m_material));
    m_material.Diffuse = { 1.0f, 1.0f, 1.0f, 1.0f };
    m_material.Ambient = { 1.0f, 1.0f, 1.0f, 1.0f };

    std::memset(m_lights, 0, sizeof(m_lights));
    std::memset(m_lightEnabled, 0, sizeof(m_lightEnabled));
    m_currentFvf = D3DFVF_XYZ;
}

bool Direct3DDevice8_11::Initialize(const D3DPRESENT_PARAMETERS8& pp) {
    m_pp = pp;
    m_deviceWnd = pp.hDeviceWindow ? pp.hDeviceWindow : m_focusWnd;

    uint32_t width = pp.BackBufferWidth;
    uint32_t height = pp.BackBufferHeight;
    if (width == 0 || height == 0) {
        RECT rc{};
        if (m_deviceWnd && GetClientRect(m_deviceWnd, &rc)) {
            width = std::max<uint32_t>(1u, static_cast<uint32_t>(rc.right - rc.left));
            height = std::max<uint32_t>(1u, static_cast<uint32_t>(rc.bottom - rc.top));
        } else {
            width = 1280;
            height = 720;
        }
    }
    m_pp.BackBufferWidth = width;
    m_pp.BackBufferHeight = height;

    // Borderless fullscreen conversion (prevents Alt+Tab device loss & enables clean capture)
    const bool useBorderless = (!pp.Windowed && g_cfg.borderlessFullscreen);
    if (useBorderless && m_deviceWnd) {
        HMONITOR mon = MonitorFromWindow(m_deviceWnd, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        int monX = 0, monY = 0;
        if (GetMonitorInfoA(mon, &mi)) {
            monX = mi.rcMonitor.left;
            monY = mi.rcMonitor.top;
        }
        LONG style = GetWindowLongA(m_deviceWnd, GWL_STYLE);
        style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
        style |= WS_POPUP | WS_VISIBLE;
        SetWindowLongA(m_deviceWnd, GWL_STYLE, style);
        LONG exStyle = GetWindowLongA(m_deviceWnd, GWL_EXSTYLE);
        exStyle &= ~(WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE | WS_EX_WINDOWEDGE);
        SetWindowLongA(m_deviceWnd, GWL_EXSTYLE, exStyle);
        SetWindowPos(m_deviceWnd, HWND_TOP, monX, monY, static_cast<int>(width), static_cast<int>(height),
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
        Logger::Log("Window dressed as borderless fullscreen %ux%u at (%d,%d)", width, height, monX, monY);
    }

    DXGI_SWAP_CHAIN_DESC scd{};
    scd.BufferDesc.Width = width;
    scd.BufferDesc.Height = height;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator = pp.FullScreen_RefreshRateInHz ? pp.FullScreen_RefreshRateInHz : 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.SampleDesc.Count = 1;
    scd.SampleDesc.Quality = 0;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT | DXGI_USAGE_SHADER_INPUT;
    scd.BufferCount = 2;
    scd.OutputWindow = m_deviceWnd;
    scd.Windowed = (pp.Windowed || useBorderless) ? TRUE : FALSE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    scd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

    IDXGIAdapter1* dxgiAdapter = m_parentD3D ? m_parentD3D->GetDXGIAdapter(m_adapter) : nullptr;
    const D3D_DRIVER_TYPE driverType = dxgiAdapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE;
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL achieved = D3D_FEATURE_LEVEL_11_0;
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        dxgiAdapter,
        driverType,
        nullptr,
        flags,
        levels,
        static_cast<UINT>(sizeof(levels) / sizeof(levels[0])),
        D3D11_SDK_VERSION,
        &scd,
        &m_swapChain,
        &m_dev11,
        &achieved,
        &m_ctx11);

    if (FAILED(hr)) {
        // Fallback requesting only 11_0
        const D3D_FEATURE_LEVEL lvl11[] = { D3D_FEATURE_LEVEL_11_0 };
        hr = D3D11CreateDeviceAndSwapChain(
            dxgiAdapter, driverType, nullptr, flags, lvl11, 1, D3D11_SDK_VERSION,
            &scd, &m_swapChain, &m_dev11, &achieved, &m_ctx11);
    }
    if (FAILED(hr) || !m_dev11 || !m_ctx11 || !m_swapChain) {
        Logger::Log("ERROR: D3D11CreateDeviceAndSwapChain failed hr=0x%08X (%ux%u)",
            static_cast<uint32_t>(hr), width, height);
        return false;
    }

    // Prevent DXGI Alt+Enter hijack & reduce frame latency to 1
    IDXGIFactory* factory = nullptr;
    if (SUCCEEDED(m_swapChain->GetParent(__uuidof(IDXGIFactory), reinterpret_cast<void**>(&factory))) && factory) {
        factory->MakeWindowAssociation(m_deviceWnd, DXGI_MWA_NO_ALT_ENTER);
        factory->Release();
    }
    IDXGIDevice1* dxgiDev1 = nullptr;
    if (SUCCEEDED(m_dev11->QueryInterface(__uuidof(IDXGIDevice1), reinterpret_cast<void**>(&dxgiDev1))) && dxgiDev1) {
        dxgiDev1->SetMaximumFrameLatency(1);
        dxgiDev1->Release();
    }

    if (!CreateSwapChainResources(width, height, pp.EnableAutoDepthStencil ? pp.AutoDepthStencilFormat : D3DFMT_D24S8)) {
        return false;
    }
    if (!CreateConstantBuffersAndPalette()) {
        return false;
    }
    if (!m_stateCache.Init(m_dev11)) {
        return false;
    }
    if (!m_ring.Init(m_dev11)) {
        return false;
    }

    InitDefaultRenderStates();

    m_viewport.X = 0;
    m_viewport.Y = 0;
    m_viewport.Width = width;
    m_viewport.Height = height;
    m_viewport.MinZ = 0.0f;
    m_viewport.MaxZ = 1.0f;

    BindActiveRenderTargets();
    InvalidateCachedPipeline();

    g_activeDevice = this;
    Logger::Log("Direct3DDevice8_11 created: %ux%u | FL=0x%X | Windowed=%d Borderless=%d | BackBuf=R8G8B8A8_UNORM | Depth=R32_TYPELESS(D32F/R32F SRV)",
        width, height, static_cast<uint32_t>(achieved), pp.Windowed ? 1 : 0, useBorderless ? 1 : 0);
    Logger::LogProcessMemoryDiagnostics();
    return true;
}

bool Direct3DDevice8_11::CreateSwapChainResources(uint32_t width, uint32_t height, D3DFORMAT depthFmt) {
    HRESULT hr = m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&m_backBufferTex));
    if (FAILED(hr) || !m_backBufferTex) {
        Logger::Log("ERROR: SwapChain::GetBuffer(0) failed hr=0x%08X", static_cast<uint32_t>(hr));
        return false;
    }

    hr = m_dev11->CreateRenderTargetView(m_backBufferTex, nullptr, &m_backBufferRTV);
    if (FAILED(hr) || !m_backBufferRTV) {
        Logger::Log("ERROR: CreateRenderTargetView(backbuffer) failed hr=0x%08X", static_cast<uint32_t>(hr));
        return false;
    }

    // Hardware R32_TYPELESS depth buffer -> D32_FLOAT DSV + R32_FLOAT SRV (ready for Phase 2 deferred!)
    D3D11_TEXTURE2D_DESC ddesc{};
    ddesc.Width = width;
    ddesc.Height = height;
    ddesc.MipLevels = 1;
    ddesc.ArraySize = 1;
    ddesc.Format = DXGI_FORMAT_R32_TYPELESS;
    ddesc.SampleDesc.Count = 1;
    ddesc.Usage = D3D11_USAGE_DEFAULT;
    ddesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

    hr = m_dev11->CreateTexture2D(&ddesc, nullptr, &m_depthTex);
    if (FAILED(hr) || !m_depthTex) {
        Logger::Log("ERROR: CreateTexture2D(R32_TYPELESS depth %ux%u) failed hr=0x%08X", width, height, static_cast<uint32_t>(hr));
        return false;
    }

    D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
    dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    hr = m_dev11->CreateDepthStencilView(m_depthTex, &dsvDesc, &m_depthDSV);
    if (FAILED(hr) || !m_depthDSV) {
        Logger::Log("ERROR: CreateDepthStencilView(D32_FLOAT) failed hr=0x%08X", static_cast<uint32_t>(hr));
        return false;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    hr = m_dev11->CreateShaderResourceView(m_depthTex, &srvDesc, &m_depthSRV);
    if (FAILED(hr) || !m_depthSRV) {
        Logger::Log("ERROR: CreateShaderResourceView(R32_FLOAT depth) failed hr=0x%08X", static_cast<uint32_t>(hr));
        return false;
    }

    if (!m_backBufferSurf) {
        m_backBufferSurf = new Direct3DSurface8_11(this, Direct3DSurface8_11::Kind::BackBuffer,
            width, height, D3DFMT_X8R8G8B8, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT,
            m_backBufferTex, m_backBufferRTV, nullptr, nullptr);
    } else {
        m_backBufferSurf->UpdateBackBufferBinding(width, height, m_backBufferTex, m_backBufferRTV);
    }

    if (!m_depthStencilSurf) {
        m_depthStencilSurf = new Direct3DSurface8_11(this, Direct3DSurface8_11::Kind::DepthStencil,
            width, height, depthFmt != D3DFMT_UNKNOWN ? depthFmt : D3DFMT_D24S8,
            D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT,
            m_depthTex, nullptr, m_depthDSV, m_depthSRV);
    } else {
        m_depthStencilSurf->UpdateDepthBinding(width, height, m_depthTex, m_depthDSV, m_depthSRV);
    }

    if (m_currentRT) { m_currentRT->Release(); m_currentRT = nullptr; }
    if (m_currentDS) { m_currentDS->Release(); m_currentDS = nullptr; }
    m_currentRT = m_backBufferSurf;
    m_currentRT->AddRef();
    m_currentDS = m_depthStencilSurf;
    m_currentDS->AddRef();

    return true;
}

void Direct3DDevice8_11::ReleaseSwapChainResources() {
    if (m_ctx11) {
        m_ctx11->OMSetRenderTargets(0, nullptr, nullptr);
    }
    if (m_backBufferSurf) m_backBufferSurf->ReleaseD3D11Views();
    if (m_depthStencilSurf) m_depthStencilSurf->ReleaseD3D11Views();

    if (m_depthSRV)      { m_depthSRV->Release();      m_depthSRV = nullptr; }
    if (m_depthDSV)      { m_depthDSV->Release();      m_depthDSV = nullptr; }
    if (m_depthTex)      { m_depthTex->Release();      m_depthTex = nullptr; }
    if (m_backBufferRTV) { m_backBufferRTV->Release(); m_backBufferRTV = nullptr; }
    if (m_backBufferTex) { m_backBufferTex->Release(); m_backBufferTex = nullptr; }
}

bool Direct3DDevice8_11::CreateConstantBuffersAndPalette() {
    auto makeCB = [this](uint32_t bytes, ID3D11Buffer** out) -> bool {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = (bytes + 15u) & ~15u;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        return SUCCEEDED(m_dev11->CreateBuffer(&desc, nullptr, out));
    };

    if (!makeCB(sizeof(CbSceneData), &m_cbScene) ||
        !makeCB(sizeof(CbModelData), &m_cbModel) ||
        !makeCB(sizeof(CbPixelData), &m_cbPixel) ||
        !makeCB(sizeof(CbStagesData), &m_cbStages) ||
        !makeCB(sizeof(CbBonesData), &m_cbBones)) {
        Logger::Log("ERROR: Failed to create constant buffers");
        return false;
    }

    // 256 x 1024 RGBA8 palette atlas for D3DFMT_P8 textures
    D3D11_TEXTURE2D_DESC pdesc{};
    pdesc.Width = 256;
    pdesc.Height = MAX_PALETTES;
    pdesc.MipLevels = 1;
    pdesc.ArraySize = 1;
    pdesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    pdesc.SampleDesc.Count = 1;
    pdesc.Usage = D3D11_USAGE_DEFAULT;
    pdesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(m_dev11->CreateTexture2D(&pdesc, nullptr, &m_paletteTex)) ||
        FAILED(m_dev11->CreateShaderResourceView(m_paletteTex, nullptr, &m_paletteSRV))) {
        Logger::Log("ERROR: Failed to create P8 palette atlas texture");
        return false;
    }
    return true;
}

void Direct3DDevice8_11::Shutdown() {
    if (g_activeDevice == this) g_activeDevice = nullptr;

    for (auto& kv : m_stateBlocks) {
        for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
            if (kv.second.textures[s]) { kv.second.textures[s]->Release(); kv.second.textures[s] = nullptr; }
        }
    }
    m_stateBlocks.clear();

    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        if (m_boundTextures[s]) { m_boundTextures[s]->Release(); m_boundTextures[s] = nullptr; }
    }
    if (m_streamVB)    { m_streamVB->Release();    m_streamVB = nullptr; }
    if (m_indexBuffer) { m_indexBuffer->Release(); m_indexBuffer = nullptr; }
    if (m_currentRT)   { m_currentRT->Release();   m_currentRT = nullptr; }
    if (m_currentDS)   { m_currentDS->Release();   m_currentDS = nullptr; }

    ReleaseSwapChainResources();
    if (m_backBufferSurf)   { m_backBufferSurf->Release();   m_backBufferSurf = nullptr; }
    if (m_depthStencilSurf) { m_depthStencilSurf->Release(); m_depthStencilSurf = nullptr; }

    if (m_paletteSRV) { m_paletteSRV->Release(); m_paletteSRV = nullptr; }
    if (m_paletteTex) { m_paletteTex->Release(); m_paletteTex = nullptr; }
    if (m_cbBones)    { m_cbBones->Release();    m_cbBones = nullptr; }
    if (m_cbStages)   { m_cbStages->Release();   m_cbStages = nullptr; }
    if (m_cbPixel)    { m_cbPixel->Release();    m_cbPixel = nullptr; }
    if (m_cbModel)    { m_cbModel->Release();    m_cbModel = nullptr; }
    if (m_cbScene)    { m_cbScene->Release();    m_cbScene = nullptr; }

    m_ring.Shutdown();
    m_stateCache.Shutdown();

    if (m_swapChain) { m_swapChain->Release(); m_swapChain = nullptr; }
    if (m_ctx11)     { m_ctx11->Release();     m_ctx11 = nullptr; }
    if (m_dev11)     { m_dev11->Release();     m_dev11 = nullptr; }
}

void Direct3DDevice8_11::BindActiveRenderTargets() {
    if (!m_ctx11) return;
    ID3D11RenderTargetView* rtv = m_currentRT ? m_currentRT->GetRTV() : m_backBufferRTV;
    ID3D11DepthStencilView* dsv = m_currentDS ? m_currentDS->GetDSV() : nullptr;
    m_ctx11->OMSetRenderTargets(rtv ? 1 : 0, rtv ? &rtv : nullptr, dsv);
}

void Direct3DDevice8_11::InvalidateCachedPipeline() {
    m_cbSceneDirty = m_cbModelDirty = m_cbPixelDirty = m_cbStagesDirty = m_cbBonesDirty = true;
    m_rsDirty = m_dsDirty = m_bsDirty = m_viewportDirty = true;
    m_psBound = false;
    m_boundVS = nullptr;
    m_boundLayout = nullptr;
    m_boundRS = nullptr;
    m_boundDS = nullptr;
    m_boundBS = nullptr;
    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        m_sampDirty[s] = true;
        m_srvDirty[s] = true;
        m_boundSamplers[s] = nullptr;
        m_boundSRVs[s] = nullptr;
    }
}

void Direct3DDevice8_11::UploadConstantBuffer(ID3D11Buffer* cb, const void* data, size_t bytes) {
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_ctx11->Map(cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, data, bytes);
        m_ctx11->Unmap(cb, 0);
    }
}

// ============================================================================
// IUnknown (with ID3D11Device & ID3D11DeviceContext QueryInterface support!)
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DDevice8)) {
        AddRef();
        *ppvObj = static_cast<IDirect3DDevice8*>(this);
        return S_OK;
    }
    if (riid == __uuidof(ID3D11Device) && m_dev11) {
        m_dev11->AddRef();
        *ppvObj = m_dev11;
        return S_OK;
    }
    if (riid == __uuidof(ID3D11DeviceContext) && m_ctx11) {
        m_ctx11->AddRef();
        *ppvObj = m_ctx11;
        return S_OK;
    }
    if (riid == __uuidof(IDXGISwapChain) && m_swapChain) {
        m_swapChain->AddRef();
        *ppvObj = m_swapChain;
        return S_OK;
    }
    *ppvObj = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE Direct3DDevice8_11::AddRef() {
    return m_refCount.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE Direct3DDevice8_11::Release() {
    ULONG rc = m_refCount.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (rc == 0) delete this;
    return rc;
}

// ============================================================================
// Device Lifecycle & Queries
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::TestCooperativeLevel() {
    return D3D_OK;
}

UINT STDMETHODCALLTYPE Direct3DDevice8_11::GetAvailableTextureMem() {
    return 1024u * 1024u * 1024u; // 1 GB cap (safe for 32-bit signed/unsigned checks in RW3.4)
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::ResourceManagerDiscardBytes(DWORD) { return D3D_OK; }

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetDirect3D(IDirect3D8** ppD3D8) {
    if (!ppD3D8 || !m_parentD3D) return D3DERR_INVALIDCALL;
    m_parentD3D->AddRef();
    *ppD3D8 = m_parentD3D;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetDeviceCaps(D3DCAPS8* pCaps) {
    return m_parentD3D ? m_parentD3D->GetDeviceCaps(m_adapter, m_devType, pCaps) : D3DERR_INVALIDCALL;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetDisplayMode(D3DDISPLAYMODE* pMode) {
    if (!pMode) return D3DERR_INVALIDCALL;
    pMode->Width = m_pp.BackBufferWidth;
    pMode->Height = m_pp.BackBufferHeight;
    pMode->RefreshRate = m_pp.FullScreen_RefreshRateInHz ? m_pp.FullScreen_RefreshRateInHz : 60;
    pMode->Format = D3DFMT_X8R8G8B8;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* pParameters) {
    if (!pParameters) return D3DERR_INVALIDCALL;
    pParameters->AdapterOrdinal = m_adapter;
    pParameters->DeviceType = m_devType;
    pParameters->hFocusWindow = m_focusWnd;
    pParameters->BehaviorFlags = m_behaviorFlags;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetCursorProperties(UINT, UINT, IDirect3DSurface8*) { return D3D_OK; }
void STDMETHODCALLTYPE Direct3DDevice8_11::SetCursorPosition(UINT, UINT, DWORD) {}
BOOL STDMETHODCALLTYPE Direct3DDevice8_11::ShowCursor(BOOL) { return FALSE; }

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS8*, IDirect3DSwapChain8** ppSwapChain) {
    if (!ppSwapChain) return D3DERR_INVALIDCALL;
    *ppSwapChain = new Direct3DSwapChain8_11(this);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::Reset(D3DPRESENT_PARAMETERS8* pPresentationParameters) {
    if (!pPresentationParameters || !m_swapChain) return D3DERR_INVALIDCALL;

    uint32_t newW = pPresentationParameters->BackBufferWidth;
    uint32_t newH = pPresentationParameters->BackBufferHeight;
    if (newW == 0 || newH == 0) {
        RECT rc{};
        HWND wnd = pPresentationParameters->hDeviceWindow ? pPresentationParameters->hDeviceWindow : m_deviceWnd;
        if (wnd && GetClientRect(wnd, &rc)) {
            newW = std::max<uint32_t>(1u, static_cast<uint32_t>(rc.right - rc.left));
            newH = std::max<uint32_t>(1u, static_cast<uint32_t>(rc.bottom - rc.top));
        } else {
            newW = m_pp.BackBufferWidth;
            newH = m_pp.BackBufferHeight;
        }
    }

    Logger::Log("Direct3DDevice8_11::Reset(%ux%u Windowed=%d) - ZERO GPU resource loss!",
        newW, newH, pPresentationParameters->Windowed ? 1 : 0);

    m_pp = *pPresentationParameters;
    m_pp.BackBufferWidth = newW;
    m_pp.BackBufferHeight = newH;

    ReleaseSwapChainResources();

    HRESULT hr = m_swapChain->ResizeBuffers(0, newW, newH, DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH);
    if (FAILED(hr)) {
        Logger::Log("ERROR: SwapChain::ResizeBuffers(%ux%u) failed hr=0x%08X", newW, newH, static_cast<uint32_t>(hr));
        return D3DERR_DEVICELOST;
    }

    if (!CreateSwapChainResources(newW, newH, m_pp.EnableAutoDepthStencil ? m_pp.AutoDepthStencilFormat : D3DFMT_D24S8)) {
        return D3DERR_DRIVERINTERNALERROR;
    }

    m_viewport.X = 0;
    m_viewport.Y = 0;
    m_viewport.Width = newW;
    m_viewport.Height = newH;
    m_viewport.MinZ = 0.0f;
    m_viewport.MaxZ = 1.0f;

    BindActiveRenderTargets();
    InvalidateCachedPipeline();
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::Present(const RECT*, const RECT*, HWND, const RGNDATA*) {
    if (!m_swapChain) return D3DERR_INVALIDCALL;

    // Check optional VCDX11_shot.txt trigger for unobstructed direct GPU backbuffer dump
    if ((m_frameCount & 7u) == 0u) {
        PollBackbufferScreenshot();
    }

    const UINT syncInterval = g_cfg.vsync ? 1u : 0u;
    m_swapChain->Present(syncInterval, 0);

    m_frameCount++;
    m_framesSinceTelemetry++;
    m_totalDrawCalls += m_frameDrawCalls;

    if (m_frameCount == 1) {
        Logger::Log("First DX11 Present complete! Draws=%llu | FvfVS=%zu RS=%zu DS=%zu BS=%zu Samp=%zu | LiveTex=%llu VB=%llu IB=%llu",
            static_cast<unsigned long long>(m_frameDrawCalls),
            m_stateCache.GetFvfShaderCacheSize(),
            m_stateCache.GetRasterizerCacheSize(),
            m_stateCache.GetDepthStencilCacheSize(),
            m_stateCache.GetBlendCacheSize(),
            m_stateCache.GetSamplerCacheSize(),
            static_cast<unsigned long long>(g_resTelemetry.liveTexCount.load()),
            static_cast<unsigned long long>(g_resTelemetry.liveVbCount.load()),
            static_cast<unsigned long long>(g_resTelemetry.liveIbCount.load()));
        Logger::LogProcessMemoryDiagnostics();
    } else if (g_cfg.telemetryIntervalSec > 0 && m_qpcFreq.QuadPart > 0) {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        const double dt = static_cast<double>(now.QuadPart - m_lastTelemetryQpc.QuadPart) / static_cast<double>(m_qpcFreq.QuadPart);
        if (dt >= static_cast<double>(g_cfg.telemetryIntervalSec)) {
            const double fps = static_cast<double>(m_framesSinceTelemetry) / dt;
            Logger::Log("Telemetry: Frame=%u | FPS=%.1f | LastFrameDraws=%llu | LiveTex=%llu VB=%llu IB=%llu | ShadowFreed=%.1f MB (TexReadbacks=%llu) | Caches(VS=%zu RS=%zu DS=%zu BS=%zu Samp=%zu)",
                m_frameCount, fps,
                static_cast<unsigned long long>(m_frameDrawCalls),
                static_cast<unsigned long long>(g_resTelemetry.liveTexCount.load()),
                static_cast<unsigned long long>(g_resTelemetry.liveVbCount.load()),
                static_cast<unsigned long long>(g_resTelemetry.liveIbCount.load()),
                static_cast<double>(g_resTelemetry.texShadowFreedBytes.load() + g_resTelemetry.bufShadowFreedBytes.load()) / (1024.0 * 1024.0),
                static_cast<unsigned long long>(g_resTelemetry.texReadbacks.load()),
                m_stateCache.GetFvfShaderCacheSize(),
                m_stateCache.GetRasterizerCacheSize(),
                m_stateCache.GetDepthStencilCacheSize(),
                m_stateCache.GetBlendCacheSize(),
                m_stateCache.GetSamplerCacheSize());
            Logger::LogProcessMemoryDiagnostics();
            m_lastTelemetryQpc = now;
            m_framesSinceTelemetry = 0;
        }
    }

    m_frameDrawCalls = 0;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetBackBuffer(UINT iBackBuffer, D3DBACKBUFFER_TYPE, IDirect3DSurface8** ppBackBuffer) {
    if (!ppBackBuffer || iBackBuffer > 0 || !m_backBufferSurf) return D3DERR_INVALIDCALL;
    m_backBufferSurf->AddRef();
    *ppBackBuffer = m_backBufferSurf;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetRasterStatus(D3DRASTER_STATUS* pRasterStatus) {
    if (!pRasterStatus) return D3DERR_INVALIDCALL;
    pRasterStatus->InVBlank = FALSE;
    pRasterStatus->ScanLine = 0;
    return D3D_OK;
}

void STDMETHODCALLTYPE Direct3DDevice8_11::SetGammaRamp(DWORD, const D3DGAMMARAMP* pRamp) {
    if (pRamp) m_gammaRamp = *pRamp;
}

void STDMETHODCALLTYPE Direct3DDevice8_11::GetGammaRamp(D3DGAMMARAMP* pRamp) {
    if (pRamp) *pRamp = m_gammaRamp;
}

// ============================================================================
// Resource Creation
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage,
                                                            D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture8** ppTexture) {
    if (!ppTexture || Width == 0 || Height == 0) return D3DERR_INVALIDCALL;
    *ppTexture = nullptr;

    FormatInfo fi = GetFormatInfo(Format);
    if (fi.dxgiFormat == DXGI_FORMAT_UNKNOWN) {
        Logger::LogVerbose("CreateTexture unsupported format 0x%X (%ux%u)", static_cast<uint32_t>(Format), Width, Height);
        return D3DERR_NOTAVAILABLE;
    }

    const uint32_t maxLevels = CalcFullMipCount(Width, Height);
    uint32_t actualLevels = (Levels == 0) ? maxLevels : std::min<uint32_t>(Levels, maxLevels);

    // D3DPOOL_SYSTEMMEM / SCRATCH: CPU-only staging texture (zero GPU allocation)
    if (Pool == D3DPOOL_SYSTEMMEM || Pool == D3DPOOL_SCRATCH) {
        *ppTexture = new Direct3DTexture8_11(this, Width, Height, actualLevels, Usage, Format, Pool,
                                             nullptr, nullptr, nullptr, 0);
        return D3D_OK;
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = Width;
    desc.Height = Height;
    desc.MipLevels = actualLevels;
    desc.ArraySize = 1;
    desc.Format = fi.dxgiFormat;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (Usage & D3DUSAGE_RENDERTARGET) {
        desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
        if (fi.dxgiFormat == DXGI_FORMAT_B8G8R8X8_UNORM) {
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        }
    }

    ID3D11Texture2D* tex11 = nullptr;
    HRESULT hr = m_dev11->CreateTexture2D(&desc, nullptr, &tex11);
    if (FAILED(hr) || !tex11) {
        Logger::Log("ERROR: CreateTexture2D(%ux%u lvls=%u fmt=0x%X dxgi=%u) failed hr=0x%08X",
            Width, Height, actualLevels, static_cast<uint32_t>(Format), static_cast<uint32_t>(desc.Format),
            static_cast<uint32_t>(hr));
        return D3DERR_OUTOFVIDEOMEMORY;
    }

    ID3D11ShaderResourceView* srv11 = nullptr;
    hr = m_dev11->CreateShaderResourceView(tex11, nullptr, &srv11);
    if (FAILED(hr) || !srv11) {
        tex11->Release();
        return D3DERR_OUTOFVIDEOMEMORY;
    }

    ID3D11RenderTargetView* rtv11 = nullptr;
    if (Usage & D3DUSAGE_RENDERTARGET) {
        m_dev11->CreateRenderTargetView(tex11, nullptr, &rtv11);
    }

    *ppTexture = new Direct3DTexture8_11(this, Width, Height, actualLevels, Usage, Format, Pool,
                                         tex11, srv11, rtv11, 0);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateVolumeTexture(UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DVolumeTexture8**) {
    return D3DERR_NOTAVAILABLE;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateCubeTexture(UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DCubeTexture8**) {
    return D3DERR_NOTAVAILABLE;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool,
                                                                 IDirect3DVertexBuffer8** ppVertexBuffer) {
    if (!ppVertexBuffer || Length == 0) return D3DERR_INVALIDCALL;
    *ppVertexBuffer = nullptr;

    const bool isDynamic = (Usage & D3DUSAGE_DYNAMIC) != 0;
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = Length;
    desc.Usage = isDynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    desc.CPUAccessFlags = isDynamic ? D3D11_CPU_ACCESS_WRITE : 0;

    ID3D11Buffer* buf11 = nullptr;
    HRESULT hr = m_dev11->CreateBuffer(&desc, nullptr, &buf11);
    if (FAILED(hr) || !buf11) {
        Logger::Log("ERROR: CreateVertexBuffer(%u bytes, dyn=%d) failed hr=0x%08X",
            Length, isDynamic ? 1 : 0, static_cast<uint32_t>(hr));
        return D3DERR_OUTOFVIDEOMEMORY;
    }

    *ppVertexBuffer = new Direct3DVertexBuffer8_11(this, Length, Usage, FVF, Pool, buf11, isDynamic);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
                                                                IDirect3DIndexBuffer8** ppIndexBuffer) {
    if (!ppIndexBuffer || Length == 0) return D3DERR_INVALIDCALL;
    if (Format != D3DFMT_INDEX16 && Format != D3DFMT_INDEX32) return D3DERR_INVALIDCALL;
    *ppIndexBuffer = nullptr;

    const bool isDynamic = (Usage & D3DUSAGE_DYNAMIC) != 0;
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = Length;
    desc.Usage = isDynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    desc.CPUAccessFlags = isDynamic ? D3D11_CPU_ACCESS_WRITE : 0;

    ID3D11Buffer* buf11 = nullptr;
    HRESULT hr = m_dev11->CreateBuffer(&desc, nullptr, &buf11);
    if (FAILED(hr) || !buf11) {
        Logger::Log("ERROR: CreateIndexBuffer(%u bytes, fmt=%u, dyn=%d) failed hr=0x%08X",
            Length, static_cast<uint32_t>(Format), isDynamic ? 1 : 0, static_cast<uint32_t>(hr));
        return D3DERR_OUTOFVIDEOMEMORY;
    }

    *ppIndexBuffer = new Direct3DIndexBuffer8_11(this, Length, Usage, Format, Pool, buf11, isDynamic);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format,
                                                                 D3DMULTISAMPLE_TYPE, BOOL, IDirect3DSurface8** ppSurface) {
    if (!ppSurface || Width == 0 || Height == 0) return D3DERR_INVALIDCALL;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = Width;
    desc.Height = Height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    ID3D11Texture2D* tex = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    if (FAILED(m_dev11->CreateTexture2D(&desc, nullptr, &tex)) ||
        FAILED(m_dev11->CreateRenderTargetView(tex, nullptr, &rtv))) {
        if (tex) tex->Release();
        return D3DERR_OUTOFVIDEOMEMORY;
    }
    m_dev11->CreateShaderResourceView(tex, nullptr, &srv);
    *ppSurface = new Direct3DSurface8_11(this, Direct3DSurface8_11::Kind::RenderTarget,
        Width, Height, Format, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, tex, rtv, nullptr, srv);
    tex->Release();
    rtv->Release();
    if (srv) srv->Release();
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format,
                                                                        D3DMULTISAMPLE_TYPE, IDirect3DSurface8** ppSurface) {
    if (!ppSurface || Width == 0 || Height == 0) return D3DERR_INVALIDCALL;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = Width;
    desc.Height = Height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R32_TYPELESS;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

    ID3D11Texture2D* tex = nullptr;
    ID3D11DepthStencilView* dsv = nullptr;
    ID3D11ShaderResourceView* srv = nullptr;
    if (FAILED(m_dev11->CreateTexture2D(&desc, nullptr, &tex))) return D3DERR_OUTOFVIDEOMEMORY;

    D3D11_DEPTH_STENCIL_VIEW_DESC dsvd{};
    dsvd.Format = DXGI_FORMAT_D32_FLOAT;
    dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    if (FAILED(m_dev11->CreateDepthStencilView(tex, &dsvd, &dsv))) {
        tex->Release();
        return D3DERR_OUTOFVIDEOMEMORY;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R32_FLOAT;
    srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvd.Texture2D.MipLevels = 1;
    m_dev11->CreateShaderResourceView(tex, &srvd, &srv);

    *ppSurface = new Direct3DSurface8_11(this, Direct3DSurface8_11::Kind::DepthStencil,
        Width, Height, Format, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, tex, nullptr, dsv, srv);
    tex->Release();
    dsv->Release();
    if (srv) srv->Release();
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateImageSurface(UINT Width, UINT Height, D3DFORMAT Format, IDirect3DSurface8** ppSurface) {
    if (!ppSurface || Width == 0 || Height == 0) return D3DERR_INVALIDCALL;
    *ppSurface = new Direct3DSurface8_11(this, Direct3DSurface8_11::Kind::ImageSurface,
        Width, Height, Format, 0, D3DPOOL_SYSTEMMEM, nullptr, nullptr, nullptr, nullptr);
    return D3D_OK;
}

// ============================================================================
// Texture / Surface Uploads & Copies (UpdateTexture, CopyRects, Readback)
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::UpdateTexture(IDirect3DBaseTexture8* pSourceTexture, IDirect3DBaseTexture8* pDestinationTexture) {
    if (!pSourceTexture || !pDestinationTexture) return D3DERR_INVALIDCALL;
    auto* src = static_cast<Direct3DTexture8_11*>(pSourceTexture);
    auto* dst = static_cast<Direct3DTexture8_11*>(pDestinationTexture);
    if (!dst->GetD3D11Texture()) return D3DERR_INVALIDCALL;

    const uint32_t levels = std::min(src->GetLevels(), dst->GetLevels());
    for (uint32_t lvl = 0; lvl < levels; ++lvl) {
        uint32_t srcPitch = 0;
        const uint8_t* srcData = src->GetSysMemLevelData(lvl, srcPitch);
        if (srcData) {
            MipDimensions md = CalcMipDimensions(dst->GetWidth(), dst->GetHeight(), dst->GetFormat(), lvl);
            dst->UploadMipRegion(lvl, srcData, srcPitch, 0, md.numRows, true);
        } else if (src->GetD3D11Texture()) {
            m_ctx11->CopySubresourceRegion(dst->GetD3D11Texture(), lvl, 0, 0, 0, src->GetD3D11Texture(), lvl, nullptr);
        }
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CopyRects(IDirect3DSurface8* pSourceSurface, const RECT* pSourceRectsArray,
                                                        UINT cRects, IDirect3DSurface8* pDestinationSurface, const POINT* pDestPointsArray) {
    if (!pSourceSurface || !pDestinationSurface) return D3DERR_INVALIDCALL;
    auto* src = static_cast<Direct3DSurface8_11*>(pSourceSurface);
    auto* dst = static_cast<Direct3DSurface8_11*>(pDestinationSurface);

    const uint32_t dstW = dst->GetWidth();
    const uint32_t dstH = dst->GetHeight();
    FormatInfo fi = GetFormatInfo(dst->GetFormat());

    // Case 1: CPU source (SYSTEMMEM texture mip or ImageSurface) -> GPU texture mip (EngineCoreVC MipStreaming & RwRaster)
    const uint8_t* srcCpu = nullptr;
    uint32_t srcPitch = 0;
    if (src->GetKind() == Direct3DSurface8_11::Kind::TextureMip && src->GetParentTexture() && !src->GetD3D11Texture()) {
        srcCpu = src->GetParentTexture()->GetSysMemLevelData(src->GetMipLevel(), srcPitch);
    } else if (src->GetKind() == Direct3DSurface8_11::Kind::ImageSurface) {
        srcCpu = src->GetImageCpuData();
        srcPitch = src->GetImageRowPitch();
    }

    if (srcCpu && dst->GetKind() == Direct3DSurface8_11::Kind::TextureMip && dst->GetParentTexture() && dst->GetD3D11Texture()) {
        auto* dstTex = dst->GetParentTexture();
        const uint32_t dstLvl = dst->GetMipLevel();
        MipDimensions md = CalcMipDimensions(dstTex->GetWidth(), dstTex->GetHeight(), dstTex->GetFormat(), dstLvl);

        if (!pSourceRectsArray || cRects == 0) {
            dstTex->UploadMipRegion(dstLvl, srcCpu, srcPitch, 0, md.numRows, true);
            return D3D_OK;
        }

        for (UINT r = 0; r < cRects; ++r) {
            const RECT& sr = pSourceRectsArray[r];
            const uint32_t dstX = pDestPointsArray ? static_cast<uint32_t>(pDestPointsArray[r].x) : static_cast<uint32_t>(sr.left);
            const uint32_t dstY = pDestPointsArray ? static_cast<uint32_t>(pDestPointsArray[r].y) : static_cast<uint32_t>(sr.top);
            const uint32_t copyW = static_cast<uint32_t>(sr.right - sr.left);
            const uint32_t copyH = static_cast<uint32_t>(sr.bottom - sr.top);

            // Fast path: full-width horizontal band (EngineCoreVC MipStreaming pattern!)
            if (sr.left == 0 && dstX == 0 && copyW >= md.width) {
                const uint32_t srcRow0 = fi.isCompressed ? (static_cast<uint32_t>(sr.top) / 4u) : static_cast<uint32_t>(sr.top);
                const uint32_t dstRow0 = fi.isCompressed ? (dstY / 4u) : dstY;
                const uint32_t numRows = fi.isCompressed ? std::max<uint32_t>(1u, (copyH + 3u) / 4u) : copyH;
                const uint8_t* bandPtr = srcCpu + static_cast<size_t>(srcRow0) * srcPitch;
                const bool whole = (dstRow0 == 0 && numRows >= md.numRows);
                dstTex->UploadMipRegion(dstLvl, bandPtr, srcPitch, dstRow0, numRows, whole);
            } else {
                // Sub-rect non-full-width copy via UpdateSubresource box
                const uint32_t sx = fi.isCompressed ? (static_cast<uint32_t>(sr.left) & ~3u) : static_cast<uint32_t>(sr.left);
                const uint32_t sy = fi.isCompressed ? (static_cast<uint32_t>(sr.top) & ~3u) : static_cast<uint32_t>(sr.top);
                const uint32_t dx = fi.isCompressed ? (dstX & ~3u) : dstX;
                const uint32_t dy = fi.isCompressed ? (dstY & ~3u) : dstY;
                const uint32_t rw = fi.isCompressed ? ((copyW + 3u) & ~3u) : copyW;
                const uint32_t rh = fi.isCompressed ? ((copyH + 3u) & ~3u) : copyH;

                const uint32_t srcRowOff = fi.isCompressed ? (sy / 4u) : sy;
                const uint32_t srcColOff = fi.isCompressed ? ((sx / 4u) * fi.srcBytesPerPixelOrBlock) : (sx * fi.srcBytesPerPixelOrBlock);
                const uint8_t* pSrc = srcCpu + static_cast<size_t>(srcRowOff) * srcPitch + srcColOff;

                D3D11_BOX box{ dx, dy, 0, std::min(dx + rw, dstW), std::min(dy + rh, dstH), 1 };
                if (fi.isCompressed) {
                    box.right = std::min((dstW + 3u) & ~3u, dx + rw);
                    box.bottom = std::min((dstH + 3u) & ~3u, dy + rh);
                }
                if (fi.needsCpuConversion) {
                    std::vector<uint8_t> conv(static_cast<size_t>(rw) * rh * 4u);
                    ConvertToBGRA8(dstTex->GetFormat(), pSrc, srcPitch, conv.data(), rw * 4u, rw, rh);
                    m_ctx11->UpdateSubresource(dstTex->GetD3D11Texture(), dstLvl, &box, conv.data(), rw * 4u, 0);
                } else {
                    m_ctx11->UpdateSubresource(dstTex->GetD3D11Texture(), dstLvl, &box, pSrc, srcPitch, 0);
                }
            }
        }
        return D3D_OK;
    }

    // Case 2: GPU -> GPU copy
    if (src->GetD3D11Texture() && dst->GetD3D11Texture()) {
        const uint32_t srcSub = (src->GetKind() == Direct3DSurface8_11::Kind::TextureMip) ? src->GetMipLevel() : 0u;
        const uint32_t dstSub = (dst->GetKind() == Direct3DSurface8_11::Kind::TextureMip) ? dst->GetMipLevel() : 0u;
        if (!pSourceRectsArray || cRects == 0) {
            m_ctx11->CopySubresourceRegion(dst->GetD3D11Texture(), dstSub, 0, 0, 0, src->GetD3D11Texture(), srcSub, nullptr);
        } else {
            for (UINT r = 0; r < cRects; ++r) {
                const RECT& sr = pSourceRectsArray[r];
                const UINT dx = pDestPointsArray ? static_cast<UINT>(pDestPointsArray[r].x) : static_cast<UINT>(sr.left);
                const UINT dy = pDestPointsArray ? static_cast<UINT>(pDestPointsArray[r].y) : static_cast<UINT>(sr.top);
                D3D11_BOX box{ static_cast<UINT>(sr.left), static_cast<UINT>(sr.top), 0,
                               static_cast<UINT>(sr.right), static_cast<UINT>(sr.bottom), 1 };
                m_ctx11->CopySubresourceRegion(dst->GetD3D11Texture(), dstSub, dx, dy, 0, src->GetD3D11Texture(), srcSub, &box);
            }
        }
        return D3D_OK;
    }

    // Case 3: GPU -> CPU ImageSurface readback
    if (src->GetD3D11Texture() && dst->GetKind() == Direct3DSurface8_11::Kind::ImageSurface && dst->GetImageCpuDataMut()) {
        std::vector<uint8_t> tmp;
        const uint32_t srcSub = (src->GetKind() == Direct3DSurface8_11::Kind::TextureMip) ? src->GetMipLevel() : 0u;
        if (ReadbackTextureSubresource(src->GetD3D11Texture(), srcSub, src->GetWidth(), src->GetHeight(), dst->GetFormat(), tmp)) {
            MipDimensions md = CalcMipDimensions(dstW, dstH, dst->GetFormat(), 0);
            std::memcpy(dst->GetImageCpuDataMut(), tmp.data(), std::min<size_t>(tmp.size(), md.srcTotalBytes));
        }
        return D3D_OK;
    }

    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetFrontBuffer(IDirect3DSurface8* pDestSurface) {
    if (!pDestSurface || !m_backBufferSurf) return D3DERR_INVALIDCALL;
    return CopyRects(m_backBufferSurf, nullptr, 0, pDestSurface, nullptr);
}

bool Direct3DDevice8_11::ReadbackTextureSubresource(ID3D11Texture2D* tex, uint32_t subresource, uint32_t w, uint32_t h,
                                                    D3DFORMAT dstFmt, std::vector<uint8_t>& outBuf) {
    if (!tex || !m_dev11 || !m_ctx11) return false;

    D3D11_TEXTURE2D_DESC srcDesc{};
    tex->GetDesc(&srcDesc);

    D3D11_TEXTURE2D_DESC stgDesc{};
    stgDesc.Width = w;
    stgDesc.Height = h;
    stgDesc.MipLevels = 1;
    stgDesc.ArraySize = 1;
    stgDesc.Format = srcDesc.Format;
    stgDesc.SampleDesc.Count = 1;
    stgDesc.Usage = D3D11_USAGE_STAGING;
    stgDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

    ID3D11Texture2D* stg = nullptr;
    if (FAILED(m_dev11->CreateTexture2D(&stgDesc, nullptr, &stg)) || !stg) return false;

    m_ctx11->CopySubresourceRegion(stg, 0, 0, 0, 0, tex, subresource, nullptr);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    bool ok = false;
    if (SUCCEEDED(m_ctx11->Map(stg, 0, D3D11_MAP_READ, 0, &mapped))) {
        FormatInfo fi = GetFormatInfo(dstFmt);
        MipDimensions md = CalcMipDimensions(w, h, dstFmt, 0);
        outBuf.resize(md.srcTotalBytes);

        if (fi.needsCpuConversion) {
            ConvertFromBGRA8(dstFmt, static_cast<const uint8_t*>(mapped.pData), mapped.RowPitch,
                             outBuf.data(), md.srcRowPitch, w, h);
        } else {
            const auto* s = static_cast<const uint8_t*>(mapped.pData);
            auto* d = outBuf.data();
            const uint32_t rowBytes = std::min<uint32_t>(mapped.RowPitch, md.srcRowPitch);
            for (uint32_t r = 0; r < md.numRows; ++r) {
                std::memcpy(d + static_cast<size_t>(r) * md.srcRowPitch,
                            s + static_cast<size_t>(r) * mapped.RowPitch, rowBytes);
            }
        }
        m_ctx11->Unmap(stg, 0);
        ok = true;
    }

    stg->Release();
    return ok;
}

bool Direct3DDevice8_11::ReadbackBufferRange(ID3D11Buffer* buf, uint32_t offset, uint32_t size, void* dst) {
    if (!buf || !dst || size == 0 || !m_dev11 || !m_ctx11) return false;

    D3D11_BUFFER_DESC stgDesc{};
    stgDesc.ByteWidth = size;
    stgDesc.Usage = D3D11_USAGE_STAGING;
    stgDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

    ID3D11Buffer* stg = nullptr;
    if (FAILED(m_dev11->CreateBuffer(&stgDesc, nullptr, &stg)) || !stg) return false;

    D3D11_BOX srcBox{ offset, 0, 0, offset + size, 1, 1 };
    m_ctx11->CopySubresourceRegion(stg, 0, 0, 0, 0, buf, 0, &srcBox);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    bool ok = false;
    if (SUCCEEDED(m_ctx11->Map(stg, 0, D3D11_MAP_READ, 0, &mapped))) {
        std::memcpy(dst, mapped.pData, size);
        m_ctx11->Unmap(stg, 0);
        ok = true;
    }
    stg->Release();
    return ok;
}

// ============================================================================
// Render Targets, Scene & Clear
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetRenderTarget(IDirect3DSurface8* pRenderTarget, IDirect3DSurface8* pNewZStencil) {
    if (pRenderTarget) {
        auto* rt = static_cast<Direct3DSurface8_11*>(pRenderTarget);
        if (rt != m_currentRT) {
            rt->AddRef();
            if (m_currentRT) m_currentRT->Release();
            m_currentRT = rt;
        }
        m_viewport.X = 0;
        m_viewport.Y = 0;
        m_viewport.Width = m_currentRT->GetWidth();
        m_viewport.Height = m_currentRT->GetHeight();
        m_viewport.MinZ = 0.0f;
        m_viewport.MaxZ = 1.0f;
        m_viewportDirty = true;
        m_cbSceneDirty = true;
    }

    auto* ds = static_cast<Direct3DSurface8_11*>(pNewZStencil);
    if (ds != m_currentDS) {
        if (ds) ds->AddRef();
        if (m_currentDS) m_currentDS->Release();
        m_currentDS = ds;
    }

    BindActiveRenderTargets();
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetRenderTarget(IDirect3DSurface8** ppRenderTarget) {
    if (!ppRenderTarget || !m_currentRT) return D3DERR_INVALIDCALL;
    m_currentRT->AddRef();
    *ppRenderTarget = m_currentRT;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetDepthStencilSurface(IDirect3DSurface8** ppZStencilSurface) {
    if (!ppZStencilSurface) return D3DERR_INVALIDCALL;
    if (!m_currentDS) {
        *ppZStencilSurface = nullptr;
        return D3DERR_NOTFOUND;
    }
    m_currentDS->AddRef();
    *ppZStencilSurface = m_currentDS;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::BeginScene() { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::EndScene() { return D3D_OK; }

void Direct3DDevice8_11::DrawClearRects(DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR color, float z) {
    const FvfShaderBundle* vsb = m_stateCache.GetFvfVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    ID3D11PixelShader* ps = m_stateCache.GetFfpPixelShader();
    if (!vsb || !ps) return;

    struct ClearVert { float x, y, z, rhw; uint32_t col; };
    std::vector<ClearVert> verts;
    verts.reserve(count * 6u);
    for (DWORD i = 0; i < count; ++i) {
        const float x1 = static_cast<float>(rects[i].x1);
        const float y1 = static_cast<float>(rects[i].y1);
        const float x2 = static_cast<float>(rects[i].x2);
        const float y2 = static_cast<float>(rects[i].y2);
        verts.push_back({ x1, y1, z, 1.0f, color });
        verts.push_back({ x2, y1, z, 1.0f, color });
        verts.push_back({ x2, y2, z, 1.0f, color });
        verts.push_back({ x1, y1, z, 1.0f, color });
        verts.push_back({ x2, y2, z, 1.0f, color });
        verts.push_back({ x1, y2, z, 1.0f, color });
    }

    uint32_t vbOff = 0;
    ID3D11Buffer* vb = m_ring.UploadVertices(m_ctx11, verts.data(), static_cast<uint32_t>(verts.size() * sizeof(ClearVert)), vbOff);
    if (!vb) return;

    // Bind full-RT viewport for screen-space clear rects
    const uint32_t rtW = m_currentRT ? m_currentRT->GetWidth() : m_pp.BackBufferWidth;
    const uint32_t rtH = m_currentRT ? m_currentRT->GetHeight() : m_pp.BackBufferHeight;
    D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<float>(rtW), static_cast<float>(rtH), 0.0f, 1.0f };
    m_ctx11->RSSetViewports(1, &vp);

    CbSceneData sc{};
    sc.viewport[0] = 0.0f; sc.viewport[1] = 0.0f;
    sc.viewport[2] = static_cast<float>(rtW); sc.viewport[3] = static_cast<float>(rtH);
    UploadConstantBuffer(m_cbScene, &sc, sizeof(sc));

    CbPixelData px{};
    px.pixelFlags2[1] = 1u; // isRHW
    px.pixelFlags2[2] = 0u; // 0 active texture stages
    UploadConstantBuffer(m_cbPixel, &px, sizeof(px));

    RasterizerKey rk{};
    rk.cullMode = D3DCULL_NONE;
    rk.fillMode = D3DFILL_SOLID;
    rk.depthClipEnable = 0;

    DepthStencilKey dk{};
    dk.zEnable = (flags & D3DCLEAR_ZBUFFER) ? 1 : 0;
    dk.zWriteEnable = (flags & D3DCLEAR_ZBUFFER) ? 1 : 0;
    dk.zFunc = D3DCMP_ALWAYS;

    BlendKey bk{};
    bk.alphaBlendEnable = 0;
    bk.colorWriteMask = (flags & D3DCLEAR_TARGET) ? 0x0Fu : 0x00u;

    const float bf[4] = { 0, 0, 0, 0 };
    m_ctx11->RSSetState(m_stateCache.GetRasterizerState(rk));
    m_ctx11->OMSetDepthStencilState(m_stateCache.GetDepthStencilState(dk), 0);
    m_ctx11->OMSetBlendState(m_stateCache.GetBlendState(bk), bf, 0xFFFFFFFFu);

    m_ctx11->IASetInputLayout(vsb->layout);
    m_ctx11->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    UINT stride = sizeof(ClearVert);
    m_ctx11->IASetVertexBuffers(0, 1, &vb, &stride, &vbOff);
    m_ctx11->VSSetShader(vsb->vs, nullptr, 0);
    m_ctx11->PSSetShader(ps, nullptr, 0);
    m_ctx11->VSSetConstantBuffers(0, 1, &m_cbScene);
    m_ctx11->PSSetConstantBuffers(2, 1, &m_cbPixel);
    m_ctx11->Draw(static_cast<UINT>(verts.size()), 0);

    InvalidateCachedPipeline();
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::Clear(DWORD Count, const D3DRECT* pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD) {
    const uint32_t rtW = m_currentRT ? m_currentRT->GetWidth() : m_pp.BackBufferWidth;
    const uint32_t rtH = m_currentRT ? m_currentRT->GetHeight() : m_pp.BackBufferHeight;

    bool fullClear = (Count == 0 || !pRects);
    if (!fullClear && Count == 1) {
        if (pRects[0].x1 <= 0 && pRects[0].y1 <= 0 &&
            static_cast<uint32_t>(pRects[0].x2) >= rtW &&
            static_cast<uint32_t>(pRects[0].y2) >= rtH) {
            fullClear = true;
        }
    }

    if (!fullClear) {
        DrawClearRects(Count, pRects, Flags, Color, Z);
        return D3D_OK;
    }

    if (Flags & D3DCLEAR_TARGET) {
        ID3D11RenderTargetView* rtv = m_currentRT ? m_currentRT->GetRTV() : m_backBufferRTV;
        if (rtv) {
            float rgba[4];
            UnpackD3DColor(Color, rgba);
            m_ctx11->ClearRenderTargetView(rtv, rgba);
        }
    }
    if (Flags & D3DCLEAR_ZBUFFER) {
        ID3D11DepthStencilView* dsv = m_currentDS ? m_currentDS->GetDSV() : nullptr;
        if (dsv) {
            m_ctx11->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH, Z, 0);
        }
    }
    return D3D_OK;
}

// ============================================================================
// Transforms, Viewport, Material, Lights, Render States, Texture Stage States
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix) {
    if (!pMatrix) return D3DERR_INVALIDCALL;
    const uint32_t st = static_cast<uint32_t>(State);
    if (st == D3DTS_VIEW) {
        m_viewMat = *pMatrix;
        m_cbSceneDirty = true;
    } else if (st == D3DTS_PROJECTION) {
        m_projMat = *pMatrix;
        m_cbSceneDirty = true;
    } else if (st >= D3DTS_TEXTURE0 && st < D3DTS_TEXTURE0 + MAX_TEX_STAGES) {
        m_texMat[st - D3DTS_TEXTURE0] = *pMatrix;
        m_cbStagesDirty = true;
    } else if (st >= 256u && st < 256u + MAX_WORLD_MATS) {
        const uint32_t idx = st - 256u;
        m_worldMats[idx] = *pMatrix;
        if (idx == 0) m_cbModelDirty = true;
        m_cbBonesDirty = true;
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix) {
    if (!pMatrix) return D3DERR_INVALIDCALL;
    const uint32_t st = static_cast<uint32_t>(State);
    if (st == D3DTS_VIEW) {
        *pMatrix = m_viewMat;
    } else if (st == D3DTS_PROJECTION) {
        *pMatrix = m_projMat;
    } else if (st >= D3DTS_TEXTURE0 && st < D3DTS_TEXTURE0 + MAX_TEX_STAGES) {
        *pMatrix = m_texMat[st - D3DTS_TEXTURE0];
    } else if (st >= 256u && st < 256u + MAX_WORLD_MATS) {
        *pMatrix = m_worldMats[st - 256u];
    } else {
        SetIdentityMatrix(*pMatrix);
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::MultiplyTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix) {
    if (!pMatrix) return D3DERR_INVALIDCALL;
    D3DMATRIX cur{};
    GetTransform(State, &cur);
    D3DMATRIX res{};
    MultiplyMatrix(*pMatrix, cur, res);
    return SetTransform(State, &res);
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetViewport(const D3DVIEWPORT8* pViewport) {
    if (!pViewport) return D3DERR_INVALIDCALL;
    if (m_recordingStateBlock) {
        m_currentRecordBlock.hasViewport = true;
        m_currentRecordBlock.viewport = *pViewport;
        return D3D_OK;
    }
    m_viewport = *pViewport;
    m_viewportDirty = true;
    m_cbSceneDirty = true;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetViewport(D3DVIEWPORT8* pViewport) {
    if (!pViewport) return D3DERR_INVALIDCALL;
    *pViewport = m_viewport;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetMaterial(const D3DMATERIAL8* pMaterial) {
    if (!pMaterial) return D3DERR_INVALIDCALL;
    if (m_recordingStateBlock) {
        m_currentRecordBlock.hasMaterial = true;
        m_currentRecordBlock.material = *pMaterial;
        return D3D_OK;
    }
    m_material = *pMaterial;
    m_cbModelDirty = true;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetMaterial(D3DMATERIAL8* pMaterial) {
    if (!pMaterial) return D3DERR_INVALIDCALL;
    *pMaterial = m_material;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetLight(DWORD Index, const D3DLIGHT8* pLight) {
    if (!pLight || Index >= MAX_LIGHTS) return D3D_OK;
    m_lights[Index] = *pLight;
    m_cbModelDirty = true;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetLight(DWORD Index, D3DLIGHT8* pLight) {
    if (!pLight || Index >= MAX_LIGHTS) return D3DERR_INVALIDCALL;
    *pLight = m_lights[Index];
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::LightEnable(DWORD Index, BOOL Enable) {
    if (Index >= MAX_LIGHTS) return D3D_OK;
    m_lightEnabled[Index] = (Enable != FALSE);
    m_cbModelDirty = true;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetLightEnable(DWORD Index, BOOL* pEnable) {
    if (!pEnable || Index >= MAX_LIGHTS) return D3DERR_INVALIDCALL;
    *pEnable = m_lightEnabled[Index] ? TRUE : FALSE;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetClipPlane(DWORD, const float*) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetClipPlane(DWORD, float* pPlane) {
    if (pPlane) std::memset(pPlane, 0, sizeof(float) * 4);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetRenderState(D3DRENDERSTATETYPE State, DWORD Value) {
    const uint32_t st = static_cast<uint32_t>(State);
    if (st >= MAX_RENDER_STATES) return D3D_OK;

    if (m_recordingStateBlock) {
        m_currentRecordBlock.renderStates[st] = Value;
        return D3D_OK;
    }

    if (m_renderStates[st] == Value) return D3D_OK;
    m_renderStates[st] = Value;

    switch (st) {
        case D3DRS_CULLMODE:
        case D3DRS_FILLMODE:
        case VCD3DRS_ZBIAS:
            m_rsDirty = true;
            break;
        case D3DRS_ZENABLE:
        case D3DRS_ZWRITEENABLE:
        case D3DRS_ZFUNC:
        case D3DRS_STENCILENABLE:
            m_dsDirty = true;
            m_rsDirty = true;
            break;
        case D3DRS_ALPHABLENDENABLE:
        case D3DRS_SRCBLEND:
        case D3DRS_DESTBLEND:
        case D3DRS_BLENDOP:
        case D3DRS_COLORWRITEENABLE:
            m_bsDirty = true;
            break;
        case D3DRS_LIGHTING:
        case D3DRS_AMBIENT:
        case D3DRS_COLORVERTEX:
        case D3DRS_DIFFUSEMATERIALSOURCE:
        case D3DRS_SPECULARMATERIALSOURCE:
        case D3DRS_AMBIENTMATERIALSOURCE:
        case D3DRS_EMISSIVEMATERIALSOURCE:
        case D3DRS_NORMALIZENORMALS:
        case D3DRS_RANGEFOGENABLE:
        case D3DRS_VERTEXBLEND:
        case D3DRS_INDEXEDVERTEXBLENDENABLE:
            m_cbModelDirty = true;
            break;
        case D3DRS_SPECULARENABLE:
            m_cbModelDirty = true;
            m_cbPixelDirty = true;
            break;
        case D3DRS_ALPHATESTENABLE:
        case D3DRS_ALPHAREF:
        case D3DRS_ALPHAFUNC:
        case D3DRS_FOGENABLE:
        case D3DRS_FOGCOLOR:
        case D3DRS_FOGTABLEMODE:
        case D3DRS_FOGVERTEXMODE:
        case D3DRS_FOGSTART:
        case D3DRS_FOGEND:
        case D3DRS_FOGDENSITY:
        case D3DRS_TEXTUREFACTOR:
            m_cbPixelDirty = true;
            break;
        default:
            break;
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue) {
    if (!pValue) return D3DERR_INVALIDCALL;
    const uint32_t st = static_cast<uint32_t>(State);
    *pValue = (st < MAX_RENDER_STATES) ? m_renderStates[st] : 0;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetTexture(DWORD Stage, IDirect3DBaseTexture8** ppTexture) {
    if (!ppTexture || Stage >= MAX_TEX_STAGES) return D3DERR_INVALIDCALL;
    if (m_boundTextures[Stage]) m_boundTextures[Stage]->AddRef();
    *ppTexture = m_boundTextures[Stage];
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetTexture(DWORD Stage, IDirect3DBaseTexture8* pTexture) {
    if (Stage >= MAX_TEX_STAGES) return D3D_OK;

    Direct3DTexture8_11* tex = nullptr;
    if (pTexture && pTexture->GetType() == D3DRTYPE_TEXTURE) {
        tex = static_cast<Direct3DTexture8_11*>(pTexture);
    }

    if (m_recordingStateBlock) {
        if (m_currentRecordBlock.textures[Stage]) m_currentRecordBlock.textures[Stage]->Release();
        m_currentRecordBlock.hasTextures[Stage] = true;
        m_currentRecordBlock.textures[Stage] = tex;
        if (tex) tex->AddRef();
        return D3D_OK;
    }

    if (m_boundTextures[Stage] == tex) return D3D_OK;
    if (tex) tex->AddRef();
    if (m_boundTextures[Stage]) m_boundTextures[Stage]->Release();
    m_boundTextures[Stage] = tex;
    m_srvDirty[Stage] = true;
    m_cbStagesDirty = true;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue) {
    if (!pValue || Stage >= MAX_TEX_STAGES) return D3DERR_INVALIDCALL;
    const uint32_t ty = static_cast<uint32_t>(Type);
    *pValue = (ty < MAX_TSS_TYPES) ? m_tss[Stage][ty] : 0;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) {
    if (Stage >= MAX_TEX_STAGES) return D3D_OK;
    const uint32_t ty = static_cast<uint32_t>(Type);
    if (ty >= MAX_TSS_TYPES) return D3D_OK;

    if (m_recordingStateBlock) {
        m_currentRecordBlock.tss[Stage][ty] = Value;
        return D3D_OK;
    }

    if (m_tss[Stage][ty] == Value) return D3D_OK;
    m_tss[Stage][ty] = Value;

    switch (ty) {
        case VCD3DTSS_ADDRESSU:
        case VCD3DTSS_ADDRESSV:
        case VCD3DTSS_ADDRESSW:
        case VCD3DTSS_BORDERCOLOR:
        case VCD3DTSS_MAGFILTER:
        case VCD3DTSS_MINFILTER:
        case VCD3DTSS_MIPFILTER:
        case VCD3DTSS_MIPMAPLODBIAS:
        case VCD3DTSS_MAXMIPLEVEL:
        case VCD3DTSS_MAXANISOTROPY:
            m_sampDirty[Stage] = true;
            break;
        default:
            m_cbStagesDirty = true;
            m_cbPixelDirty = true;
            break;
    }
    return D3D_OK;
}

// ============================================================================
// State Blocks
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::BeginStateBlock() {
    m_recordingStateBlock = true;
    m_currentRecordBlock = StateBlock{};
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::EndStateBlock(DWORD* pToken) {
    m_recordingStateBlock = false;
    if (!pToken) return D3DERR_INVALIDCALL;
    uint32_t tok = m_nextStateBlockToken++;
    m_stateBlocks[tok] = std::move(m_currentRecordBlock);
    m_currentRecordBlock = StateBlock{};
    *pToken = tok;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateStateBlock(D3DSTATEBLOCKTYPE Type, DWORD* pToken) {
    if (!pToken) return D3DERR_INVALIDCALL;
    StateBlock sb{};
    sb.full = (Type == D3DSBT_ALL);
    for (uint32_t i = 0; i < MAX_RENDER_STATES; ++i) sb.renderStates[i] = m_renderStates[i];
    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        for (uint32_t t = 0; t < MAX_TSS_TYPES; ++t) sb.tss[s][t] = m_tss[s][t];
        if (Type == D3DSBT_ALL) {
            sb.hasTextures[s] = true;
            sb.textures[s] = m_boundTextures[s];
            if (sb.textures[s]) sb.textures[s]->AddRef();
        }
    }
    if (Type == D3DSBT_ALL || Type == D3DSBT_VERTEXSTATE) {
        sb.hasFvf = true; sb.fvf = m_currentFvf;
        sb.hasMaterial = true; sb.material = m_material;
    }
    uint32_t tok = m_nextStateBlockToken++;
    m_stateBlocks[tok] = std::move(sb);
    *pToken = tok;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::ApplyStateBlock(DWORD Token) {
    auto it = m_stateBlocks.find(Token);
    if (it == m_stateBlocks.end()) return D3DERR_INVALIDCALL;
    const StateBlock& sb = it->second;
    for (const auto& kv : sb.renderStates) SetRenderState(static_cast<D3DRENDERSTATETYPE>(kv.first), kv.second);
    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        for (const auto& kv : sb.tss[s]) SetTextureStageState(s, static_cast<D3DTEXTURESTAGESTATETYPE>(kv.first), kv.second);
        if (sb.hasTextures[s]) SetTexture(s, sb.textures[s]);
    }
    if (sb.hasFvf) SetVertexShader(sb.fvf);
    if (sb.hasViewport) SetViewport(&sb.viewport);
    if (sb.hasMaterial) SetMaterial(&sb.material);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CaptureStateBlock(DWORD Token) {
    auto it = m_stateBlocks.find(Token);
    if (it == m_stateBlocks.end()) return D3DERR_INVALIDCALL;
    StateBlock& sb = it->second;
    for (auto& kv : sb.renderStates) kv.second = m_renderStates[kv.first];
    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        for (auto& kv : sb.tss[s]) kv.second = m_tss[s][kv.first];
        if (sb.hasTextures[s]) {
            if (sb.textures[s]) sb.textures[s]->Release();
            sb.textures[s] = m_boundTextures[s];
            if (sb.textures[s]) sb.textures[s]->AddRef();
        }
    }
    if (sb.hasFvf) sb.fvf = m_currentFvf;
    if (sb.hasViewport) sb.viewport = m_viewport;
    if (sb.hasMaterial) sb.material = m_material;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DeleteStateBlock(DWORD Token) {
    auto it = m_stateBlocks.find(Token);
    if (it == m_stateBlocks.end()) return D3D_OK;
    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        if (it->second.textures[s]) it->second.textures[s]->Release();
    }
    m_stateBlocks.erase(it);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetClipStatus(const D3DCLIPSTATUS8*) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetClipStatus(D3DCLIPSTATUS8* pClipStatus) {
    if (pClipStatus) std::memset(pClipStatus, 0, sizeof(*pClipStatus));
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::ValidateDevice(DWORD* pNumPasses) {
    if (pNumPasses) *pNumPasses = 1;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetInfo(DWORD, void*, DWORD) { return S_FALSE; }

// ============================================================================
// P8 Palettes
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetPaletteEntries(UINT PaletteNumber, const PALETTEENTRY* pEntries) {
    if (!pEntries || PaletteNumber >= MAX_PALETTES) return D3D_OK;
    PALETTEENTRY* dst = &m_palettes[static_cast<size_t>(PaletteNumber) * 256u];
    std::memcpy(dst, pEntries, sizeof(PALETTEENTRY) * 256u);

    if (m_paletteTex && m_ctx11) {
        uint8_t rgba[256 * 4];
        for (uint32_t i = 0; i < 256; ++i) {
            rgba[i * 4 + 0] = pEntries[i].peRed;
            rgba[i * 4 + 1] = pEntries[i].peGreen;
            rgba[i * 4 + 2] = pEntries[i].peBlue;
            rgba[i * 4 + 3] = pEntries[i].peFlags;
        }
        D3D11_BOX box{ 0, PaletteNumber, 0, 256, PaletteNumber + 1, 1 };
        m_ctx11->UpdateSubresource(m_paletteTex, 0, &box, rgba, 256 * 4, 0);
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetPaletteEntries(UINT PaletteNumber, PALETTEENTRY* pEntries) {
    if (!pEntries || PaletteNumber >= MAX_PALETTES) return D3DERR_INVALIDCALL;
    std::memcpy(pEntries, &m_palettes[static_cast<size_t>(PaletteNumber) * 256u], sizeof(PALETTEENTRY) * 256u);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetCurrentTexturePalette(UINT PaletteNumber) {
    if (PaletteNumber < MAX_PALETTES && m_currentPalette != PaletteNumber) {
        m_currentPalette = PaletteNumber;
        m_cbPixelDirty = true;
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetCurrentTexturePalette(UINT* PaletteNumber) {
    if (!PaletteNumber) return D3DERR_INVALIDCALL;
    *PaletteNumber = m_currentPalette;
    return D3D_OK;
}

// ============================================================================
// Shaders, Stream Sources, Indices
// ============================================================================
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreateVertexShader(const DWORD*, const DWORD*, DWORD* pHandle, DWORD) {
    if (pHandle) *pHandle = 0;
    return D3DERR_NOTAVAILABLE;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetVertexShader(DWORD Handle) {
    if (m_recordingStateBlock) {
        m_currentRecordBlock.hasFvf = true;
        m_currentRecordBlock.fvf = Handle;
        return D3D_OK;
    }
    m_currentFvf = Handle;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetVertexShader(DWORD* pHandle) {
    if (!pHandle) return D3DERR_INVALIDCALL;
    *pHandle = m_currentFvf;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DeleteVertexShader(DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetVertexShaderConstant(DWORD, const void*, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetVertexShaderConstant(DWORD, void*, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetVertexShaderDeclaration(DWORD, void*, DWORD*) { return D3DERR_INVALIDCALL; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetVertexShaderFunction(DWORD, void*, DWORD*) { return D3DERR_INVALIDCALL; }

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer8* pStreamData, UINT Stride) {
    if (StreamNumber != 0) return D3D_OK;
    auto* vb = static_cast<Direct3DVertexBuffer8_11*>(pStreamData);
    if (vb != m_streamVB) {
        if (vb) vb->AddRef();
        if (m_streamVB) m_streamVB->Release();
        m_streamVB = vb;
    }
    m_streamStride = Stride;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer8** ppStreamData, UINT* pStride) {
    if (StreamNumber != 0 || !ppStreamData) return D3DERR_INVALIDCALL;
    if (m_streamVB) m_streamVB->AddRef();
    *ppStreamData = m_streamVB;
    if (pStride) *pStride = m_streamStride;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetIndices(IDirect3DIndexBuffer8* pIndexData, UINT BaseVertexIndex) {
    auto* ib = static_cast<Direct3DIndexBuffer8_11*>(pIndexData);
    if (ib != m_indexBuffer) {
        if (ib) ib->AddRef();
        if (m_indexBuffer) m_indexBuffer->Release();
        m_indexBuffer = ib;
    }
    m_baseVertexIndex = BaseVertexIndex;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetIndices(IDirect3DIndexBuffer8** ppIndexData, UINT* pBaseVertexIndex) {
    if (!ppIndexData) return D3DERR_INVALIDCALL;
    if (m_indexBuffer) m_indexBuffer->AddRef();
    *ppIndexData = m_indexBuffer;
    if (pBaseVertexIndex) *pBaseVertexIndex = m_baseVertexIndex;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::CreatePixelShader(const DWORD*, DWORD* pHandle) {
    if (pHandle) *pHandle = 0;
    return D3DERR_NOTAVAILABLE;
}
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetPixelShader(DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetPixelShader(DWORD* pHandle) {
    if (pHandle) *pHandle = 0;
    return D3D_OK;
}
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DeletePixelShader(DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::SetPixelShaderConstant(DWORD, const void*, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetPixelShaderConstant(DWORD, void*, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::GetPixelShaderFunction(DWORD, void*, DWORD*) { return D3DERR_INVALIDCALL; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::ProcessVertices(UINT, UINT, UINT, IDirect3DVertexBuffer8*, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DrawRectPatch(UINT, const float*, const D3DRECTPATCH_INFO*) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DrawTriPatch(UINT, const float*, const D3DTRIPATCH_INFO*) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DeletePatch(UINT) { return D3D_OK; }

// ============================================================================
// Pipeline Synchronization & Draw Execution
// ============================================================================
bool Direct3DDevice8_11::PrepareDrawState(uint32_t activeFvf, bool& outIsRHW) {
    const FvfShaderBundle* vsb = m_stateCache.GetFvfVertexShader(activeFvf);
    ID3D11PixelShader* ps = m_stateCache.GetFfpPixelShader();
    if (!vsb || !ps) return false;

    const bool isRHW = ((activeFvf & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW);
    outIsRHW = isRHW;

    if (isRHW != m_lastDrawWasRHW) {
        m_lastDrawWasRHW = isRHW;
        m_cbPixelDirty = true;
        m_rsDirty = true;
    }

    if (m_viewportDirty) {
        D3D11_VIEWPORT vp{};
        vp.TopLeftX = static_cast<float>(m_viewport.X);
        vp.TopLeftY = static_cast<float>(m_viewport.Y);
        vp.Width    = static_cast<float>(std::max<DWORD>(1u, m_viewport.Width));
        vp.Height   = static_cast<float>(std::max<DWORD>(1u, m_viewport.Height));
        vp.MinDepth = m_viewport.MinZ;
        vp.MaxDepth = m_viewport.MaxZ;
        m_ctx11->RSSetViewports(1, &vp);
        m_viewportDirty = false;
    }

    if (m_rsDirty) {
        RasterizerKey rk{};
        rk.cullMode = isRHW ? D3DCULL_NONE : static_cast<uint8_t>(m_renderStates[D3DRS_CULLMODE]);
        rk.fillMode = static_cast<uint8_t>(m_renderStates[D3DRS_FILLMODE]);
        rk.zBias    = static_cast<uint8_t>(std::min<DWORD>(16u, m_renderStates[VCD3DRS_ZBIAS]));
        rk.depthClipEnable = (isRHW && m_renderStates[D3DRS_ZENABLE] == D3DZB_FALSE) ? 0 : 1;
        ID3D11RasterizerState* rs = m_stateCache.GetRasterizerState(rk);
        if (rs && rs != m_boundRS) {
            m_ctx11->RSSetState(rs);
            m_boundRS = rs;
        }
        m_rsDirty = false;
    }

    if (m_dsDirty) {
        DepthStencilKey dk{};
        dk.zEnable = (m_renderStates[D3DRS_ZENABLE] != D3DZB_FALSE) ? 1 : 0;
        dk.zWriteEnable = m_renderStates[D3DRS_ZWRITEENABLE] ? 1 : 0;
        dk.zFunc = static_cast<uint8_t>(m_renderStates[D3DRS_ZFUNC]);
        ID3D11DepthStencilState* ds = m_stateCache.GetDepthStencilState(dk);
        if (ds && ds != m_boundDS) {
            m_ctx11->OMSetDepthStencilState(ds, 0);
            m_boundDS = ds;
        }
        m_dsDirty = false;
    }

    if (m_bsDirty) {
        BlendKey bk{};
        bk.alphaBlendEnable = m_renderStates[D3DRS_ALPHABLENDENABLE] ? 1 : 0;
        bk.srcBlend = static_cast<uint8_t>(m_renderStates[D3DRS_SRCBLEND]);
        bk.dstBlend = static_cast<uint8_t>(m_renderStates[D3DRS_DESTBLEND]);
        bk.blendOp  = static_cast<uint8_t>(m_renderStates[D3DRS_BLENDOP]);
        bk.colorWriteMask = static_cast<uint8_t>(m_renderStates[D3DRS_COLORWRITEENABLE] & 0x0Fu);
        ID3D11BlendState* bs = m_stateCache.GetBlendState(bk);
        if (bs && bs != m_boundBS) {
            const float bf[4] = { 0, 0, 0, 0 };
            m_ctx11->OMSetBlendState(bs, bf, 0xFFFFFFFFu);
            m_boundBS = bs;
        }
        m_bsDirty = false;
    }

    if (m_boundLayout != vsb->layout) {
        m_ctx11->IASetInputLayout(vsb->layout);
        m_boundLayout = vsb->layout;
    }
    if (m_boundVS != vsb->vs) {
        m_ctx11->VSSetShader(vsb->vs, nullptr, 0);
        m_boundVS = vsb->vs;
    }
    if (!m_psBound) {
        m_ctx11->PSSetShader(ps, nullptr, 0);
        ID3D11Buffer* vsCbs[5] = { m_cbScene, m_cbModel, m_cbPixel, m_cbStages, m_cbBones };
        m_ctx11->VSSetConstantBuffers(0, 5, vsCbs);
        ID3D11Buffer* psCbs[4] = { m_cbScene, m_cbModel, m_cbPixel, m_cbStages };
        m_ctx11->PSSetConstantBuffers(0, 4, psCbs);
        m_ctx11->PSSetShaderResources(8, 1, &m_paletteSRV);
        m_psBound = true;
    }

    if (m_cbSceneDirty) {
        CbSceneData sc{};
        std::memcpy(sc.view, &m_viewMat, sizeof(sc.view));
        std::memcpy(sc.proj, &m_projMat, sizeof(sc.proj));
        sc.viewport[0] = static_cast<float>(m_viewport.X);
        sc.viewport[1] = static_cast<float>(m_viewport.Y);
        sc.viewport[2] = static_cast<float>(std::max<DWORD>(1u, m_viewport.Width));
        sc.viewport[3] = static_cast<float>(std::max<DWORD>(1u, m_viewport.Height));
        sc.camPos[0] = -(m_viewMat._41 * m_viewMat._11 + m_viewMat._42 * m_viewMat._12 + m_viewMat._43 * m_viewMat._13);
        sc.camPos[1] = -(m_viewMat._41 * m_viewMat._21 + m_viewMat._42 * m_viewMat._22 + m_viewMat._43 * m_viewMat._23);
        sc.camPos[2] = -(m_viewMat._41 * m_viewMat._31 + m_viewMat._42 * m_viewMat._32 + m_viewMat._43 * m_viewMat._33);
        sc.camPos[3] = 0.0f;
        UploadConstantBuffer(m_cbScene, &sc, sizeof(sc));
        m_cbSceneDirty = false;
    }

    const uint32_t vblend = m_renderStates[D3DRS_VERTEXBLEND];
    if (m_cbModelDirty) {
        CbModelData md{};
        std::memcpy(md.world, &m_worldMats[0], sizeof(md.world));
        ComputeUpper3x3InvTranspose(m_worldMats[0], md.worldInvT);

        md.matDiffuse[0]  = m_material.Diffuse.r;  md.matDiffuse[1]  = m_material.Diffuse.g;
        md.matDiffuse[2]  = m_material.Diffuse.b;  md.matDiffuse[3]  = m_material.Diffuse.a;
        md.matAmbient[0]  = m_material.Ambient.r;  md.matAmbient[1]  = m_material.Ambient.g;
        md.matAmbient[2]  = m_material.Ambient.b;  md.matAmbient[3]  = m_material.Ambient.a;
        md.matSpecular[0] = m_material.Specular.r; md.matSpecular[1] = m_material.Specular.g;
        md.matSpecular[2] = m_material.Specular.b; md.matSpecular[3] = m_material.Specular.a;
        md.matEmissive[0] = m_material.Emissive.r; md.matEmissive[1] = m_material.Emissive.g;
        md.matEmissive[2] = m_material.Emissive.b; md.matEmissive[3] = m_material.Emissive.a;
        UnpackD3DColor(m_renderStates[D3DRS_AMBIENT], md.globalAmbient);

        md.lightFlags[0] = m_renderStates[D3DRS_LIGHTING] ? 1.0f : 0.0f;
        md.lightFlags[1] = m_renderStates[D3DRS_SPECULARENABLE] ? 1.0f : 0.0f;
        md.lightFlags[2] = m_renderStates[D3DRS_COLORVERTEX] ? 1.0f : 0.0f;
        md.lightFlags[3] = m_material.Power;

        md.matSources[0] = m_renderStates[D3DRS_DIFFUSEMATERIALSOURCE];
        md.matSources[1] = m_renderStates[D3DRS_AMBIENTMATERIALSOURCE];
        md.matSources[2] = m_renderStates[D3DRS_SPECULARMATERIALSOURCE];
        md.matSources[3] = m_renderStates[D3DRS_EMISSIVEMATERIALSOURCE];

        md.miscVS[0] = m_renderStates[D3DRS_RANGEFOGENABLE] ? 1u : 0u;
        md.miscVS[1] = (vblend <= 3u) ? vblend : 0u;
        md.miscVS[2] = m_renderStates[D3DRS_INDEXEDVERTEXBLENDENABLE] ? 1u : 0u;
        md.miscVS[3] = m_renderStates[D3DRS_NORMALIZENORMALS] ? 1u : 0u;

        for (uint32_t i = 0; i < MAX_LIGHTS; ++i) {
            if (!m_lightEnabled[i]) continue;
            const D3DLIGHT8& l = m_lights[i];
            GpuLightCB& gl = md.lights[i];
            gl.diffuse[0] = l.Diffuse.r; gl.diffuse[1] = l.Diffuse.g; gl.diffuse[2] = l.Diffuse.b; gl.diffuse[3] = l.Diffuse.a;
            gl.specular[0] = l.Specular.r; gl.specular[1] = l.Specular.g; gl.specular[2] = l.Specular.b; gl.specular[3] = l.Specular.a;
            gl.ambient[0] = l.Ambient.r; gl.ambient[1] = l.Ambient.g; gl.ambient[2] = l.Ambient.b; gl.ambient[3] = l.Ambient.a;
            gl.posRange[0] = l.Position.x; gl.posRange[1] = l.Position.y; gl.posRange[2] = l.Position.z; gl.posRange[3] = l.Range;
            gl.dirFalloff[0] = l.Direction.x; gl.dirFalloff[1] = l.Direction.y; gl.dirFalloff[2] = l.Direction.z; gl.dirFalloff[3] = l.Falloff;
            gl.atten[0] = l.Attenuation0; gl.atten[1] = l.Attenuation1; gl.atten[2] = l.Attenuation2; gl.atten[3] = 0.0f;
            gl.spotAndType[0] = std::cos(std::clamp(l.Theta, 0.0f, 3.14159265f) * 0.5f);
            gl.spotAndType[1] = std::cos(std::clamp(l.Phi,   0.0f, 3.14159265f) * 0.5f);
            gl.spotAndType[2] = static_cast<float>(l.Type);
            gl.spotAndType[3] = 1.0f;
        }
        UploadConstantBuffer(m_cbModel, &md, sizeof(md));
        m_cbModelDirty = false;
    }

    if (vblend > 0u && vblend <= 3u && m_cbBonesDirty) {
        CbBonesData bd{};
        for (uint32_t i = 0; i < MAX_WORLD_MATS; ++i) {
            std::memcpy(bd.bones[i], &m_worldMats[i], sizeof(float) * 16);
        }
        UploadConstantBuffer(m_cbBones, &bd, sizeof(bd));
        m_cbBonesDirty = false;
    }

    uint32_t activeStages = 0;
    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        if (m_tss[s][D3DTSS_COLOROP] <= D3DTOP_DISABLE && m_tss[s][D3DTSS_ALPHAOP] <= D3DTOP_DISABLE) {
            break;
        }
        activeStages = s + 1u;
    }

    if (m_cbPixelDirty) {
        CbPixelData px{};
        UnpackD3DColor(m_renderStates[D3DRS_FOGCOLOR], px.fogColor);
        const uint32_t fogMode = (m_renderStates[D3DRS_FOGTABLEMODE] != D3DFOG_NONE)
            ? m_renderStates[D3DRS_FOGTABLEMODE]
            : m_renderStates[D3DRS_FOGVERTEXMODE];
        px.fogParams[0] = BitsToFloat(m_renderStates[D3DRS_FOGSTART]);
        px.fogParams[1] = BitsToFloat(m_renderStates[D3DRS_FOGEND]);
        px.fogParams[2] = BitsToFloat(m_renderStates[D3DRS_FOGDENSITY]);
        px.fogParams[3] = static_cast<float>(fogMode);
        UnpackD3DColor(m_renderStates[D3DRS_TEXTUREFACTOR], px.texFactor);

        px.pixelFlags[0]  = m_renderStates[D3DRS_ALPHATESTENABLE] ? 1u : 0u;
        px.pixelFlags[1]  = m_renderStates[D3DRS_ALPHAFUNC];
        px.pixelFlags[2]  = m_renderStates[D3DRS_ALPHAREF] & 0xFFu;
        px.pixelFlags[3]  = m_renderStates[D3DRS_FOGENABLE] ? 1u : 0u;

        px.pixelFlags2[0] = m_renderStates[D3DRS_SPECULARENABLE] ? 1u : 0u;
        px.pixelFlags2[1] = isRHW ? 1u : 0u;
        px.pixelFlags2[2] = activeStages;
        px.pixelFlags2[3] = m_currentPalette;
        UploadConstantBuffer(m_cbPixel, &px, sizeof(px));
        m_cbPixelDirty = false;
    }

    if (m_cbStagesDirty) {
        CbStagesData sd{};
        for (uint32_t s = 0; s < activeStages; ++s) {
            GpuTexStageCB& g = sd.stages[s];
            std::memcpy(g.texTransform, &m_texMat[s], sizeof(g.texTransform));
            g.ops[0]      = m_tss[s][D3DTSS_COLOROP];
            g.ops[1]      = m_tss[s][D3DTSS_COLORARG1];
            g.ops[2]      = m_tss[s][D3DTSS_COLORARG2];
            g.ops[3]      = m_tss[s][D3DTSS_COLORARG0];
            g.alphaOps[0] = m_tss[s][D3DTSS_ALPHAOP];
            g.alphaOps[1] = m_tss[s][D3DTSS_ALPHAARG1];
            g.alphaOps[2] = m_tss[s][D3DTSS_ALPHAARG2];
            g.alphaOps[3] = m_tss[s][D3DTSS_ALPHAARG0];
            g.misc[0]     = m_tss[s][D3DTSS_RESULTARG];
            g.misc[1]     = m_tss[s][D3DTSS_TEXCOORDINDEX];
            g.misc[2]     = m_tss[s][D3DTSS_TEXTURETRANSFORMFLAGS];
            uint32_t flg  = 0;
            if (m_boundTextures[s] && m_boundTextures[s]->GetSRV()) {
                flg |= 1u;
                if (m_boundTextures[s]->IsPalettized()) flg |= 2u;
            }
            g.misc[3]     = flg;
        }
        UploadConstantBuffer(m_cbStages, &sd, sizeof(sd));
        m_cbStagesDirty = false;
    }

    for (uint32_t s = 0; s < activeStages; ++s) {
        if (m_srvDirty[s]) {
            ID3D11ShaderResourceView* srv = m_boundTextures[s] ? m_boundTextures[s]->GetSRV() : nullptr;
            if (srv != m_boundSRVs[s]) {
                m_ctx11->PSSetShaderResources(s, 1, &srv);
                m_boundSRVs[s] = srv;
            }
            m_srvDirty[s] = false;
        }
        if (m_sampDirty[s]) {
            SamplerKey sk{};
            sk.addressU      = static_cast<uint8_t>(m_tss[s][VCD3DTSS_ADDRESSU]);
            sk.addressV      = static_cast<uint8_t>(m_tss[s][VCD3DTSS_ADDRESSV]);
            sk.addressW      = static_cast<uint8_t>(m_tss[s][VCD3DTSS_ADDRESSW]);
            sk.minFilter     = static_cast<uint8_t>(m_tss[s][VCD3DTSS_MINFILTER]);
            sk.magFilter     = static_cast<uint8_t>(m_tss[s][VCD3DTSS_MAGFILTER]);
            sk.mipFilter     = static_cast<uint8_t>(m_tss[s][VCD3DTSS_MIPFILTER]);
            sk.maxAnisotropy = static_cast<uint8_t>(std::min<DWORD>(16u, m_tss[s][VCD3DTSS_MAXANISOTROPY]));
            sk.maxMipLevel   = static_cast<uint8_t>(std::min<DWORD>(15u, m_tss[s][VCD3DTSS_MAXMIPLEVEL]));
            sk.borderColor   = m_tss[s][VCD3DTSS_BORDERCOLOR];
            sk.mipLodBias    = BitsToFloat(m_tss[s][VCD3DTSS_MIPMAPLODBIAS]);
            ID3D11SamplerState* samp = m_stateCache.GetSamplerState(sk);
            if (samp && samp != m_boundSamplers[s]) {
                m_ctx11->PSSetSamplers(s, 1, &samp);
                m_boundSamplers[s] = samp;
            }
            m_sampDirty[s] = false;
        }
    }

    return true;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) {
    if (PrimitiveCount == 0 || !m_streamVB) return D3D_OK;

    const uint32_t activeFvf = m_currentFvf ? m_currentFvf : m_streamVB->GetFVF();
    bool isRHW = false;
    if (!PrepareDrawState(activeFvf, isRHW)) return D3D_OK;

    ID3D11Buffer* vb = m_streamVB->GetD3D11Buffer();
    UINT stride = m_streamStride ? m_streamStride : StateCache::CalcFvfStride(activeFvf);
    UINT offset = 0;
    m_ctx11->IASetVertexBuffers(0, 1, &vb, &stride, &offset);

    if (PrimitiveType == D3DPT_TRIANGLEFAN) {
        ID3D11Buffer* fanIB = m_ring.GetStaticFanIB(m_dev11, PrimitiveCount);
        if (!fanIB) return D3D_OK;
        m_ctx11->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_ctx11->IASetIndexBuffer(fanIB, DXGI_FORMAT_R32_UINT, 0);
        m_ctx11->DrawIndexed(PrimitiveCount * 3u, 0, static_cast<INT>(StartVertex));
    } else {
        const uint32_t vCount = PrimToVertexCount(PrimitiveType, PrimitiveCount);
        if (vCount == 0) return D3D_OK;
        m_ctx11->IASetPrimitiveTopology(ToD3D11Topology(PrimitiveType));
        m_ctx11->Draw(vCount, StartVertex);
    }

    m_frameDrawCalls++;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT MinIndex, UINT NumVertices,
                                                                   UINT StartIndex, UINT PrimitiveCount) {
    if (PrimitiveCount == 0 || !m_streamVB || !m_indexBuffer) return D3D_OK;

    const uint32_t activeFvf = m_currentFvf ? m_currentFvf : m_streamVB->GetFVF();
    bool isRHW = false;
    if (!PrepareDrawState(activeFvf, isRHW)) return D3D_OK;

    ID3D11Buffer* vb = m_streamVB->GetD3D11Buffer();
    UINT stride = m_streamStride ? m_streamStride : StateCache::CalcFvfStride(activeFvf);
    UINT offset = 0;
    m_ctx11->IASetVertexBuffers(0, 1, &vb, &stride, &offset);

    if (PrimitiveType == D3DPT_TRIANGLEFAN) {
        std::vector<uint8_t> rawIdx;
        if (!m_indexBuffer->ReadbackIndices(StartIndex, PrimitiveCount + 2u, rawIdx)) return D3D_OK;
        uint32_t firstIdx = 0;
        ID3D11Buffer* ringIB = m_ring.UploadIndexedFan(m_ctx11, rawIdx.data(), m_indexBuffer->Is32Bit(), PrimitiveCount, firstIdx);
        if (!ringIB) return D3D_OK;
        m_ctx11->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_ctx11->IASetIndexBuffer(ringIB, DXGI_FORMAT_R32_UINT, 0);
        m_ctx11->DrawIndexed(PrimitiveCount * 3u, firstIdx, static_cast<INT>(m_baseVertexIndex));
    } else {
        const uint32_t iCount = PrimToVertexCount(PrimitiveType, PrimitiveCount);
        if (iCount == 0) return D3D_OK;
        m_ctx11->IASetPrimitiveTopology(ToD3D11Topology(PrimitiveType));
        m_ctx11->IASetIndexBuffer(m_indexBuffer->GetD3D11Buffer(), m_indexBuffer->GetDXGIFormat(), 0);
        m_ctx11->DrawIndexed(iCount, StartIndex, static_cast<INT>(m_baseVertexIndex));
    }

    m_frameDrawCalls++;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount,
                                                              const void* pVertexStreamZeroData, UINT VertexStreamZeroStride) {
    if (PrimitiveCount == 0 || !pVertexStreamZeroData || VertexStreamZeroStride == 0) return D3D_OK;

    const uint32_t vCount = PrimToVertexCount(PrimitiveType, PrimitiveCount);
    if (vCount == 0) return D3D_OK;

    bool isRHW = false;
    if (!PrepareDrawState(m_currentFvf, isRHW)) return D3D_OK;

    uint32_t vbOff = 0;
    ID3D11Buffer* vb = m_ring.UploadVertices(m_ctx11, pVertexStreamZeroData, vCount * VertexStreamZeroStride, vbOff);
    if (!vb) return D3D_OK;

    UINT stride = VertexStreamZeroStride;
    m_ctx11->IASetVertexBuffers(0, 1, &vb, &stride, &vbOff);

    if (PrimitiveType == D3DPT_TRIANGLEFAN) {
        ID3D11Buffer* fanIB = m_ring.GetStaticFanIB(m_dev11, PrimitiveCount);
        if (fanIB) {
            m_ctx11->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            m_ctx11->IASetIndexBuffer(fanIB, DXGI_FORMAT_R32_UINT, 0);
            m_ctx11->DrawIndexed(PrimitiveCount * 3u, 0, 0);
        }
    } else {
        m_ctx11->IASetPrimitiveTopology(ToD3D11Topology(PrimitiveType));
        m_ctx11->Draw(vCount, 0);
    }

    // D3D8 spec: DrawPrimitiveUP resets stream 0 to NULL
    if (m_streamVB) { m_streamVB->Release(); m_streamVB = nullptr; }
    m_streamStride = 0;

    m_frameDrawCalls++;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DDevice8_11::DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex,
                                                                     UINT NumVertexIndices, UINT PrimitiveCount,
                                                                     const void* pIndexData, D3DFORMAT IndexDataFormat,
                                                                     const void* pVertexStreamZeroData, UINT VertexStreamZeroStride) {
    if (PrimitiveCount == 0 || NumVertexIndices == 0 || !pIndexData || !pVertexStreamZeroData || VertexStreamZeroStride == 0) {
        return D3D_OK;
    }

    const uint32_t iCount = PrimToVertexCount(PrimitiveType, PrimitiveCount);
    if (iCount == 0) return D3D_OK;

    bool isRHW = false;
    if (!PrepareDrawState(m_currentFvf, isRHW)) return D3D_OK;

    // Upload only [MinVertexIndex, MinVertexIndex + NumVertexIndices) and pass BaseVertex = -MinVertexIndex
    const auto* vPtr = static_cast<const uint8_t*>(pVertexStreamZeroData) + static_cast<size_t>(MinVertexIndex) * VertexStreamZeroStride;
    uint32_t vbOff = 0;
    ID3D11Buffer* vb = m_ring.UploadVertices(m_ctx11, vPtr, NumVertexIndices * VertexStreamZeroStride, vbOff);
    if (!vb) return D3D_OK;

    UINT stride = VertexStreamZeroStride;
    m_ctx11->IASetVertexBuffers(0, 1, &vb, &stride, &vbOff);

    const bool is32 = (IndexDataFormat == D3DFMT_INDEX32);
    const INT baseVert = -static_cast<INT>(MinVertexIndex);

    if (PrimitiveType == D3DPT_TRIANGLEFAN) {
        uint32_t firstIdx = 0;
        ID3D11Buffer* ib = m_ring.UploadIndexedFan(m_ctx11, pIndexData, is32, PrimitiveCount, firstIdx);
        if (ib) {
            m_ctx11->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            m_ctx11->IASetIndexBuffer(ib, DXGI_FORMAT_R32_UINT, 0);
            m_ctx11->DrawIndexed(PrimitiveCount * 3u, firstIdx, baseVert);
        }
    } else {
        const uint32_t idxBytes = iCount * (is32 ? 4u : 2u);
        uint32_t ibOff = 0;
        ID3D11Buffer* ib = m_ring.UploadIndices(m_ctx11, pIndexData, idxBytes, ibOff);
        if (ib) {
            m_ctx11->IASetPrimitiveTopology(ToD3D11Topology(PrimitiveType));
            m_ctx11->IASetIndexBuffer(ib, is32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT, ibOff);
            m_ctx11->DrawIndexed(iCount, 0, baseVert);
        }
    }

    // D3D8 spec: DrawIndexedPrimitiveUP resets stream 0 and bound IB to NULL
    if (m_streamVB)    { m_streamVB->Release();    m_streamVB = nullptr; }
    if (m_indexBuffer) { m_indexBuffer->Release(); m_indexBuffer = nullptr; }
    m_streamStride = 0;
    m_baseVertexIndex = 0;

    m_frameDrawCalls++;
    return D3D_OK;
}

// ============================================================================
// Resource Destruction Notifications & Interop Helpers
// ============================================================================
void Direct3DDevice8_11::OnTextureDestroyed(Direct3DTexture8_11* tex) {
    for (uint32_t s = 0; s < MAX_TEX_STAGES; ++s) {
        if (m_boundTextures[s] == tex) {
            m_boundTextures[s] = nullptr;
            m_srvDirty[s] = true;
            m_cbStagesDirty = true;
        }
    }
}

void Direct3DDevice8_11::OnVertexBufferDestroyed(Direct3DVertexBuffer8_11* vb) {
    if (m_streamVB == vb) m_streamVB = nullptr;
}

void Direct3DDevice8_11::OnIndexBufferDestroyed(Direct3DIndexBuffer8_11* ib) {
    if (m_indexBuffer == ib) m_indexBuffer = nullptr;
}

void Direct3DDevice8_11::PollBackbufferScreenshot() {
    std::string triggerPath = g_cfg.baseDir + "VCDX11_shot.txt";
    FILE* f = fopen(triggerPath.c_str(), "rb");
    if (!f) return;
    char outPath[512]{};
    size_t n = fread(outPath, 1, sizeof(outPath) - 1, f);
    fclose(f);
    DeleteFileA(triggerPath.c_str());

    while (n > 0 && (outPath[n - 1] == '\r' || outPath[n - 1] == '\n' || outPath[n - 1] == ' ' || outPath[n - 1] == '\t')) {
        outPath[--n] = '\0';
    }
    if (n > 0) {
        if (SaveBackbufferToBmp(outPath)) {
            Logger::Log("Captured direct GPU backbuffer screenshot: %s (%ux%u)",
                outPath, m_pp.BackBufferWidth, m_pp.BackBufferHeight);
        } else {
            Logger::Log("ERROR: Failed to capture direct GPU backbuffer screenshot: %s", outPath);
        }
    }
}

bool Direct3DDevice8_11::SaveBackbufferToBmp(const char* outPath) {
    if (!outPath || !m_backBufferTex || !m_dev11 || !m_ctx11) return false;

    D3D11_TEXTURE2D_DESC desc{};
    m_backBufferTex->GetDesc(&desc);

    D3D11_TEXTURE2D_DESC stgDesc = desc;
    stgDesc.Usage = D3D11_USAGE_STAGING;
    stgDesc.BindFlags = 0;
    stgDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stgDesc.MiscFlags = 0;

    ID3D11Texture2D* stg = nullptr;
    if (FAILED(m_dev11->CreateTexture2D(&stgDesc, nullptr, &stg)) || !stg) return false;
    m_ctx11->CopyResource(stg, m_backBufferTex);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(m_ctx11->Map(stg, 0, D3D11_MAP_READ, 0, &mapped))) {
        stg->Release();
        return false;
    }

    const uint32_t w = desc.Width;
    const uint32_t h = desc.Height;
    const uint32_t bmpRowBytes = (w * 3u + 3u) & ~3u;
    const uint32_t imgBytes = bmpRowBytes * h;

    BITMAPFILEHEADER bfh{};
    bfh.bfType = 0x4D42; // 'BM'
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    bfh.bfSize = bfh.bfOffBits + imgBytes;

    BITMAPINFOHEADER bih{};
    bih.biSize = sizeof(BITMAPINFOHEADER);
    bih.biWidth = static_cast<LONG>(w);
    bih.biHeight = static_cast<LONG>(h); // bottom-up BMP
    bih.biPlanes = 1;
    bih.biBitCount = 24;
    bih.biCompression = BI_RGB;
    bih.biSizeImage = imgBytes;

    std::vector<uint8_t> row(bmpRowBytes, 0);
    const bool isRgba = (desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM || desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);

    std::string tmpPath = std::string(outPath) + ".tmp";
    FILE* f = fopen(tmpPath.c_str(), "wb");
    bool ok = false;
    if (f) {
        fwrite(&bfh, sizeof(bfh), 1, f);
        fwrite(&bih, sizeof(bih), 1, f);
        const auto* base = static_cast<const uint8_t*>(mapped.pData);
        for (uint32_t y = 0; y < h; ++y) {
            const uint8_t* srcRow = base + static_cast<size_t>(h - 1u - y) * mapped.RowPitch;
            for (uint32_t x = 0; x < w; ++x) {
                if (isRgba) {
                    row[x * 3u + 0u] = srcRow[x * 4u + 2u]; // B
                    row[x * 3u + 1u] = srcRow[x * 4u + 1u]; // G
                    row[x * 3u + 2u] = srcRow[x * 4u + 0u]; // R
                } else {
                    row[x * 3u + 0u] = srcRow[x * 4u + 0u]; // B
                    row[x * 3u + 1u] = srcRow[x * 4u + 1u]; // G
                    row[x * 3u + 2u] = srcRow[x * 4u + 2u]; // R
                }
            }
            fwrite(row.data(), 1, bmpRowBytes, f);
        }
        fclose(f);
        ok = (MoveFileExA(tmpPath.c_str(), outPath, MOVEFILE_REPLACE_EXISTING) != 0);
    }

    m_ctx11->Unmap(stg, 0);
    stg->Release();
    return ok;
}

} // namespace vcdx11
