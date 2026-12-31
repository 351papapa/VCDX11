#include "Direct3D8.h"
#include "D3D11Device8.h"
#include "FormatMap.h"
#include "../core/Logger.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace vcdx11 {

Direct3D8_11::Direct3D8_11() = default;

Direct3D8_11::~Direct3D8_11() {
    for (auto& a : m_adapters) {
        if (a.adapter) {
            a.adapter->Release();
            a.adapter = nullptr;
        }
    }
    m_adapters.clear();
    if (m_factory) {
        m_factory->Release();
        m_factory = nullptr;
    }
}

bool Direct3D8_11::Initialize() {
    HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&m_factory));
    if (FAILED(hr) || !m_factory) {
        Logger::Log("ERROR: CreateDXGIFactory1 failed hr=0x%08X", static_cast<uint32_t>(hr));
        return false;
    }

    for (UINT i = 0; ; ++i) {
        IDXGIAdapter1* adapter = nullptr;
        if (m_factory->EnumAdapters1(i, &adapter) == DXGI_ERROR_NOT_FOUND) break;
        if (!adapter) break;

        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        // Skip software WARP adapter unless no hardware adapter exists
        if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0 && !m_adapters.empty()) {
            adapter->Release();
            continue;
        }
        // Skip secondary/headless adapters with no connected display output once primary adapter is found
        IDXGIOutput* probeOut = nullptr;
        bool hasOutput = SUCCEEDED(adapter->EnumOutputs(0, &probeOut)) && probeOut != nullptr;
        if (probeOut) probeOut->Release();
        if (!hasOutput && !m_adapters.empty()) {
            adapter->Release();
            continue;
        }

        AdapterEntry entry{};
        entry.adapter = adapter;
        entry.desc = desc;
        EnumerateModesForAdapter(entry);

        char nameBuf[256]{};
        WideCharToMultiByte(CP_ACP, 0, desc.Description, -1, nameBuf, sizeof(nameBuf), nullptr, nullptr);
        Logger::Log("DXGI Adapter %u: %s | VRAM=%.0f MB | Modes=%zu",
            i, nameBuf, static_cast<double>(desc.DedicatedVideoMemory) / (1024.0 * 1024.0), entry.modes.size());
        m_adapters.push_back(std::move(entry));
    }

    if (m_adapters.empty()) {
        Logger::Log("ERROR: No DXGI adapters enumerated!");
        return false;
    }
    return true;
}

void Direct3D8_11::EnumerateModesForAdapter(AdapterEntry& entry) {
    struct ModeKey {
        uint32_t w, h, hz;
        D3DFORMAT fmt;
        bool operator==(const ModeKey& o) const { return w == o.w && h == o.h && hz == o.hz && fmt == o.fmt; }
    };
    std::vector<ModeKey> seen;

    auto addMode = [&](uint32_t w, uint32_t h, uint32_t hz, D3DFORMAT fmt) {
        if (w < 640 || h < 480) return;
        if (hz == 0) hz = 60;
        ModeKey k{ w, h, hz, fmt };
        for (const auto& s : seen) {
            if (s == k) return;
        }
        seen.push_back(k);
        D3DDISPLAYMODE m{};
        m.Width = w;
        m.Height = h;
        m.RefreshRate = hz;
        m.Format = fmt;
        entry.modes.push_back(m);
    };

    IDXGIOutput* output = nullptr;
    if (SUCCEEDED(entry.adapter->EnumOutputs(0, &output)) && output) {
        DXGI_OUTPUT_DESC od{};
        if (SUCCEEDED(output->GetDesc(&od))) {
            entry.monitor = od.Monitor;
        }

        UINT numModes = 0;
        if (SUCCEEDED(output->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, 0, &numModes, nullptr)) && numModes > 0) {
            std::vector<DXGI_MODE_DESC> dxgiModes(numModes);
            if (SUCCEEDED(output->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, 0, &numModes, dxgiModes.data()))) {
                for (const auto& dm : dxgiModes) {
                    uint32_t hz = (dm.RefreshRate.Denominator > 0)
                        ? static_cast<uint32_t>((dm.RefreshRate.Numerator + dm.RefreshRate.Denominator / 2) / dm.RefreshRate.Denominator)
                        : 60u;
                    // Expose both 32-bit X8R8G8B8 and 16-bit R5G6B5 for GTA VC mode selector
                    addMode(dm.Width, dm.Height, hz, D3DFMT_X8R8G8B8);
                    addMode(dm.Width, dm.Height, hz, D3DFMT_R5G6B5);
                }
            }
        }
        output->Release();
    }

    // Always ensure current desktop resolution is present
    DEVMODEA dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm)) {
        addMode(dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency ? dm.dmDisplayFrequency : 60u, D3DFMT_X8R8G8B8);
        addMode(dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency ? dm.dmDisplayFrequency : 60u, D3DFMT_R5G6B5);
    }

    // Fallback common modes if output enumeration returned none (e.g. headless)
    if (entry.modes.empty()) {
        addMode(1280, 720, 60, D3DFMT_X8R8G8B8);
        addMode(1920, 1080, 60, D3DFMT_X8R8G8B8);
    }

    // Sort modes cleanly by format, width, height, refresh rate
    std::sort(entry.modes.begin(), entry.modes.end(), [](const D3DDISPLAYMODE& a, const D3DDISPLAYMODE& b) {
        if (a.Format != b.Format) return a.Format < b.Format;
        if (a.Width != b.Width) return a.Width < b.Width;
        if (a.Height != b.Height) return a.Height < b.Height;
        return a.RefreshRate < b.RefreshRate;
    });
}

IDXGIAdapter1* Direct3D8_11::GetDXGIAdapter(UINT adapter) const {
    if (adapter < m_adapters.size()) return m_adapters[adapter].adapter;
    return m_adapters.empty() ? nullptr : m_adapters[0].adapter;
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3D8)) {
        AddRef();
        *ppvObj = static_cast<IDirect3D8*>(this);
        return S_OK;
    }
    *ppvObj = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE Direct3D8_11::AddRef() {
    return m_refCount.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE Direct3D8_11::Release() {
    ULONG rc = m_refCount.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (rc == 0) delete this;
    return rc;
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::RegisterSoftwareDevice(void*) { return D3D_OK; }

UINT STDMETHODCALLTYPE Direct3D8_11::GetAdapterCount() {
    return static_cast<UINT>(m_adapters.size());
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::GetAdapterIdentifier(UINT Adapter, DWORD, D3DADAPTER_IDENTIFIER8* pIdentifier) {
    if (!pIdentifier || Adapter >= m_adapters.size()) return D3DERR_INVALIDCALL;
    std::memset(pIdentifier, 0, sizeof(*pIdentifier));
    const auto& d = m_adapters[Adapter].desc;
    snprintf(pIdentifier->Driver, sizeof(pIdentifier->Driver), "vcdx11_d3d8.dll");
    WideCharToMultiByte(CP_ACP, 0, d.Description, -1, pIdentifier->Description, sizeof(pIdentifier->Description), nullptr, nullptr);
    pIdentifier->VendorId = d.VendorId;
    pIdentifier->DeviceId = d.DeviceId;
    pIdentifier->SubSysId = d.SubSysId;
    pIdentifier->Revision = d.Revision;
    pIdentifier->DriverVersion.QuadPart = 0x0001000000000001LL;
    pIdentifier->WHQLLevel = 0;
    return D3D_OK;
}

UINT STDMETHODCALLTYPE Direct3D8_11::GetAdapterModeCount(UINT Adapter) {
    if (Adapter >= m_adapters.size()) return 0;
    return static_cast<UINT>(m_adapters[Adapter].modes.size());
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::EnumAdapterModes(UINT Adapter, UINT Mode, D3DDISPLAYMODE* pMode) {
    if (!pMode || Adapter >= m_adapters.size() || Mode >= m_adapters[Adapter].modes.size()) {
        return D3DERR_INVALIDCALL;
    }
    *pMode = m_adapters[Adapter].modes[Mode];
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE* pMode) {
    if (!pMode || Adapter >= m_adapters.size()) return D3DERR_INVALIDCALL;
    DEVMODEA dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm)) {
        pMode->Width = dm.dmPelsWidth;
        pMode->Height = dm.dmPelsHeight;
        pMode->RefreshRate = dm.dmDisplayFrequency ? dm.dmDisplayFrequency : 60u;
        pMode->Format = D3DFMT_X8R8G8B8;
        return D3D_OK;
    }
    pMode->Width = 1920;
    pMode->Height = 1080;
    pMode->RefreshRate = 60;
    pMode->Format = D3DFMT_X8R8G8B8;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::CheckDeviceType(UINT Adapter, D3DDEVTYPE CheckType,
                                                        D3DFORMAT DisplayFormat, D3DFORMAT BackBufferFormat, BOOL) {
    if (Adapter >= m_adapters.size() || CheckType != D3DDEVTYPE_HAL) return D3DERR_NOTAVAILABLE;
    if (DisplayFormat != D3DFMT_X8R8G8B8 && DisplayFormat != D3DFMT_A8R8G8B8 && DisplayFormat != D3DFMT_R5G6B5) {
        return D3DERR_NOTAVAILABLE;
    }
    if (BackBufferFormat != D3DFMT_X8R8G8B8 && BackBufferFormat != D3DFMT_A8R8G8B8 && BackBufferFormat != D3DFMT_R5G6B5) {
        return D3DERR_NOTAVAILABLE;
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::CheckDeviceFormat(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT,
                                                          DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat) {
    if (Adapter >= m_adapters.size() || DeviceType != D3DDEVTYPE_HAL) return D3DERR_NOTAVAILABLE;

    if (Usage & D3DUSAGE_DEPTHSTENCIL) {
        return IsSupportedDepthFormat(CheckFormat) ? D3D_OK : D3DERR_NOTAVAILABLE;
    }
    if (Usage & D3DUSAGE_RENDERTARGET) {
        if (CheckFormat == D3DFMT_A8R8G8B8 || CheckFormat == D3DFMT_X8R8G8B8 || CheckFormat == D3DFMT_R5G6B5) {
            return D3D_OK;
        }
        return D3DERR_NOTAVAILABLE;
    }
    if (RType == D3DRTYPE_TEXTURE || RType == D3DRTYPE_SURFACE || RType == D3DRTYPE_CUBETEXTURE) {
        return IsSupportedTextureFormat(CheckFormat) ? D3D_OK : D3DERR_NOTAVAILABLE;
    }
    return D3DERR_NOTAVAILABLE;
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::CheckDeviceMultiSampleType(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT,
                                                                   BOOL, D3DMULTISAMPLE_TYPE MultiSampleType) {
    if (Adapter >= m_adapters.size() || DeviceType != D3DDEVTYPE_HAL) return D3DERR_NOTAVAILABLE;
    return (MultiSampleType == D3DMULTISAMPLE_NONE) ? D3D_OK : D3DERR_NOTAVAILABLE;
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::CheckDepthStencilMatch(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT,
                                                               D3DFORMAT, D3DFORMAT DepthStencilFormat) {
    if (Adapter >= m_adapters.size() || DeviceType != D3DDEVTYPE_HAL) return D3DERR_NOTAVAILABLE;
    return IsSupportedDepthFormat(DepthStencilFormat) ? D3D_OK : D3DERR_NOTAVAILABLE;
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::GetDeviceCaps(UINT Adapter, D3DDEVTYPE DeviceType, D3DCAPS8* pCaps) {
    if (!pCaps || Adapter >= m_adapters.size()) return D3DERR_INVALIDCALL;
    std::memset(pCaps, 0, sizeof(*pCaps));

    pCaps->DeviceType = DeviceType;
    pCaps->AdapterOrdinal = Adapter;
    pCaps->Caps = 0;
    pCaps->Caps2 = D3DCAPS2_CANRENDERWINDOWED | D3DCAPS2_FULLSCREENGAMMA | D3DCAPS2_DYNAMICTEXTURES;
    pCaps->Caps3 = D3DCAPS3_ALPHA_FULLSCREEN_FLIP_OR_DISCARD;
    pCaps->PresentationIntervals = D3DPRESENT_INTERVAL_DEFAULT | D3DPRESENT_INTERVAL_ONE | D3DPRESENT_INTERVAL_IMMEDIATE;
    pCaps->CursorCaps = D3DCURSORCAPS_COLOR;
    pCaps->DevCaps = D3DDEVCAPS_EXECUTESYSTEMMEMORY | D3DDEVCAPS_EXECUTEVIDEOMEMORY |
                     D3DDEVCAPS_TLVERTEXSYSTEMMEMORY | D3DDEVCAPS_TLVERTEXVIDEOMEMORY |
                     D3DDEVCAPS_TEXTUREVIDEOMEMORY | D3DDEVCAPS_DRAWPRIMTLVERTEX |
                     D3DDEVCAPS_CANRENDERAFTERFLIP | D3DDEVCAPS_HWRASTERIZATION |
                     D3DDEVCAPS_HWTRANSFORMANDLIGHT | D3DDEVCAPS_PUREDEVICE |
                     D3DDEVCAPS_DRAWPRIMITIVES2 | D3DDEVCAPS_DRAWPRIMITIVES2EX;

    pCaps->PrimitiveMiscCaps = D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW |
                               D3DPMISCCAPS_CULLCCW | D3DPMISCCAPS_COLORWRITEENABLE |
                               D3DPMISCCAPS_TSSARGTEMP | D3DPMISCCAPS_BLENDOP;
    pCaps->RasterCaps = D3DPRASTERCAPS_DITHER | D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_FOGVERTEX |
                        D3DPRASTERCAPS_FOGTABLE | D3DPRASTERCAPS_MIPMAPLODBIAS | D3DPRASTERCAPS_ZBIAS |
                        D3DPRASTERCAPS_ANISOTROPY | D3DPRASTERCAPS_FOGRANGE | D3DPRASTERCAPS_WFOG |
                        D3DPRASTERCAPS_ZFOG;
    pCaps->ZCmpCaps = D3DPCMPCAPS_NEVER | D3DPCMPCAPS_LESS | D3DPCMPCAPS_EQUAL | D3DPCMPCAPS_LESSEQUAL |
                      D3DPCMPCAPS_GREATER | D3DPCMPCAPS_NOTEQUAL | D3DPCMPCAPS_GREATEREQUAL | D3DPCMPCAPS_ALWAYS;
    pCaps->AlphaCmpCaps = pCaps->ZCmpCaps;
    pCaps->SrcBlendCaps = D3DPBLENDCAPS_ZERO | D3DPBLENDCAPS_ONE | D3DPBLENDCAPS_SRCCOLOR | D3DPBLENDCAPS_INVSRCCOLOR |
                          D3DPBLENDCAPS_SRCALPHA | D3DPBLENDCAPS_INVSRCALPHA | D3DPBLENDCAPS_DESTALPHA |
                          D3DPBLENDCAPS_INVDESTALPHA | D3DPBLENDCAPS_DESTCOLOR | D3DPBLENDCAPS_INVDESTCOLOR |
                          D3DPBLENDCAPS_SRCALPHASAT;
    pCaps->DestBlendCaps = pCaps->SrcBlendCaps;
    pCaps->ShadeCaps = D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_SPECULARGOURAUDRGB |
                       D3DPSHADECAPS_ALPHAGOURAUDBLEND | D3DPSHADECAPS_FOGGOURAUD;
    pCaps->TextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_ALPHAPALETTE |
                         D3DPTEXTURECAPS_CUBEMAP | D3DPTEXTURECAPS_MIPMAP | D3DPTEXTURECAPS_MIPCUBEMAP |
                         D3DPTEXTURECAPS_PROJECTED | D3DPTEXTURECAPS_TEXREPEATNOTSCALEDBYSIZE;
    pCaps->TextureFilterCaps = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MINFANISOTROPIC |
                               D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR |
                               D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR | D3DPTFILTERCAPS_MAGFANISOTROPIC;
    pCaps->CubeTextureFilterCaps = pCaps->TextureFilterCaps;
    pCaps->VolumeTextureFilterCaps = pCaps->TextureFilterCaps;
    pCaps->TextureAddressCaps = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP |
                                D3DPTADDRESSCAPS_BORDER | D3DPTADDRESSCAPS_INDEPENDENTUV;
    pCaps->VolumeTextureAddressCaps = pCaps->TextureAddressCaps;
    pCaps->LineCaps = D3DLINECAPS_TEXTURE | D3DLINECAPS_ZTEST | D3DLINECAPS_BLEND | D3DLINECAPS_ALPHACMP | D3DLINECAPS_FOG;

    // Match GTA VC RW 3.4 + RwMesh32VC (>65535 DFF32) expectations
    pCaps->MaxTextureWidth = 16384;
    pCaps->MaxTextureHeight = 16384;
    pCaps->MaxVolumeExtent = 2048;
    pCaps->MaxTextureRepeat = 8192;
    pCaps->MaxTextureAspectRatio = 16384;
    pCaps->MaxAnisotropy = 16;
    pCaps->MaxVertexW = 1e10f;
    pCaps->GuardBandLeft = -8192.0f;
    pCaps->GuardBandTop = -8192.0f;
    pCaps->GuardBandRight = 8192.0f;
    pCaps->GuardBandBottom = 8192.0f;
    pCaps->ExtentsAdjust = 0.0f;
    pCaps->StencilCaps = D3DSTENCILCAPS_KEEP | D3DSTENCILCAPS_ZERO | D3DSTENCILCAPS_REPLACE |
                         D3DSTENCILCAPS_INCRSAT | D3DSTENCILCAPS_DECRSAT | D3DSTENCILCAPS_INVERT |
                         D3DSTENCILCAPS_INCR | D3DSTENCILCAPS_DECR;
    pCaps->FVFCaps = D3DFVFCAPS_TEXCOORDCOUNTMASK | D3DFVFCAPS_DONOTSTRIPELEMENTS;
    pCaps->TextureOpCaps = D3DTEXOPCAPS_DISABLE | D3DTEXOPCAPS_SELECTARG1 | D3DTEXOPCAPS_SELECTARG2 |
                           D3DTEXOPCAPS_MODULATE | D3DTEXOPCAPS_MODULATE2X | D3DTEXOPCAPS_MODULATE4X |
                           D3DTEXOPCAPS_ADD | D3DTEXOPCAPS_ADDSIGNED | D3DTEXOPCAPS_ADDSIGNED2X |
                           D3DTEXOPCAPS_SUBTRACT | D3DTEXOPCAPS_ADDSMOOTH | D3DTEXOPCAPS_BLENDDIFFUSEALPHA |
                           D3DTEXOPCAPS_BLENDTEXTUREALPHA | D3DTEXOPCAPS_BLENDFACTORALPHA |
                           D3DTEXOPCAPS_BLENDTEXTUREALPHAPM | D3DTEXOPCAPS_BLENDCURRENTALPHA |
                           D3DTEXOPCAPS_MODULATEALPHA_ADDCOLOR | D3DTEXOPCAPS_MODULATECOLOR_ADDALPHA |
                           D3DTEXOPCAPS_MODULATEINVALPHA_ADDCOLOR | D3DTEXOPCAPS_MODULATEINVCOLOR_ADDALPHA |
                           D3DTEXOPCAPS_DOTPRODUCT3 | D3DTEXOPCAPS_MULTIPLYADD | D3DTEXOPCAPS_LERP;
    pCaps->MaxTextureBlendStages = 8;
    pCaps->MaxSimultaneousTextures = 8;
    pCaps->VertexProcessingCaps = D3DVTXPCAPS_TEXGEN | D3DVTXPCAPS_MATERIALSOURCE7 |
                                  D3DVTXPCAPS_DIRECTIONALLIGHTS | D3DVTXPCAPS_POSITIONALLIGHTS |
                                  D3DVTXPCAPS_LOCALVIEWER | D3DVTXPCAPS_TWEENING;
    pCaps->MaxActiveLights = 8;
    pCaps->MaxUserClipPlanes = 6;
    pCaps->MaxVertexBlendMatrices = 4;
    pCaps->MaxVertexBlendMatrixIndex = 63;
    pCaps->MaxPointSize = 64.0f;
    pCaps->MaxPrimitiveCount = 0x00FFFFFFu;
    pCaps->MaxVertexIndex = 0x00FFFFFFu;
    pCaps->MaxStreams = 16;
    pCaps->MaxStreamStride = 256;
    pCaps->VertexShaderVersion = D3DVS_VERSION(1, 1);
    pCaps->MaxVertexShaderConst = 256;
    pCaps->PixelShaderVersion = D3DPS_VERSION(1, 4);
    pCaps->MaxPixelShaderValue = 8.0f;
    return D3D_OK;
}

HMONITOR STDMETHODCALLTYPE Direct3D8_11::GetAdapterMonitor(UINT Adapter) {
    if (Adapter < m_adapters.size() && m_adapters[Adapter].monitor) {
        return m_adapters[Adapter].monitor;
    }
    POINT pt{ 0, 0 };
    return MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
}

HRESULT STDMETHODCALLTYPE Direct3D8_11::CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow,
                                                     DWORD BehaviorFlags, D3DPRESENT_PARAMETERS8* pPresentationParameters,
                                                     IDirect3DDevice8** ppReturnedDeviceInterface) {
    if (!pPresentationParameters || !ppReturnedDeviceInterface) return D3DERR_INVALIDCALL;
    *ppReturnedDeviceInterface = nullptr;

    Logger::Log("Direct3D8_11::CreateDevice(Adapter=%u, %ux%u, Windowed=%d, Depth=%d/0x%X, Flags=0x%X)",
        Adapter, pPresentationParameters->BackBufferWidth, pPresentationParameters->BackBufferHeight,
        pPresentationParameters->Windowed ? 1 : 0,
        pPresentationParameters->EnableAutoDepthStencil ? 1 : 0,
        static_cast<uint32_t>(pPresentationParameters->AutoDepthStencilFormat),
        static_cast<uint32_t>(BehaviorFlags));

    auto* dev = new Direct3DDevice8_11(this, Adapter, DeviceType, hFocusWindow, BehaviorFlags);
    if (!dev->Initialize(*pPresentationParameters)) {
        dev->Release();
        return D3DERR_NOTAVAILABLE;
    }

    *ppReturnedDeviceInterface = dev;
    return D3D_OK;
}

} // namespace vcdx11
