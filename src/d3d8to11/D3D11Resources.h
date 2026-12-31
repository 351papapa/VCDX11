#pragma once
// D3D11Resources.h - Zero-Shadow COM resource wrappers (Texture8, Surface8, VertexBuffer8, IndexBuffer8, CubeTexture8, SwapChain8)

#include "D3D8Interfaces.h"
#include "FormatMap.h"

#include <d3d11.h>
#include <atomic>
#include <cstdint>
#include <vector>

namespace vcdx11 {

class Direct3DDevice8_11;
class Direct3DTexture8_11;

struct ResourceTelemetry {
    std::atomic<uint64_t> liveTexCount{0};
    std::atomic<uint64_t> liveVbCount{0};
    std::atomic<uint64_t> liveIbCount{0};
    std::atomic<uint64_t> texShadowFreedBytes{0};
    std::atomic<uint64_t> texReadbacks{0};
    std::atomic<uint64_t> bufShadowFreedBytes{0};
};

extern ResourceTelemetry g_resTelemetry;

// ============================================================================
// Direct3DSurface8_11
// ============================================================================
class Direct3DSurface8_11 final : public IDirect3DSurface8 {
public:
    enum class Kind {
        TextureMip,
        BackBuffer,
        RenderTarget,
        DepthStencil,
        ImageSurface
    };

    // Texture mip surface
    Direct3DSurface8_11(Direct3DDevice8_11* dev, Direct3DTexture8_11* parentTex, uint32_t mipLevel);

    // Standalone backbuffer / RT / depth-stencil / image surface
    Direct3DSurface8_11(Direct3DDevice8_11* dev, Kind kind, uint32_t w, uint32_t h,
                        D3DFORMAT fmt, DWORD usage, D3DPOOL pool,
                        ID3D11Texture2D* tex11, ID3D11RenderTargetView* rtv11,
                        ID3D11DepthStencilView* dsv11, ID3D11ShaderResourceView* srv11);

    ~Direct3DSurface8_11();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    // IDirect3DSurface8
    HRESULT STDMETHODCALLTYPE GetDevice(IDirect3DDevice8** ppDevice) override;
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID refguid, const void* pData, DWORD SizeOfData, DWORD Flags) override;
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) override;
    HRESULT STDMETHODCALLTYPE FreePrivateData(REFGUID refguid) override;
    HRESULT STDMETHODCALLTYPE GetContainer(REFIID riid, void** ppContainer) override;
    HRESULT STDMETHODCALLTYPE GetDesc(D3DSURFACE_DESC8* pDesc) override;
    HRESULT STDMETHODCALLTYPE LockRect(D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags) override;
    HRESULT STDMETHODCALLTYPE UnlockRect() override;

    Kind                      GetKind() const { return m_kind; }
    Direct3DTexture8_11*      GetParentTexture() const { return m_parentTex; }
    uint32_t                  GetMipLevel() const { return m_mipLevel; }
    uint32_t                  GetWidth() const { return m_width; }
    uint32_t                  GetHeight() const { return m_height; }
    D3DFORMAT                 GetFormat() const { return m_format; }
    D3DPOOL                   GetPool() const { return m_pool; }
    ID3D11Texture2D*          GetD3D11Texture() const;
    ID3D11RenderTargetView*   GetRTV() const;
    ID3D11DepthStencilView*   GetDSV() const { return m_dsv11; }
    ID3D11ShaderResourceView* GetSRV() const { return m_srv11; }
    const uint8_t*            GetImageCpuData() const { return m_cpuData.empty() ? nullptr : m_cpuData.data(); }
    uint8_t*                  GetImageCpuDataMut() { return m_cpuData.empty() ? nullptr : m_cpuData.data(); }
    uint32_t                  GetImageRowPitch() const { return m_cpuRowPitch; }

    void UpdateBackBufferBinding(uint32_t w, uint32_t h, ID3D11Texture2D* tex11, ID3D11RenderTargetView* rtv11);
    void UpdateDepthBinding(uint32_t w, uint32_t h, ID3D11Texture2D* tex11,
                            ID3D11DepthStencilView* dsv11, ID3D11ShaderResourceView* srv11);
    void ReleaseD3D11Views();

private:
    std::atomic<ULONG>        m_refCount{1};
    Direct3DDevice8_11*       m_device = nullptr;
    Kind                      m_kind = Kind::ImageSurface;
    Direct3DTexture8_11*      m_parentTex = nullptr;
    uint32_t                  m_mipLevel = 0;
    uint32_t                  m_width = 0;
    uint32_t                  m_height = 0;
    D3DFORMAT                 m_format = D3DFMT_UNKNOWN;
    DWORD                     m_usage = 0;
    D3DPOOL                   m_pool = D3DPOOL_DEFAULT;

    ID3D11Texture2D*          m_tex11 = nullptr;
    ID3D11RenderTargetView*   m_rtv11 = nullptr;
    ID3D11DepthStencilView*   m_dsv11 = nullptr;
    ID3D11ShaderResourceView* m_srv11 = nullptr;

    std::vector<uint8_t>      m_cpuData;
    uint32_t                  m_cpuRowPitch = 0;
};

// ============================================================================
// Direct3DTexture8_11 (Zero-Shadow FreeTextureCopies)
// ============================================================================
class Direct3DTexture8_11 final : public IDirect3DTexture8 {
public:
    Direct3DTexture8_11(Direct3DDevice8_11* dev, uint32_t w, uint32_t h, uint32_t levels,
                        DWORD usage, D3DFORMAT fmt, D3DPOOL pool,
                        ID3D11Texture2D* tex11, ID3D11ShaderResourceView* srv11,
                        ID3D11RenderTargetView* rtv11, uint32_t initialUploadedMask = 0);
    ~Direct3DTexture8_11();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    // IDirect3DResource8
    HRESULT         STDMETHODCALLTYPE GetDevice(IDirect3DDevice8** ppDevice) override;
    HRESULT         STDMETHODCALLTYPE SetPrivateData(REFGUID refguid, const void* pData, DWORD SizeOfData, DWORD Flags) override;
    HRESULT         STDMETHODCALLTYPE GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) override;
    HRESULT         STDMETHODCALLTYPE FreePrivateData(REFGUID refguid) override;
    DWORD           STDMETHODCALLTYPE SetPriority(DWORD PriorityNew) override;
    DWORD           STDMETHODCALLTYPE GetPriority() override;
    void            STDMETHODCALLTYPE PreLoad() override;
    D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override;

    // IDirect3DBaseTexture8
    DWORD STDMETHODCALLTYPE SetLOD(DWORD LODNew) override;
    DWORD STDMETHODCALLTYPE GetLOD() override;
    DWORD STDMETHODCALLTYPE GetLevelCount() override;

    // IDirect3DTexture8
    HRESULT STDMETHODCALLTYPE GetLevelDesc(UINT Level, D3DSURFACE_DESC8* pDesc) override;
    HRESULT STDMETHODCALLTYPE GetSurfaceLevel(UINT Level, IDirect3DSurface8** ppSurfaceLevel) override;
    HRESULT STDMETHODCALLTYPE LockRect(UINT Level, D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags) override;
    HRESULT STDMETHODCALLTYPE UnlockRect(UINT Level) override;
    HRESULT STDMETHODCALLTYPE AddDirtyRect(const RECT* pDirtyRect) override;

    // Internal DX11 accessors
    uint32_t                  GetWidth() const { return m_width; }
    uint32_t                  GetHeight() const { return m_height; }
    uint32_t                  GetLevels() const { return m_levels; }
    DWORD                     GetUsage() const { return m_usage; }
    D3DFORMAT                 GetFormat() const { return m_format; }
    D3DPOOL                   GetPool() const { return m_pool; }
    const FormatInfo&         GetFormatInfo() const { return m_fmtInfo; }
    bool                      IsPalettized() const { return m_fmtInfo.isPalettized; }
    ID3D11Texture2D*          GetD3D11Texture() const { return m_tex11; }
    ID3D11ShaderResourceView* GetSRV() const { return m_srv11; }
    ID3D11RenderTargetView*   GetRTV() const { return m_rtv11; }

    // Upload full mip or horizontal row/block band straight to GPU via UpdateSubresource
    bool UploadMipRegion(uint32_t level, const uint8_t* srcData, uint32_t srcRowPitch,
                         uint32_t row0, uint32_t numRows, bool isWholeMip);

    // Readback GPU mip to CPU vector (used on rare re-LockRect after zero-shadow free or GPU->SYS CopyRects)
    bool ReadbackMipToCpu(uint32_t level, std::vector<uint8_t>& outBuf);

    // Access SYSTEMMEM mip bytes (for UpdateTexture / CopyRects source)
    const uint8_t* GetSysMemLevelData(uint32_t level, uint32_t& outRowPitch) const;

    static constexpr uint32_t kTexMagic = 0x56435438u;
    bool HasValidMagic() const { return m_magic == kTexMagic; }

private:
    struct LevelSlot {
        bool                 locked = false;
        bool                 readOnly = false;
        std::vector<uint8_t> cpuBuf;
    };

    uint32_t                  m_magic = kTexMagic;
    std::atomic<ULONG>        m_refCount{1};
    Direct3DDevice8_11*       m_device = nullptr;
    uint32_t                  m_width = 0;
    uint32_t                  m_height = 0;
    uint32_t                  m_levels = 1;
    DWORD                     m_usage = 0;
    D3DFORMAT                 m_format = D3DFMT_UNKNOWN;
    D3DPOOL                   m_pool = D3DPOOL_MANAGED;
    FormatInfo                m_fmtInfo{};
    DWORD                     m_priority = 0;
    DWORD                     m_lod = 0;

    ID3D11Texture2D*          m_tex11 = nullptr;
    ID3D11ShaderResourceView* m_srv11 = nullptr;
    ID3D11RenderTargetView*   m_rtv11 = nullptr;

    uint32_t                  m_uploadedMask = 0;
    uint16_t                  m_relockCount = 0;
    std::vector<LevelSlot>    m_slots;
};

// ============================================================================
// Direct3DVertexBuffer8_11 (Zero-Shadow static + Direct Map dynamic)
// ============================================================================
class Direct3DVertexBuffer8_11 final : public IDirect3DVertexBuffer8 {
public:
    Direct3DVertexBuffer8_11(Direct3DDevice8_11* dev, uint32_t length, DWORD usage,
                             DWORD fvf, D3DPOOL pool, ID3D11Buffer* buf11, bool isDynamic);
    ~Direct3DVertexBuffer8_11();

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    HRESULT         STDMETHODCALLTYPE GetDevice(IDirect3DDevice8** ppDevice) override;
    HRESULT         STDMETHODCALLTYPE SetPrivateData(REFGUID refguid, const void* pData, DWORD SizeOfData, DWORD Flags) override;
    HRESULT         STDMETHODCALLTYPE GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) override;
    HRESULT         STDMETHODCALLTYPE FreePrivateData(REFGUID refguid) override;
    DWORD           STDMETHODCALLTYPE SetPriority(DWORD PriorityNew) override;
    DWORD           STDMETHODCALLTYPE GetPriority() override;
    void            STDMETHODCALLTYPE PreLoad() override;
    D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override;

    HRESULT STDMETHODCALLTYPE Lock(UINT OffsetToLock, UINT SizeToLock, BYTE** ppbData, DWORD Flags) override;
    HRESULT STDMETHODCALLTYPE Unlock() override;
    HRESULT STDMETHODCALLTYPE GetDesc(D3DVERTEXBUFFER_DESC* pDesc) override;

    ID3D11Buffer* GetD3D11Buffer() const { return m_buf11; }
    uint32_t      GetLength() const { return m_length; }
    DWORD         GetFVF() const { return m_fvf; }

private:
    std::atomic<ULONG>   m_refCount{1};
    Direct3DDevice8_11*  m_device = nullptr;
    uint32_t             m_length = 0;
    DWORD                m_usage = 0;
    DWORD                m_fvf = 0;
    D3DPOOL              m_pool = D3DPOOL_MANAGED;
    DWORD                m_priority = 0;
    ID3D11Buffer*        m_buf11 = nullptr;
    bool                 m_isDynamic = false;
    bool                 m_hasUploaded = false;

    bool                 m_locked = false;
    bool                 m_mappedDirect = false;
    bool                 m_lockReadOnly = false;
    uint32_t             m_lockOffset = 0;
    uint32_t             m_lockSize = 0;
    std::vector<uint8_t> m_transientBuf;
};

// ============================================================================
// Direct3DIndexBuffer8_11 (Zero-Shadow + R16_UINT / R32_UINT for RwMesh32VC!)
// ============================================================================
class Direct3DIndexBuffer8_11 final : public IDirect3DIndexBuffer8 {
public:
    Direct3DIndexBuffer8_11(Direct3DDevice8_11* dev, uint32_t length, DWORD usage,
                            D3DFORMAT fmt, D3DPOOL pool, ID3D11Buffer* buf11, bool isDynamic);
    ~Direct3DIndexBuffer8_11();

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    HRESULT         STDMETHODCALLTYPE GetDevice(IDirect3DDevice8** ppDevice) override;
    HRESULT         STDMETHODCALLTYPE SetPrivateData(REFGUID refguid, const void* pData, DWORD SizeOfData, DWORD Flags) override;
    HRESULT         STDMETHODCALLTYPE GetPrivateData(REFGUID refguid, void* pData, DWORD* pSizeOfData) override;
    HRESULT         STDMETHODCALLTYPE FreePrivateData(REFGUID refguid) override;
    DWORD           STDMETHODCALLTYPE SetPriority(DWORD PriorityNew) override;
    DWORD           STDMETHODCALLTYPE GetPriority() override;
    void            STDMETHODCALLTYPE PreLoad() override;
    D3DRESOURCETYPE STDMETHODCALLTYPE GetType() override;

    HRESULT STDMETHODCALLTYPE Lock(UINT OffsetToLock, UINT SizeToLock, BYTE** ppbData, DWORD Flags) override;
    HRESULT STDMETHODCALLTYPE Unlock() override;
    HRESULT STDMETHODCALLTYPE GetDesc(D3DINDEXBUFFER_DESC* pDesc) override;

    ID3D11Buffer* GetD3D11Buffer() const { return m_buf11; }
    DXGI_FORMAT   GetDXGIFormat() const { return m_dxgiFormat; }
    bool          Is32Bit() const { return m_dxgiFormat == DXGI_FORMAT_R32_UINT; }
    uint32_t      GetLength() const { return m_length; }

    // Readback indices on CPU only if an indexed TRIANGLEFAN draw ever needs them
    bool ReadbackIndices(uint32_t startIndex, uint32_t count, std::vector<uint8_t>& outBytes);

private:
    std::atomic<ULONG>   m_refCount{1};
    Direct3DDevice8_11*  m_device = nullptr;
    uint32_t             m_length = 0;
    DWORD                m_usage = 0;
    D3DFORMAT            m_format = D3DFMT_INDEX16;
    DXGI_FORMAT          m_dxgiFormat = DXGI_FORMAT_R16_UINT;
    D3DPOOL              m_pool = D3DPOOL_MANAGED;
    DWORD                m_priority = 0;
    ID3D11Buffer*        m_buf11 = nullptr;
    bool                 m_isDynamic = false;
    bool                 m_hasUploaded = false;

    bool                 m_locked = false;
    bool                 m_mappedDirect = false;
    bool                 m_lockReadOnly = false;
    uint32_t             m_lockOffset = 0;
    uint32_t             m_lockSize = 0;
    std::vector<uint8_t> m_transientBuf;
};

// ============================================================================
// Direct3DSwapChain8_11 (Minimal wrapper delegating to Direct3DDevice8_11)
// ============================================================================
class Direct3DSwapChain8_11 final : public IDirect3DSwapChain8 {
public:
    explicit Direct3DSwapChain8_11(Direct3DDevice8_11* dev);
    ~Direct3DSwapChain8_11();

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    HRESULT STDMETHODCALLTYPE Present(const RECT* pSourceRect, const RECT* pDestRect, HWND hDestWindowOverride, const RGNDATA* pDirtyRegion) override;
    HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface8** ppBackBuffer) override;

private:
    std::atomic<ULONG>  m_refCount{1};
    Direct3DDevice8_11* m_device = nullptr;
};

} // namespace vcdx11
