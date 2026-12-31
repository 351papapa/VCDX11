#pragma once
// Direct3D8.h - IDirect3D8 implementation backed by DXGI 1.1

#include "D3D8Interfaces.h"

#include <dxgi.h>
#include <atomic>
#include <cstdint>
#include <vector>

namespace vcdx11 {

class Direct3D8_11 final : public IDirect3D8 {
public:
    Direct3D8_11();
    ~Direct3D8_11();

    bool Initialize();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    // IDirect3D8
    HRESULT  STDMETHODCALLTYPE RegisterSoftwareDevice(void* pInitializeFunction) override;
    UINT     STDMETHODCALLTYPE GetAdapterCount() override;
    HRESULT  STDMETHODCALLTYPE GetAdapterIdentifier(UINT Adapter, DWORD Flags, D3DADAPTER_IDENTIFIER8* pIdentifier) override;
    UINT     STDMETHODCALLTYPE GetAdapterModeCount(UINT Adapter) override;
    HRESULT  STDMETHODCALLTYPE EnumAdapterModes(UINT Adapter, UINT Mode, D3DDISPLAYMODE* pMode) override;
    HRESULT  STDMETHODCALLTYPE GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE* pMode) override;
    HRESULT  STDMETHODCALLTYPE CheckDeviceType(UINT Adapter, D3DDEVTYPE CheckType, D3DFORMAT DisplayFormat, D3DFORMAT BackBufferFormat, BOOL bWindowed) override;
    HRESULT  STDMETHODCALLTYPE CheckDeviceFormat(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat) override;
    HRESULT  STDMETHODCALLTYPE CheckDeviceMultiSampleType(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT SurfaceFormat, BOOL Windowed, D3DMULTISAMPLE_TYPE MultiSampleType) override;
    HRESULT  STDMETHODCALLTYPE CheckDepthStencilMatch(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, D3DFORMAT RenderTargetFormat, D3DFORMAT DepthStencilFormat) override;
    HRESULT  STDMETHODCALLTYPE GetDeviceCaps(UINT Adapter, D3DDEVTYPE DeviceType, D3DCAPS8* pCaps) override;
    HMONITOR STDMETHODCALLTYPE GetAdapterMonitor(UINT Adapter) override;
    HRESULT  STDMETHODCALLTYPE CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS8* pPresentationParameters, IDirect3DDevice8** ppReturnedDeviceInterface) override;

    IDXGIAdapter1* GetDXGIAdapter(UINT adapter) const;

private:
    struct AdapterEntry {
        IDXGIAdapter1*              adapter = nullptr;
        DXGI_ADAPTER_DESC1          desc{};
        HMONITOR                    monitor = nullptr;
        std::vector<D3DDISPLAYMODE> modes;
    };

    void EnumerateModesForAdapter(AdapterEntry& entry);

    std::atomic<ULONG>        m_refCount{1};
    IDXGIFactory1*            m_factory = nullptr;
    std::vector<AdapterEntry> m_adapters;
};

} // namespace vcdx11
