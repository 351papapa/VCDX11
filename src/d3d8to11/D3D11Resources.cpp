#include "D3D11Resources.h"
#include "D3D11Device8.h"
#include "../core/Logger.h"

#include <algorithm>
#include <cstring>

namespace vcdx11 {

ResourceTelemetry g_resTelemetry{};

// ============================================================================
// Direct3DSurface8_11
// ============================================================================
Direct3DSurface8_11::Direct3DSurface8_11(Direct3DDevice8_11* dev, Direct3DTexture8_11* parentTex, uint32_t mipLevel)
    : m_device(dev)
    , m_kind(Kind::TextureMip)
    , m_parentTex(parentTex)
    , m_mipLevel(mipLevel)
    , m_width(std::max<uint32_t>(1u, parentTex->GetWidth() >> mipLevel))
    , m_height(std::max<uint32_t>(1u, parentTex->GetHeight() >> mipLevel))
    , m_format(parentTex->GetFormat())
    , m_usage(parentTex->GetUsage())
    , m_pool(parentTex->GetPool()) {
    if (m_parentTex) m_parentTex->AddRef();
}

Direct3DSurface8_11::Direct3DSurface8_11(Direct3DDevice8_11* dev, Kind kind, uint32_t w, uint32_t h,
                                         D3DFORMAT fmt, DWORD usage, D3DPOOL pool,
                                         ID3D11Texture2D* tex11, ID3D11RenderTargetView* rtv11,
                                         ID3D11DepthStencilView* dsv11, ID3D11ShaderResourceView* srv11)
    : m_device(dev)
    , m_kind(kind)
    , m_width(w)
    , m_height(h)
    , m_format(fmt)
    , m_usage(usage)
    , m_pool(pool)
    , m_tex11(tex11)
    , m_rtv11(rtv11)
    , m_dsv11(dsv11)
    , m_srv11(srv11) {
    if (m_tex11) m_tex11->AddRef();
    if (m_rtv11) m_rtv11->AddRef();
    if (m_dsv11) m_dsv11->AddRef();
    if (m_srv11) m_srv11->AddRef();

    if (m_kind == Kind::ImageSurface) {
        MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, 0);
        m_cpuRowPitch = md.srcRowPitch;
        m_cpuData.resize(md.srcTotalBytes, 0);
    }
}

Direct3DSurface8_11::~Direct3DSurface8_11() {
    ReleaseD3D11Views();
    if (m_parentTex) {
        m_parentTex->Release();
        m_parentTex = nullptr;
    }
}

void Direct3DSurface8_11::ReleaseD3D11Views() {
    if (m_srv11) { m_srv11->Release(); m_srv11 = nullptr; }
    if (m_dsv11) { m_dsv11->Release(); m_dsv11 = nullptr; }
    if (m_rtv11) { m_rtv11->Release(); m_rtv11 = nullptr; }
    if (m_tex11) { m_tex11->Release(); m_tex11 = nullptr; }
}

void Direct3DSurface8_11::UpdateBackBufferBinding(uint32_t w, uint32_t h, ID3D11Texture2D* tex11, ID3D11RenderTargetView* rtv11) {
    ReleaseD3D11Views();
    m_width = w;
    m_height = h;
    m_tex11 = tex11;
    m_rtv11 = rtv11;
    if (m_tex11) m_tex11->AddRef();
    if (m_rtv11) m_rtv11->AddRef();
}

void Direct3DSurface8_11::UpdateDepthBinding(uint32_t w, uint32_t h, ID3D11Texture2D* tex11,
                                             ID3D11DepthStencilView* dsv11, ID3D11ShaderResourceView* srv11) {
    ReleaseD3D11Views();
    m_width = w;
    m_height = h;
    m_tex11 = tex11;
    m_dsv11 = dsv11;
    m_srv11 = srv11;
    if (m_tex11) m_tex11->AddRef();
    if (m_dsv11) m_dsv11->AddRef();
    if (m_srv11) m_srv11->AddRef();
}

ID3D11Texture2D* Direct3DSurface8_11::GetD3D11Texture() const {
    if (m_kind == Kind::TextureMip && m_parentTex) return m_parentTex->GetD3D11Texture();
    return m_tex11;
}

ID3D11RenderTargetView* Direct3DSurface8_11::GetRTV() const {
    if (m_kind == Kind::TextureMip && m_parentTex && m_mipLevel == 0) return m_parentTex->GetRTV();
    return m_rtv11;
}

HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DSurface8)) {
        AddRef();
        *ppvObj = static_cast<IDirect3DSurface8*>(this);
        return S_OK;
    }
    *ppvObj = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE Direct3DSurface8_11::AddRef() {
    return m_refCount.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE Direct3DSurface8_11::Release() {
    ULONG rc = m_refCount.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (rc == 0) delete this;
    return rc;
}

HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::GetDevice(IDirect3DDevice8** ppDevice) {
    if (!ppDevice) return D3DERR_INVALIDCALL;
    m_device->AddRef();
    *ppDevice = m_device;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::SetPrivateData(REFGUID, const void*, DWORD, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::GetPrivateData(REFGUID, void*, DWORD*) { return D3DERR_NOTFOUND; }
HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::FreePrivateData(REFGUID) { return D3D_OK; }

HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::GetContainer(REFIID riid, void** ppContainer) {
    if (!ppContainer) return D3DERR_INVALIDCALL;
    if (m_parentTex) return m_parentTex->QueryInterface(riid, ppContainer);
    *ppContainer = nullptr;
    return E_NOINTERFACE;
}

HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::GetDesc(D3DSURFACE_DESC8* pDesc) {
    if (!pDesc) return D3DERR_INVALIDCALL;
    MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, 0);
    pDesc->Format = m_format;
    pDesc->Type = D3DRTYPE_SURFACE;
    pDesc->Usage = m_usage;
    pDesc->Pool = m_pool;
    pDesc->Size = md.srcTotalBytes;
    pDesc->MultiSampleType = D3DMULTISAMPLE_NONE;
    pDesc->Width = m_width;
    pDesc->Height = m_height;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::LockRect(D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags) {
    if (!pLockedRect) return D3DERR_INVALIDCALL;
    if (m_kind == Kind::TextureMip && m_parentTex) {
        return m_parentTex->LockRect(m_mipLevel, pLockedRect, pRect, Flags);
    }
    if (m_kind == Kind::ImageSurface) {
        if (m_cpuData.empty()) return D3DERR_INVALIDCALL;
        FormatInfo fi = GetFormatInfo(m_format);
        uint32_t xOff = 0, yOff = 0;
        if (pRect) {
            xOff = fi.isCompressed ? (static_cast<uint32_t>(pRect->left) / 4u) * fi.srcBytesPerPixelOrBlock
                                   : static_cast<uint32_t>(pRect->left) * fi.srcBytesPerPixelOrBlock;
            yOff = fi.isCompressed ? (static_cast<uint32_t>(pRect->top) / 4u)
                                   : static_cast<uint32_t>(pRect->top);
        }
        pLockedRect->Pitch = static_cast<INT>(m_cpuRowPitch);
        pLockedRect->pBits = m_cpuData.data() + static_cast<size_t>(yOff) * m_cpuRowPitch + xOff;
        return D3D_OK;
    }
    // Backbuffer / RT lock fallback (read back to transient CPU buffer)
    if (m_tex11 && m_device) {
        MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, 0);
        m_cpuRowPitch = md.srcRowPitch;
        m_cpuData.resize(md.srcTotalBytes, 0);
        m_device->ReadbackTextureSubresource(m_tex11, 0, m_width, m_height, m_format, m_cpuData);
        pLockedRect->Pitch = static_cast<INT>(m_cpuRowPitch);
        pLockedRect->pBits = m_cpuData.data();
        return D3D_OK;
    }
    return D3DERR_INVALIDCALL;
}

HRESULT STDMETHODCALLTYPE Direct3DSurface8_11::UnlockRect() {
    if (m_kind == Kind::TextureMip && m_parentTex) {
        return m_parentTex->UnlockRect(m_mipLevel);
    }
    if (m_kind == Kind::BackBuffer || m_kind == Kind::RenderTarget) {
        m_cpuData.clear();
        m_cpuData.shrink_to_fit();
    }
    return D3D_OK;
}

// ============================================================================
// Direct3DTexture8_11
// ============================================================================
Direct3DTexture8_11::Direct3DTexture8_11(Direct3DDevice8_11* dev, uint32_t w, uint32_t h, uint32_t levels,
                                         DWORD usage, D3DFORMAT fmt, D3DPOOL pool,
                                         ID3D11Texture2D* tex11, ID3D11ShaderResourceView* srv11,
                                         ID3D11RenderTargetView* rtv11, uint32_t initialUploadedMask)
    : m_device(dev)
    , m_width(w)
    , m_height(h)
    , m_levels(levels)
    , m_usage(usage)
    , m_format(fmt)
    , m_pool(pool)
    , m_fmtInfo(vcdx11::GetFormatInfo(fmt))
    , m_tex11(tex11)
    , m_srv11(srv11)
    , m_rtv11(rtv11)
    , m_uploadedMask(initialUploadedMask)
    , m_slots(levels) {
    if (m_tex11) {
        g_resTelemetry.liveTexCount.fetch_add(1, std::memory_order_relaxed);
    }
}

Direct3DTexture8_11::~Direct3DTexture8_11() {
    m_magic = 0;
    if (m_device) {
        m_device->OnTextureDestroyed(this);
    }
    if (m_rtv11) { m_rtv11->Release(); m_rtv11 = nullptr; }
    if (m_srv11) { m_srv11->Release(); m_srv11 = nullptr; }
    if (m_tex11) {
        m_tex11->Release();
        m_tex11 = nullptr;
        g_resTelemetry.liveTexCount.fetch_sub(1, std::memory_order_relaxed);
    }
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource8) ||
        riid == __uuidof(IDirect3DBaseTexture8) || riid == __uuidof(IDirect3DTexture8)) {
        AddRef();
        *ppvObj = static_cast<IDirect3DTexture8*>(this);
        return S_OK;
    }
    *ppvObj = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE Direct3DTexture8_11::AddRef() {
    return m_refCount.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE Direct3DTexture8_11::Release() {
    ULONG rc = m_refCount.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (rc == 0) delete this;
    return rc;
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::GetDevice(IDirect3DDevice8** ppDevice) {
    if (!ppDevice) return D3DERR_INVALIDCALL;
    m_device->AddRef();
    *ppDevice = m_device;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::SetPrivateData(REFGUID, const void*, DWORD, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::GetPrivateData(REFGUID, void*, DWORD*) { return D3DERR_NOTFOUND; }
HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::FreePrivateData(REFGUID) { return D3D_OK; }
DWORD STDMETHODCALLTYPE Direct3DTexture8_11::SetPriority(DWORD PriorityNew) { DWORD old = m_priority; m_priority = PriorityNew; return old; }
DWORD STDMETHODCALLTYPE Direct3DTexture8_11::GetPriority() { return m_priority; }
void STDMETHODCALLTYPE Direct3DTexture8_11::PreLoad() {}
D3DRESOURCETYPE STDMETHODCALLTYPE Direct3DTexture8_11::GetType() { return D3DRTYPE_TEXTURE; }
DWORD STDMETHODCALLTYPE Direct3DTexture8_11::SetLOD(DWORD LODNew) { DWORD old = m_lod; m_lod = LODNew; return old; }
DWORD STDMETHODCALLTYPE Direct3DTexture8_11::GetLOD() { return m_lod; }
DWORD STDMETHODCALLTYPE Direct3DTexture8_11::GetLevelCount() { return m_levels; }

HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::GetLevelDesc(UINT Level, D3DSURFACE_DESC8* pDesc) {
    if (!pDesc || Level >= m_levels) return D3DERR_INVALIDCALL;
    MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, Level);
    pDesc->Format = m_format;
    pDesc->Type = D3DRTYPE_SURFACE;
    pDesc->Usage = m_usage;
    pDesc->Pool = m_pool;
    pDesc->Size = md.srcTotalBytes;
    pDesc->MultiSampleType = D3DMULTISAMPLE_NONE;
    pDesc->Width = md.width;
    pDesc->Height = md.height;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::GetSurfaceLevel(UINT Level, IDirect3DSurface8** ppSurfaceLevel) {
    if (!ppSurfaceLevel || Level >= m_levels) return D3DERR_INVALIDCALL;
    *ppSurfaceLevel = new Direct3DSurface8_11(m_device, this, Level);
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::LockRect(UINT Level, D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags) {
    if (!pLockedRect || Level >= m_levels) return D3DERR_INVALIDCALL;

    LevelSlot& slot = m_slots[Level];
    MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, Level);
    if (md.srcTotalBytes == 0) return D3DERR_INVALIDCALL;

    const bool isSysMem = (m_pool == D3DPOOL_SYSTEMMEM || m_pool == D3DPOOL_SCRATCH || !m_tex11);
    const bool readOnly = (Flags & D3DLOCK_READONLY) != 0;
    const bool discard  = (Flags & D3DLOCK_DISCARD) != 0;
    const bool wasUploaded = (Level < 32u) && ((m_uploadedMask & (1u << Level)) != 0u);

    if (slot.cpuBuf.size() != md.srcTotalBytes) {
        slot.cpuBuf.resize(md.srcTotalBytes, 0);
        // Zero-Shadow restore: if this GPU texture mip was previously uploaded and freed, read it back transparently
        if (!isSysMem && wasUploaded && (!discard || readOnly || pRect != nullptr)) {
            ReadbackMipToCpu(Level, slot.cpuBuf);
            m_relockCount++;
        }
    }

    uint32_t xOffBytes = 0;
    uint32_t yOffRows = 0;
    if (pRect) {
        if (m_fmtInfo.isCompressed) {
            xOffBytes = (static_cast<uint32_t>(pRect->left) / 4u) * m_fmtInfo.srcBytesPerPixelOrBlock;
            yOffRows  = static_cast<uint32_t>(pRect->top) / 4u;
        } else {
            xOffBytes = static_cast<uint32_t>(pRect->left) * m_fmtInfo.srcBytesPerPixelOrBlock;
            yOffRows  = static_cast<uint32_t>(pRect->top);
        }
    }

    slot.locked = true;
    slot.readOnly = readOnly;
    pLockedRect->Pitch = static_cast<INT>(md.srcRowPitch);
    pLockedRect->pBits = slot.cpuBuf.data() + static_cast<size_t>(yOffRows) * md.srcRowPitch + xOffBytes;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::UnlockRect(UINT Level) {
    if (Level >= m_levels) return D3DERR_INVALIDCALL;
    LevelSlot& slot = m_slots[Level];
    if (!slot.locked) return D3D_OK;
    slot.locked = false;

    const bool isSysMem = (m_pool == D3DPOOL_SYSTEMMEM || m_pool == D3DPOOL_SCRATCH || !m_tex11);
    if (isSysMem) {
        return D3D_OK;
    }

    if (!slot.readOnly && !slot.cpuBuf.empty()) {
        MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, Level);
        UploadMipRegion(Level, slot.cpuBuf.data(), md.srcRowPitch, 0, md.numRows, true);
    }

    // Zero-Shadow (FreeTextureCopies): immediately free CPU shadow buffer after GPU upload!
    // Pin only if this texture is repeatedly re-locked >2 times (e.g. dynamic per-frame surface).
    if (m_relockCount <= 2u && !slot.cpuBuf.empty()) {
        g_resTelemetry.texShadowFreedBytes.fetch_add(slot.cpuBuf.size(), std::memory_order_relaxed);
        std::vector<uint8_t>().swap(slot.cpuBuf);
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DTexture8_11::AddDirtyRect(const RECT*) {
    return D3D_OK;
}

bool Direct3DTexture8_11::UploadMipRegion(uint32_t level, const uint8_t* srcData, uint32_t srcRowPitch,
                                          uint32_t row0, uint32_t numRows, bool isWholeMip) {
    if (!m_tex11 || !m_device || !srcData || level >= m_levels || numRows == 0) return false;
    ID3D11DeviceContext* ctx = m_device->GetD3D11Context();
    if (!ctx) return false;

    MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, level);
    if (row0 >= md.numRows) return false;
    numRows = std::min<uint32_t>(numRows, md.numRows - row0);

    // D3D11 requirement: sub-4x4 BCn mips must upload whole subresource with pDstBox = nullptr
    const bool forceWhole = isWholeMip || (row0 == 0 && numRows == md.numRows) ||
                            (m_fmtInfo.isCompressed && (md.width < 4u || md.height < 4u));

    D3D11_BOX box{};
    const D3D11_BOX* pBox = nullptr;
    if (!forceWhole) {
        box.left = 0;
        box.right = m_fmtInfo.isCompressed ? ((md.width + 3u) & ~3u) : md.width;
        box.top = m_fmtInfo.isCompressed ? (row0 * 4u) : row0;
        box.bottom = m_fmtInfo.isCompressed
            ? std::min<uint32_t>((md.height + 3u) & ~3u, (row0 + numRows) * 4u)
            : std::min<uint32_t>(md.height, row0 + numRows);
        box.front = 0;
        box.back = 1;
        pBox = &box;
    }

    if (m_fmtInfo.needsCpuConversion) {
        const uint32_t dstPitch = md.gpuRowPitch;
        std::vector<uint8_t> conv(static_cast<size_t>(dstPitch) * numRows);
        ConvertToBGRA8(m_format, srcData, srcRowPitch, conv.data(), dstPitch, md.width, numRows);
        ctx->UpdateSubresource(m_tex11, level, pBox, conv.data(), dstPitch, 0);
    } else {
        ctx->UpdateSubresource(m_tex11, level, pBox, srcData, srcRowPitch, 0);
    }

    if (level < 32u) {
        m_uploadedMask |= (1u << level);
    }
    return true;
}

bool Direct3DTexture8_11::ReadbackMipToCpu(uint32_t level, std::vector<uint8_t>& outBuf) {
    if (!m_tex11 || !m_device || level >= m_levels) return false;
    g_resTelemetry.texReadbacks.fetch_add(1, std::memory_order_relaxed);
    MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, level);
    return m_device->ReadbackTextureSubresource(m_tex11, level, md.width, md.height, m_format, outBuf);
}

const uint8_t* Direct3DTexture8_11::GetSysMemLevelData(uint32_t level, uint32_t& outRowPitch) const {
    if (level >= m_levels) return nullptr;
    const auto& slot = m_slots[level];
    if (slot.cpuBuf.empty()) return nullptr;
    MipDimensions md = CalcMipDimensions(m_width, m_height, m_format, level);
    outRowPitch = md.srcRowPitch;
    return slot.cpuBuf.data();
}

// ============================================================================
// Direct3DVertexBuffer8_11
// ============================================================================
Direct3DVertexBuffer8_11::Direct3DVertexBuffer8_11(Direct3DDevice8_11* dev, uint32_t length, DWORD usage,
                                                   DWORD fvf, D3DPOOL pool, ID3D11Buffer* buf11, bool isDynamic)
    : m_device(dev)
    , m_length(length)
    , m_usage(usage)
    , m_fvf(fvf)
    , m_pool(pool)
    , m_buf11(buf11)
    , m_isDynamic(isDynamic) {
    g_resTelemetry.liveVbCount.fetch_add(1, std::memory_order_relaxed);
}

Direct3DVertexBuffer8_11::~Direct3DVertexBuffer8_11() {
    if (m_device) {
        m_device->OnVertexBufferDestroyed(this);
    }
    if (m_buf11) {
        m_buf11->Release();
        m_buf11 = nullptr;
    }
    g_resTelemetry.liveVbCount.fetch_sub(1, std::memory_order_relaxed);
}

HRESULT STDMETHODCALLTYPE Direct3DVertexBuffer8_11::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource8) || riid == __uuidof(IDirect3DVertexBuffer8)) {
        AddRef();
        *ppvObj = static_cast<IDirect3DVertexBuffer8*>(this);
        return S_OK;
    }
    *ppvObj = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE Direct3DVertexBuffer8_11::AddRef() {
    return m_refCount.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE Direct3DVertexBuffer8_11::Release() {
    ULONG rc = m_refCount.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (rc == 0) delete this;
    return rc;
}

HRESULT STDMETHODCALLTYPE Direct3DVertexBuffer8_11::GetDevice(IDirect3DDevice8** ppDevice) {
    if (!ppDevice) return D3DERR_INVALIDCALL;
    m_device->AddRef();
    *ppDevice = m_device;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DVertexBuffer8_11::SetPrivateData(REFGUID, const void*, DWORD, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DVertexBuffer8_11::GetPrivateData(REFGUID, void*, DWORD*) { return D3DERR_NOTFOUND; }
HRESULT STDMETHODCALLTYPE Direct3DVertexBuffer8_11::FreePrivateData(REFGUID) { return D3D_OK; }
DWORD STDMETHODCALLTYPE Direct3DVertexBuffer8_11::SetPriority(DWORD PriorityNew) { DWORD old = m_priority; m_priority = PriorityNew; return old; }
DWORD STDMETHODCALLTYPE Direct3DVertexBuffer8_11::GetPriority() { return m_priority; }
void STDMETHODCALLTYPE Direct3DVertexBuffer8_11::PreLoad() {}
D3DRESOURCETYPE STDMETHODCALLTYPE Direct3DVertexBuffer8_11::GetType() { return D3DRTYPE_VERTEXBUFFER; }

HRESULT STDMETHODCALLTYPE Direct3DVertexBuffer8_11::Lock(UINT OffsetToLock, UINT SizeToLock, BYTE** ppbData, DWORD Flags) {
    if (!ppbData || !m_buf11 || !m_device) return D3DERR_INVALIDCALL;
    if (OffsetToLock > m_length) return D3DERR_INVALIDCALL;
    const uint32_t size = (SizeToLock == 0) ? (m_length - OffsetToLock) : std::min<uint32_t>(SizeToLock, m_length - OffsetToLock);
    const bool readOnly = (Flags & D3DLOCK_READONLY) != 0;

    m_locked = true;
    m_lockReadOnly = readOnly;
    m_lockOffset = OffsetToLock;
    m_lockSize = size;
    m_mappedDirect = false;

    ID3D11DeviceContext* ctx = m_device->GetD3D11Context();
    if (m_isDynamic && !readOnly && ctx) {
        D3D11_MAP mapType = D3D11_MAP_WRITE_DISCARD;
        if ((Flags & D3DLOCK_NOOVERWRITE) != 0 || ((Flags & D3DLOCK_DISCARD) == 0 && OffsetToLock > 0)) {
            mapType = D3D11_MAP_WRITE_NO_OVERWRITE;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(ctx->Map(m_buf11, 0, mapType, 0, &mapped))) {
            m_mappedDirect = true;
            *ppbData = static_cast<BYTE*>(mapped.pData) + OffsetToLock;
            return D3D_OK;
        }
    }

    // Static buffer or readback lock: allocate transient buffer ONLY for the locked span
    m_transientBuf.resize(size, 0);
    if (m_hasUploaded && (readOnly || ((Flags & D3DLOCK_DISCARD) == 0 && (m_usage & D3DUSAGE_WRITEONLY) == 0))) {
        m_device->ReadbackBufferRange(m_buf11, OffsetToLock, size, m_transientBuf.data());
    }
    *ppbData = m_transientBuf.data();
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DVertexBuffer8_11::Unlock() {
    if (!m_locked) return D3D_OK;
    m_locked = false;

    ID3D11DeviceContext* ctx = m_device ? m_device->GetD3D11Context() : nullptr;
    if (m_mappedDirect) {
        if (ctx) ctx->Unmap(m_buf11, 0);
        m_mappedDirect = false;
        m_hasUploaded = true;
        return D3D_OK;
    }

    if (!m_lockReadOnly && ctx && !m_transientBuf.empty()) {
        if (m_isDynamic) {
            D3D11_MAPPED_SUBRESOURCE mapped{};
            D3D11_MAP mt = (m_lockOffset > 0) ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD;
            if (SUCCEEDED(ctx->Map(m_buf11, 0, mt, 0, &mapped))) {
                std::memcpy(static_cast<uint8_t*>(mapped.pData) + m_lockOffset, m_transientBuf.data(), m_lockSize);
                ctx->Unmap(m_buf11, 0);
            }
        } else {
            if (m_lockOffset == 0 && m_lockSize == m_length) {
                ctx->UpdateSubresource(m_buf11, 0, nullptr, m_transientBuf.data(), 0, 0);
            } else {
                D3D11_BOX box{ m_lockOffset, 0, 0, m_lockOffset + m_lockSize, 1, 1 };
                ctx->UpdateSubresource(m_buf11, 0, &box, m_transientBuf.data(), 0, 0);
            }
        }
        m_hasUploaded = true;
    }

    if (!m_transientBuf.empty()) {
        g_resTelemetry.bufShadowFreedBytes.fetch_add(m_transientBuf.size(), std::memory_order_relaxed);
        std::vector<uint8_t>().swap(m_transientBuf);
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DVertexBuffer8_11::GetDesc(D3DVERTEXBUFFER_DESC* pDesc) {
    if (!pDesc) return D3DERR_INVALIDCALL;
    pDesc->Format = D3DFMT_VERTEXDATA;
    pDesc->Type = D3DRTYPE_VERTEXBUFFER;
    pDesc->Usage = m_usage;
    pDesc->Pool = m_pool;
    pDesc->Size = m_length;
    pDesc->FVF = m_fvf;
    return D3D_OK;
}

// ============================================================================
// Direct3DIndexBuffer8_11
// ============================================================================
Direct3DIndexBuffer8_11::Direct3DIndexBuffer8_11(Direct3DDevice8_11* dev, uint32_t length, DWORD usage,
                                                 D3DFORMAT fmt, D3DPOOL pool, ID3D11Buffer* buf11, bool isDynamic)
    : m_device(dev)
    , m_length(length)
    , m_usage(usage)
    , m_format(fmt)
    , m_dxgiFormat(fmt == D3DFMT_INDEX32 ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT)
    , m_pool(pool)
    , m_buf11(buf11)
    , m_isDynamic(isDynamic) {
    g_resTelemetry.liveIbCount.fetch_add(1, std::memory_order_relaxed);
}

Direct3DIndexBuffer8_11::~Direct3DIndexBuffer8_11() {
    if (m_device) {
        m_device->OnIndexBufferDestroyed(this);
    }
    if (m_buf11) {
        m_buf11->Release();
        m_buf11 = nullptr;
    }
    g_resTelemetry.liveIbCount.fetch_sub(1, std::memory_order_relaxed);
}

HRESULT STDMETHODCALLTYPE Direct3DIndexBuffer8_11::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DResource8) || riid == __uuidof(IDirect3DIndexBuffer8)) {
        AddRef();
        *ppvObj = static_cast<IDirect3DIndexBuffer8*>(this);
        return S_OK;
    }
    *ppvObj = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE Direct3DIndexBuffer8_11::AddRef() {
    return m_refCount.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE Direct3DIndexBuffer8_11::Release() {
    ULONG rc = m_refCount.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (rc == 0) delete this;
    return rc;
}

HRESULT STDMETHODCALLTYPE Direct3DIndexBuffer8_11::GetDevice(IDirect3DDevice8** ppDevice) {
    if (!ppDevice) return D3DERR_INVALIDCALL;
    m_device->AddRef();
    *ppDevice = m_device;
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DIndexBuffer8_11::SetPrivateData(REFGUID, const void*, DWORD, DWORD) { return D3D_OK; }
HRESULT STDMETHODCALLTYPE Direct3DIndexBuffer8_11::GetPrivateData(REFGUID, void*, DWORD*) { return D3DERR_NOTFOUND; }
HRESULT STDMETHODCALLTYPE Direct3DIndexBuffer8_11::FreePrivateData(REFGUID) { return D3D_OK; }
DWORD STDMETHODCALLTYPE Direct3DIndexBuffer8_11::SetPriority(DWORD PriorityNew) { DWORD old = m_priority; m_priority = PriorityNew; return old; }
DWORD STDMETHODCALLTYPE Direct3DIndexBuffer8_11::GetPriority() { return m_priority; }
void STDMETHODCALLTYPE Direct3DIndexBuffer8_11::PreLoad() {}
D3DRESOURCETYPE STDMETHODCALLTYPE Direct3DIndexBuffer8_11::GetType() { return D3DRTYPE_INDEXBUFFER; }

HRESULT STDMETHODCALLTYPE Direct3DIndexBuffer8_11::Lock(UINT OffsetToLock, UINT SizeToLock, BYTE** ppbData, DWORD Flags) {
    if (!ppbData || !m_buf11 || !m_device) return D3DERR_INVALIDCALL;
    if (OffsetToLock > m_length) return D3DERR_INVALIDCALL;
    const uint32_t size = (SizeToLock == 0) ? (m_length - OffsetToLock) : std::min<uint32_t>(SizeToLock, m_length - OffsetToLock);
    const bool readOnly = (Flags & D3DLOCK_READONLY) != 0;

    m_locked = true;
    m_lockReadOnly = readOnly;
    m_lockOffset = OffsetToLock;
    m_lockSize = size;
    m_mappedDirect = false;

    ID3D11DeviceContext* ctx = m_device->GetD3D11Context();
    if (m_isDynamic && !readOnly && ctx) {
        D3D11_MAP mapType = D3D11_MAP_WRITE_DISCARD;
        if ((Flags & D3DLOCK_NOOVERWRITE) != 0 || ((Flags & D3DLOCK_DISCARD) == 0 && OffsetToLock > 0)) {
            mapType = D3D11_MAP_WRITE_NO_OVERWRITE;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(ctx->Map(m_buf11, 0, mapType, 0, &mapped))) {
            m_mappedDirect = true;
            *ppbData = static_cast<BYTE*>(mapped.pData) + OffsetToLock;
            return D3D_OK;
        }
    }

    m_transientBuf.resize(size, 0);
    if (m_hasUploaded && (readOnly || ((Flags & D3DLOCK_DISCARD) == 0 && (m_usage & D3DUSAGE_WRITEONLY) == 0))) {
        m_device->ReadbackBufferRange(m_buf11, OffsetToLock, size, m_transientBuf.data());
    }
    *ppbData = m_transientBuf.data();
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DIndexBuffer8_11::Unlock() {
    if (!m_locked) return D3D_OK;
    m_locked = false;

    ID3D11DeviceContext* ctx = m_device ? m_device->GetD3D11Context() : nullptr;
    if (m_mappedDirect) {
        if (ctx) ctx->Unmap(m_buf11, 0);
        m_mappedDirect = false;
        m_hasUploaded = true;
        return D3D_OK;
    }

    if (!m_lockReadOnly && ctx && !m_transientBuf.empty()) {
        if (m_isDynamic) {
            D3D11_MAPPED_SUBRESOURCE mapped{};
            D3D11_MAP mt = (m_lockOffset > 0) ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD;
            if (SUCCEEDED(ctx->Map(m_buf11, 0, mt, 0, &mapped))) {
                std::memcpy(static_cast<uint8_t*>(mapped.pData) + m_lockOffset, m_transientBuf.data(), m_lockSize);
                ctx->Unmap(m_buf11, 0);
            }
        } else {
            if (m_lockOffset == 0 && m_lockSize == m_length) {
                ctx->UpdateSubresource(m_buf11, 0, nullptr, m_transientBuf.data(), 0, 0);
            } else {
                D3D11_BOX box{ m_lockOffset, 0, 0, m_lockOffset + m_lockSize, 1, 1 };
                ctx->UpdateSubresource(m_buf11, 0, &box, m_transientBuf.data(), 0, 0);
            }
        }
        m_hasUploaded = true;
    }

    if (!m_transientBuf.empty()) {
        g_resTelemetry.bufShadowFreedBytes.fetch_add(m_transientBuf.size(), std::memory_order_relaxed);
        std::vector<uint8_t>().swap(m_transientBuf);
    }
    return D3D_OK;
}

HRESULT STDMETHODCALLTYPE Direct3DIndexBuffer8_11::GetDesc(D3DINDEXBUFFER_DESC* pDesc) {
    if (!pDesc) return D3DERR_INVALIDCALL;
    pDesc->Format = m_format;
    pDesc->Type = D3DRTYPE_INDEXBUFFER;
    pDesc->Usage = m_usage;
    pDesc->Pool = m_pool;
    pDesc->Size = m_length;
    return D3D_OK;
}

bool Direct3DIndexBuffer8_11::ReadbackIndices(uint32_t startIndex, uint32_t count, std::vector<uint8_t>& outBytes) {
    const uint32_t elemSize = Is32Bit() ? 4u : 2u;
    const uint32_t offset = startIndex * elemSize;
    const uint32_t bytes = count * elemSize;
    if (!m_buf11 || !m_device || offset + bytes > m_length) return false;
    outBytes.resize(bytes);
    return m_device->ReadbackBufferRange(m_buf11, offset, bytes, outBytes.data());
}

// ============================================================================
// Direct3DSwapChain8_11
// ============================================================================
Direct3DSwapChain8_11::Direct3DSwapChain8_11(Direct3DDevice8_11* dev) : m_device(dev) {
    if (m_device) m_device->AddRef();
}

Direct3DSwapChain8_11::~Direct3DSwapChain8_11() {
    if (m_device) m_device->Release();
}

HRESULT STDMETHODCALLTYPE Direct3DSwapChain8_11::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDirect3DSwapChain8)) {
        AddRef();
        *ppvObj = static_cast<IDirect3DSwapChain8*>(this);
        return S_OK;
    }
    *ppvObj = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE Direct3DSwapChain8_11::AddRef() {
    return m_refCount.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE Direct3DSwapChain8_11::Release() {
    ULONG rc = m_refCount.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (rc == 0) delete this;
    return rc;
}

HRESULT STDMETHODCALLTYPE Direct3DSwapChain8_11::Present(const RECT* pSourceRect, const RECT* pDestRect,
                                                         HWND hDestWindowOverride, const RGNDATA* pDirtyRegion) {
    return m_device ? m_device->Present(pSourceRect, pDestRect, hDestWindowOverride, pDirtyRegion) : D3DERR_INVALIDCALL;
}

HRESULT STDMETHODCALLTYPE Direct3DSwapChain8_11::GetBackBuffer(UINT iBackBuffer, D3DBACKBUFFER_TYPE Type,
                                                               IDirect3DSurface8** ppBackBuffer) {
    return m_device ? m_device->GetBackBuffer(iBackBuffer, Type, ppBackBuffer) : D3DERR_INVALIDCALL;
}

} // namespace vcdx11
