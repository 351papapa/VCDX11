#pragma once
// D3D11Device8.h - Complete zero-shadow IDirect3DDevice8 -> Direct3D 11.1 backend

#include "D3D8Interfaces.h"
#include "D3D11Resources.h"
#include "DynamicRing.h"
#include "StateCache.h"

#include <d3d11.h>
#include <dxgi.h>
#include <atomic>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace vcdx11 {

class Direct3D8_11;

// Constant buffer structs matching src/shaders/ffp_sm5.hlsl byte-for-byte
struct alignas(16) GpuLightCB {
    float diffuse[4];
    float specular[4];
    float ambient[4];
    float posRange[4];
    float dirFalloff[4];
    float atten[4];
    float spotAndType[4];
};

struct alignas(16) GpuTexStageCB {
    float    texTransform[16];
    uint32_t ops[4];
    uint32_t alphaOps[4];
    uint32_t misc[4];
};

struct alignas(16) CbSceneData {
    float view[16];
    float proj[16];
    float viewport[4];
    float camPos[4];
};

struct alignas(16) CbModelData {
    float      world[16];
    float      worldInvT[16];
    float      matDiffuse[4];
    float      matAmbient[4];
    float      matSpecular[4];
    float      matEmissive[4];
    float      globalAmbient[4];
    float      lightFlags[4];
    uint32_t   matSources[4];
    uint32_t   miscVS[4];
    GpuLightCB lights[8];
};

struct alignas(16) CbPixelData {
    float    fogColor[4];
    float    fogParams[4];
    float    texFactor[4];
    uint32_t pixelFlags[4];
    uint32_t pixelFlags2[4];
};

struct alignas(16) CbStagesData {
    GpuTexStageCB stages[8];
};

struct alignas(16) CbBonesData {
    float bones[64][16];
};

class Direct3DDevice8_11 final : public IDirect3DDevice8 {
public:
    Direct3DDevice8_11(Direct3D8_11* parentD3D, UINT adapter, D3DDEVTYPE devType,
                       HWND focusWnd, DWORD behaviorFlags);
    ~Direct3DDevice8_11();

    bool Initialize(const D3DPRESENT_PARAMETERS8& pp);
    void Shutdown();

    // IUnknown (supports IID_ID3D11Device & IID_ID3D11DeviceContext for ImGui_ImplDX11!)
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG   STDMETHODCALLTYPE AddRef() override;
    ULONG   STDMETHODCALLTYPE Release() override;

    // IDirect3DDevice8
    HRESULT STDMETHODCALLTYPE TestCooperativeLevel() override;
    UINT    STDMETHODCALLTYPE GetAvailableTextureMem() override;
    HRESULT STDMETHODCALLTYPE ResourceManagerDiscardBytes(DWORD Bytes) override;
    HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D8** ppD3D8) override;
    HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS8* pCaps) override;
    HRESULT STDMETHODCALLTYPE GetDisplayMode(D3DDISPLAYMODE* pMode) override;
    HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS* pParameters) override;
    HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT XHotSpot, UINT YHotSpot, IDirect3DSurface8* pCursorBitmap) override;
    void    STDMETHODCALLTYPE SetCursorPosition(UINT XScreenSpace, UINT YScreenSpace, DWORD Flags) override;
    BOOL    STDMETHODCALLTYPE ShowCursor(BOOL bShow) override;
    HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS8* pPresentationParameters, IDirect3DSwapChain8** ppSwapChain) override;
    HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS8* pPresentationParameters) override;
    HRESULT STDMETHODCALLTYPE Present(const RECT* pSourceRect, const RECT* pDestRect, HWND hDestWindowOverride, const RGNDATA* pDirtyRegion) override;
    HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface8** ppBackBuffer) override;
    HRESULT STDMETHODCALLTYPE GetRasterStatus(D3DRASTER_STATUS* pRasterStatus) override;
    void    STDMETHODCALLTYPE SetGammaRamp(DWORD Flags, const D3DGAMMARAMP* pRamp) override;
    void    STDMETHODCALLTYPE GetGammaRamp(D3DGAMMARAMP* pRamp) override;
    HRESULT STDMETHODCALLTYPE CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture8** ppTexture) override;
    HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DVolumeTexture8** ppVolumeTexture) override;
    HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DCubeTexture8** ppCubeTexture) override;
    HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer8** ppVertexBuffer) override;
    HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer8** ppIndexBuffer) override;
    HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, BOOL Lockable, IDirect3DSurface8** ppSurface) override;
    HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, IDirect3DSurface8** ppSurface) override;
    HRESULT STDMETHODCALLTYPE CreateImageSurface(UINT Width, UINT Height, D3DFORMAT Format, IDirect3DSurface8** ppSurface) override;
    HRESULT STDMETHODCALLTYPE CopyRects(IDirect3DSurface8* pSourceSurface, const RECT* pSourceRectsArray, UINT cRects, IDirect3DSurface8* pDestinationSurface, const POINT* pDestPointsArray) override;
    HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture8* pSourceTexture, IDirect3DBaseTexture8* pDestinationTexture) override;
    HRESULT STDMETHODCALLTYPE GetFrontBuffer(IDirect3DSurface8* pDestSurface) override;
    HRESULT STDMETHODCALLTYPE SetRenderTarget(IDirect3DSurface8* pRenderTarget, IDirect3DSurface8* pNewZStencil) override;
    HRESULT STDMETHODCALLTYPE GetRenderTarget(IDirect3DSurface8** ppRenderTarget) override;
    HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface8** ppZStencilSurface) override;
    HRESULT STDMETHODCALLTYPE BeginScene() override;
    HRESULT STDMETHODCALLTYPE EndScene() override;
    HRESULT STDMETHODCALLTYPE Clear(DWORD Count, const D3DRECT* pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil) override;
    HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix) override;
    HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix) override;
    HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix) override;
    HRESULT STDMETHODCALLTYPE SetViewport(const D3DVIEWPORT8* pViewport) override;
    HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT8* pViewport) override;
    HRESULT STDMETHODCALLTYPE SetMaterial(const D3DMATERIAL8* pMaterial) override;
    HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL8* pMaterial) override;
    HRESULT STDMETHODCALLTYPE SetLight(DWORD Index, const D3DLIGHT8* pLight) override;
    HRESULT STDMETHODCALLTYPE GetLight(DWORD Index, D3DLIGHT8* pLight) override;
    HRESULT STDMETHODCALLTYPE LightEnable(DWORD Index, BOOL Enable) override;
    HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD Index, BOOL* pEnable) override;
    HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD Index, const float* pPlane) override;
    HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD Index, float* pPlane) override;
    HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE State, DWORD Value) override;
    HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue) override;
    HRESULT STDMETHODCALLTYPE BeginStateBlock() override;
    HRESULT STDMETHODCALLTYPE EndStateBlock(DWORD* pToken) override;
    HRESULT STDMETHODCALLTYPE ApplyStateBlock(DWORD Token) override;
    HRESULT STDMETHODCALLTYPE CaptureStateBlock(DWORD Token) override;
    HRESULT STDMETHODCALLTYPE DeleteStateBlock(DWORD Token) override;
    HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE Type, DWORD* pToken) override;
    HRESULT STDMETHODCALLTYPE SetClipStatus(const D3DCLIPSTATUS8* pClipStatus) override;
    HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS8* pClipStatus) override;
    HRESULT STDMETHODCALLTYPE GetTexture(DWORD Stage, IDirect3DBaseTexture8** ppTexture) override;
    HRESULT STDMETHODCALLTYPE SetTexture(DWORD Stage, IDirect3DBaseTexture8* pTexture) override;
    HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue) override;
    HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value) override;
    HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD* pNumPasses) override;
    HRESULT STDMETHODCALLTYPE GetInfo(DWORD DevInfoID, void* pDevInfoStruct, DWORD DevInfoStructSize) override;
    HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT PaletteNumber, const PALETTEENTRY* pEntries) override;
    HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT PaletteNumber, PALETTEENTRY* pEntries) override;
    HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT PaletteNumber) override;
    HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT* PaletteNumber) override;
    HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount) override;
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT MinIndex, UINT NumVertices, UINT StartIndex, UINT PrimitiveCount) override;
    HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, const void* pVertexStreamZeroData, UINT VertexStreamZeroStride) override;
    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertexIndices, UINT PrimitiveCount, const void* pIndexData, D3DFORMAT IndexDataFormat, const void* pVertexStreamZeroData, UINT VertexStreamZeroStride) override;
    HRESULT STDMETHODCALLTYPE ProcessVertices(UINT SrcStartIndex, UINT DestIndex, UINT VertexCount, IDirect3DVertexBuffer8* pDestBuffer, DWORD Flags) override;
    HRESULT STDMETHODCALLTYPE CreateVertexShader(const DWORD* pDeclaration, const DWORD* pFunction, DWORD* pHandle, DWORD Usage) override;
    HRESULT STDMETHODCALLTYPE SetVertexShader(DWORD Handle) override;
    HRESULT STDMETHODCALLTYPE GetVertexShader(DWORD* pHandle) override;
    HRESULT STDMETHODCALLTYPE DeleteVertexShader(DWORD Handle) override;
    HRESULT STDMETHODCALLTYPE SetVertexShaderConstant(DWORD Register, const void* pConstantData, DWORD ConstantCount) override;
    HRESULT STDMETHODCALLTYPE GetVertexShaderConstant(DWORD Register, void* pConstantData, DWORD ConstantCount) override;
    HRESULT STDMETHODCALLTYPE GetVertexShaderDeclaration(DWORD Handle, void* pData, DWORD* pSizeOfData) override;
    HRESULT STDMETHODCALLTYPE GetVertexShaderFunction(DWORD Handle, void* pData, DWORD* pSizeOfData) override;
    HRESULT STDMETHODCALLTYPE SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer8* pStreamData, UINT Stride) override;
    HRESULT STDMETHODCALLTYPE GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer8** ppStreamData, UINT* pStride) override;
    HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer8* pIndexData, UINT BaseVertexIndex) override;
    HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer8** ppIndexData, UINT* pBaseVertexIndex) override;
    HRESULT STDMETHODCALLTYPE CreatePixelShader(const DWORD* pFunction, DWORD* pHandle) override;
    HRESULT STDMETHODCALLTYPE SetPixelShader(DWORD Handle) override;
    HRESULT STDMETHODCALLTYPE GetPixelShader(DWORD* pHandle) override;
    HRESULT STDMETHODCALLTYPE DeletePixelShader(DWORD Handle) override;
    HRESULT STDMETHODCALLTYPE SetPixelShaderConstant(DWORD Register, const void* pConstantData, DWORD ConstantCount) override;
    HRESULT STDMETHODCALLTYPE GetPixelShaderConstant(DWORD Register, void* pConstantData, DWORD ConstantCount) override;
    HRESULT STDMETHODCALLTYPE GetPixelShaderFunction(DWORD Handle, void* pData, DWORD* pSizeOfData) override;
    HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT Handle, const float* pNumSegs, const D3DRECTPATCH_INFO* pRectPatchInfo) override;
    HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT Handle, const float* pNumSegs, const D3DTRIPATCH_INFO* pTriPatchInfo) override;
    HRESULT STDMETHODCALLTYPE DeletePatch(UINT Handle) override;

    // Internal DX11 accessors & helpers
    ID3D11Device*        GetD3D11Device() const { return m_dev11; }
    ID3D11DeviceContext* GetD3D11Context() const { return m_ctx11; }
    IDXGISwapChain*      GetSwapChain() const { return m_swapChain; }

    bool ReadbackTextureSubresource(ID3D11Texture2D* tex, uint32_t subresource, uint32_t w, uint32_t h,
                                    D3DFORMAT dstFmt, std::vector<uint8_t>& outBuf);
    bool ReadbackBufferRange(ID3D11Buffer* buf, uint32_t offset, uint32_t size, void* dst);

    void OnTextureDestroyed(Direct3DTexture8_11* tex);
    void OnVertexBufferDestroyed(Direct3DVertexBuffer8_11* vb);
    void OnIndexBufferDestroyed(Direct3DIndexBuffer8_11* ib);

    static Direct3DDevice8_11* GetActiveDevice();

private:
    static constexpr uint32_t MAX_RENDER_STATES = 256;
    static constexpr uint32_t MAX_TEX_STAGES    = 8;
    static constexpr uint32_t MAX_TSS_TYPES     = 32;
    static constexpr uint32_t MAX_LIGHTS        = 8;
    static constexpr uint32_t MAX_WORLD_MATS    = 64;
    static constexpr uint32_t MAX_PALETTES      = 1024;

    struct StateBlock {
        bool full = false;
        std::unordered_map<uint32_t, DWORD> renderStates;
        std::unordered_map<uint32_t, DWORD> tss[MAX_TEX_STAGES];
        bool hasFvf = false;
        DWORD fvf = 0;
        bool hasViewport = false;
        D3DVIEWPORT8 viewport{};
        bool hasMaterial = false;
        D3DMATERIAL8 material{};
        bool hasTextures[MAX_TEX_STAGES]{};
        Direct3DTexture8_11* textures[MAX_TEX_STAGES]{};
    };

    void InitDefaultRenderStates();
    bool CreateSwapChainResources(uint32_t width, uint32_t height, D3DFORMAT depthFmt);
    void ReleaseSwapChainResources();
    bool CreateConstantBuffersAndPalette();
    void BindActiveRenderTargets();
    void InvalidateCachedPipeline();

    bool PrepareDrawState(uint32_t activeFvf, bool& outIsRHW);
    void UploadConstantBuffer(ID3D11Buffer* cb, const void* data, size_t bytes);
    void DrawClearRects(DWORD count, const D3DRECT* rects, DWORD flags, D3DCOLOR color, float z);
    void PollBackbufferScreenshot();
    bool SaveBackbufferToBmp(const char* outPath);

    std::atomic<ULONG>   m_refCount{1};
    Direct3D8_11*        m_parentD3D = nullptr;
    UINT                 m_adapter = 0;
    D3DDEVTYPE           m_devType = D3DDEVTYPE_HAL;
    HWND                 m_focusWnd = nullptr;
    HWND                 m_deviceWnd = nullptr;
    DWORD                m_behaviorFlags = 0;
    D3DPRESENT_PARAMETERS8 m_pp{};

    ID3D11Device*             m_dev11 = nullptr;
    ID3D11DeviceContext*      m_ctx11 = nullptr;
    IDXGISwapChain*           m_swapChain = nullptr;
    ID3D11Texture2D*          m_backBufferTex = nullptr;
    ID3D11RenderTargetView*   m_backBufferRTV = nullptr;
    ID3D11Texture2D*          m_depthTex = nullptr;
    ID3D11DepthStencilView*   m_depthDSV = nullptr;
    ID3D11ShaderResourceView* m_depthSRV = nullptr;

    Direct3DSurface8_11*      m_backBufferSurf = nullptr;
    Direct3DSurface8_11*      m_depthStencilSurf = nullptr;
    Direct3DSurface8_11*      m_currentRT = nullptr;
    Direct3DSurface8_11*      m_currentDS = nullptr;

    StateCache                m_stateCache;
    DynamicRing               m_ring;

    ID3D11Buffer*             m_cbScene = nullptr;
    ID3D11Buffer*             m_cbModel = nullptr;
    ID3D11Buffer*             m_cbPixel = nullptr;
    ID3D11Buffer*             m_cbStages = nullptr;
    ID3D11Buffer*             m_cbBones = nullptr;

    ID3D11Texture2D*          m_paletteTex = nullptr;
    ID3D11ShaderResourceView* m_paletteSRV = nullptr;
    std::vector<PALETTEENTRY> m_palettes; // MAX_PALETTES * 256
    uint32_t                  m_currentPalette = 0;

    // Shadowed D3D8 states
    DWORD                     m_renderStates[MAX_RENDER_STATES]{};
    DWORD                     m_tss[MAX_TEX_STAGES][MAX_TSS_TYPES]{};
    Direct3DTexture8_11*      m_boundTextures[MAX_TEX_STAGES]{};
    D3DMATRIX                 m_viewMat{};
    D3DMATRIX                 m_projMat{};
    D3DMATRIX                 m_texMat[MAX_TEX_STAGES]{};
    D3DMATRIX                 m_worldMats[MAX_WORLD_MATS]{};
    D3DMATERIAL8              m_material{};
    D3DLIGHT8                 m_lights[MAX_LIGHTS]{};
    bool                      m_lightEnabled[MAX_LIGHTS]{};
    D3DVIEWPORT8              m_viewport{};
    DWORD                     m_currentFvf = D3DFVF_XYZ;
    D3DGAMMARAMP              m_gammaRamp{};

    Direct3DVertexBuffer8_11* m_streamVB = nullptr;
    UINT                      m_streamStride = 0;
    Direct3DIndexBuffer8_11*  m_indexBuffer = nullptr;
    UINT                      m_baseVertexIndex = 0;

    // Dirty flags & bound D3D11 state caches to minimize API churn
    bool                      m_cbSceneDirty = true;
    bool                      m_cbModelDirty = true;
    bool                      m_cbPixelDirty = true;
    bool                      m_cbStagesDirty = true;
    bool                      m_cbBonesDirty = true;
    bool                      m_rsDirty = true;
    bool                      m_dsDirty = true;
    bool                      m_bsDirty = true;
    bool                      m_sampDirty[MAX_TEX_STAGES]{ true, true, true, true, true, true, true, true };
    bool                      m_srvDirty[MAX_TEX_STAGES]{ true, true, true, true, true, true, true, true };
    bool                      m_viewportDirty = true;
    bool                      m_psBound = false;

    ID3D11VertexShader*       m_boundVS = nullptr;
    ID3D11InputLayout*        m_boundLayout = nullptr;
    ID3D11RasterizerState*    m_boundRS = nullptr;
    ID3D11DepthStencilState*  m_boundDS = nullptr;
    ID3D11BlendState*         m_boundBS = nullptr;
    ID3D11SamplerState*       m_boundSamplers[MAX_TEX_STAGES]{};
    ID3D11ShaderResourceView* m_boundSRVs[MAX_TEX_STAGES]{};
    bool                      m_lastDrawWasRHW = false;

    // State blocks
    bool                      m_recordingStateBlock = false;
    StateBlock                m_currentRecordBlock;
    uint32_t                  m_nextStateBlockToken = 1;
    std::unordered_map<uint32_t, StateBlock> m_stateBlocks;

    // Telemetry
    uint32_t                  m_frameCount = 0;
    uint64_t                  m_frameDrawCalls = 0;
    uint64_t                  m_totalDrawCalls = 0;
    LARGE_INTEGER             m_qpcFreq{};
    LARGE_INTEGER             m_lastTelemetryQpc{};
    uint32_t                  m_framesSinceTelemetry = 0;
};

} // namespace vcdx11
