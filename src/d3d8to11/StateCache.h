#pragma once
// StateCache.h - Persistent hashed COM state caches & FVF SM 5.0 shader compiler with .cso disk cache

#include "D3D8Interfaces.h"
#include <d3d11.h>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace vcdx11 {

struct RasterizerKey {
    uint8_t  cullMode = 3;         // D3DCULL_CCW
    uint8_t  fillMode = 3;         // D3DFILL_SOLID
    uint8_t  zBias = 0;            // 0..16
    uint8_t  depthClipEnable = 1;  // 0 for RHW when Z disabled
    uint8_t  scissorEnable = 0;
    uint8_t  pad[3]{};

    uint64_t Hash() const;
};

struct DepthStencilKey {
    uint8_t  zEnable = 1;
    uint8_t  zWriteEnable = 1;
    uint8_t  zFunc = 4;            // D3DCMP_LESSEQUAL
    uint8_t  stencilEnable = 0;
    uint8_t  pad[4]{};

    uint64_t Hash() const;
};

struct BlendKey {
    uint8_t  alphaBlendEnable = 0;
    uint8_t  srcBlend = 2;         // D3DBLEND_ONE
    uint8_t  dstBlend = 1;         // D3DBLEND_ZERO
    uint8_t  blendOp = 1;          // D3DBLENDOP_ADD
    uint8_t  colorWriteMask = 0x0F;
    uint8_t  pad[3]{};

    uint64_t Hash() const;
};

struct SamplerKey {
    uint8_t  addressU = 1;         // D3DTADDRESS_WRAP
    uint8_t  addressV = 1;
    uint8_t  addressW = 1;
    uint8_t  minFilter = 1;        // D3DTEXF_POINT
    uint8_t  magFilter = 1;
    uint8_t  mipFilter = 0;        // D3DTEXF_NONE
    uint8_t  maxAnisotropy = 1;
    uint8_t  maxMipLevel = 0;
    uint32_t borderColor = 0;
    float    mipLodBias = 0.0f;

    uint64_t Hash() const;
};

struct FvfShaderBundle {
    ID3D11VertexShader* vs = nullptr;
    ID3D11InputLayout*  layout = nullptr;
    uint32_t            fvfStride = 0;
};

class StateCache {
public:
    StateCache() = default;
    ~StateCache();

    bool Init(ID3D11Device* dev);
    void Shutdown();

    ID3D11RasterizerState*   GetRasterizerState(const RasterizerKey& key);
    ID3D11DepthStencilState* GetDepthStencilState(const DepthStencilKey& key);
    ID3D11BlendState*        GetBlendState(const BlendKey& key);
    ID3D11SamplerState*      GetSamplerState(const SamplerKey& key);

    ID3D11PixelShader*       GetFfpPixelShader() const { return m_ffpPS; }
    const FvfShaderBundle*   GetFvfVertexShader(uint32_t fvf);

    static uint32_t          CalcFvfStride(uint32_t fvf);

    size_t GetRasterizerCacheSize() const { return m_rsCache.size(); }
    size_t GetDepthStencilCacheSize() const { return m_dsCache.size(); }
    size_t GetBlendCacheSize() const { return m_bsCache.size(); }
    size_t GetSamplerCacheSize() const { return m_sampCache.size(); }
    size_t GetFvfShaderCacheSize() const { return m_fvfCache.size(); }

private:
    bool CompileOrLoadShader(const std::string& cacheTag, const char* entryPoint, const char* profile,
                             const D3D_SHADER_MACRO* macros, ID3DBlob** outBlob);

    ID3D11Device* m_dev = nullptr;
    uint64_t      m_srcHash = 0;
    ID3D11PixelShader* m_ffpPS = nullptr;

    std::unordered_map<uint64_t, ID3D11RasterizerState*>   m_rsCache;
    std::unordered_map<uint64_t, ID3D11DepthStencilState*> m_dsCache;
    std::unordered_map<uint64_t, ID3D11BlendState*>        m_bsCache;
    std::unordered_map<uint64_t, ID3D11SamplerState*>      m_sampCache;
    std::unordered_map<uint32_t, FvfShaderBundle>          m_fvfCache;
};

} // namespace vcdx11
