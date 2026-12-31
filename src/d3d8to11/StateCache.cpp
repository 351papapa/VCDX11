#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3dcompiler.h>

#include "StateCache.h"
#include "../core/Config.h"
#include "../core/Logger.h"
#include "../shaders/FfpShaderSource.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace vcdx11 {

namespace {

uint64_t Fnv1a64(const void* data, size_t len) {
    const auto* p = static_cast<const uint8_t*>(data);
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

D3D11_COMPARISON_FUNC ToD3D11Cmp(uint32_t d3dCmp) {
    switch (d3dCmp) {
        case D3DCMP_NEVER:        return D3D11_COMPARISON_NEVER;
        case D3DCMP_LESS:         return D3D11_COMPARISON_LESS;
        case D3DCMP_EQUAL:        return D3D11_COMPARISON_EQUAL;
        case D3DCMP_LESSEQUAL:    return D3D11_COMPARISON_LESS_EQUAL;
        case D3DCMP_GREATER:      return D3D11_COMPARISON_GREATER;
        case D3DCMP_NOTEQUAL:     return D3D11_COMPARISON_NOT_EQUAL;
        case D3DCMP_GREATEREQUAL: return D3D11_COMPARISON_GREATER_EQUAL;
        case D3DCMP_ALWAYS:       return D3D11_COMPARISON_ALWAYS;
        default:                  return D3D11_COMPARISON_LESS_EQUAL;
    }
}

D3D11_BLEND ToD3D11Blend(uint32_t b, bool isAlpha) {
    switch (b) {
        case D3DBLEND_ZERO:            return D3D11_BLEND_ZERO;
        case D3DBLEND_ONE:             return D3D11_BLEND_ONE;
        case D3DBLEND_SRCCOLOR:        return isAlpha ? D3D11_BLEND_SRC_ALPHA : D3D11_BLEND_SRC_COLOR;
        case D3DBLEND_INVSRCCOLOR:     return isAlpha ? D3D11_BLEND_INV_SRC_ALPHA : D3D11_BLEND_INV_SRC_COLOR;
        case D3DBLEND_SRCALPHA:        return D3D11_BLEND_SRC_ALPHA;
        case D3DBLEND_INVSRCALPHA:     return D3D11_BLEND_INV_SRC_ALPHA;
        case D3DBLEND_DESTALPHA:       return D3D11_BLEND_DEST_ALPHA;
        case D3DBLEND_INVDESTALPHA:    return D3D11_BLEND_INV_DEST_ALPHA;
        case D3DBLEND_DESTCOLOR:       return isAlpha ? D3D11_BLEND_DEST_ALPHA : D3D11_BLEND_DEST_COLOR;
        case D3DBLEND_INVDESTCOLOR:    return isAlpha ? D3D11_BLEND_INV_DEST_ALPHA : D3D11_BLEND_INV_DEST_COLOR;
        case D3DBLEND_SRCALPHASAT:     return D3D11_BLEND_SRC_ALPHA_SAT;
        default:                       return D3D11_BLEND_ONE;
    }
}

D3D11_BLEND_OP ToD3D11BlendOp(uint32_t op) {
    switch (op) {
        case D3DBLENDOP_ADD:         return D3D11_BLEND_OP_ADD;
        case D3DBLENDOP_SUBTRACT:    return D3D11_BLEND_OP_SUBTRACT;
        case D3DBLENDOP_REVSUBTRACT: return D3D11_BLEND_OP_REV_SUBTRACT;
        case D3DBLENDOP_MIN:         return D3D11_BLEND_OP_MIN;
        case D3DBLENDOP_MAX:         return D3D11_BLEND_OP_MAX;
        default:                     return D3D11_BLEND_OP_ADD;
    }
}

D3D11_TEXTURE_ADDRESS_MODE ToD3D11Address(uint32_t addr) {
    switch (addr) {
        case D3DTADDRESS_WRAP:       return D3D11_TEXTURE_ADDRESS_WRAP;
        case D3DTADDRESS_MIRROR:     return D3D11_TEXTURE_ADDRESS_MIRROR;
        case D3DTADDRESS_CLAMP:      return D3D11_TEXTURE_ADDRESS_CLAMP;
        case D3DTADDRESS_BORDER:     return D3D11_TEXTURE_ADDRESS_BORDER;
        case D3DTADDRESS_MIRRORONCE: return D3D11_TEXTURE_ADDRESS_MIRROR_ONCE;
        default:                     return D3D11_TEXTURE_ADDRESS_WRAP;
    }
}

uint32_t GetTexCoordComponentCount(uint32_t fvf, uint32_t texIdx) {
    const uint32_t bits = (fvf >> (16u + texIdx * 2u)) & 3u;
    switch (bits) {
        case 0: return 2; // D3DFVF_TEXTUREFORMAT2
        case 1: return 3; // D3DFVF_TEXTUREFORMAT3
        case 2: return 4; // D3DFVF_TEXTUREFORMAT4
        case 3: return 1; // D3DFVF_TEXTUREFORMAT1
        default: return 2;
    }
}

DXGI_FORMAT GetTexCoordFormat(uint32_t count) {
    switch (count) {
        case 1: return DXGI_FORMAT_R32_FLOAT;
        case 3: return DXGI_FORMAT_R32G32B32_FLOAT;
        case 4: return DXGI_FORMAT_R32G32B32A32_FLOAT;
        default: return DXGI_FORMAT_R32G32_FLOAT;
    }
}

const char* GetTexCoordTypeStr(uint32_t count) {
    switch (count) {
        case 1: return "float";
        case 3: return "float3";
        case 4: return "float4";
        default: return "float2";
    }
}

const char* GetSmallIntStr(uint32_t v) {
    static const char* kNums[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8" };
    return (v <= 8u) ? kNums[v] : "0";
}

} // namespace

uint64_t RasterizerKey::Hash() const {
    return Fnv1a64(this, sizeof(*this));
}

uint64_t DepthStencilKey::Hash() const {
    return Fnv1a64(this, sizeof(*this));
}

uint64_t BlendKey::Hash() const {
    return Fnv1a64(this, sizeof(*this));
}

uint64_t SamplerKey::Hash() const {
    return Fnv1a64(this, sizeof(*this));
}

StateCache::~StateCache() {
    Shutdown();
}

bool StateCache::Init(ID3D11Device* dev) {
    m_dev = dev;
    m_srcHash = Fnv1a64(kFfpSm5HlslSource, std::strlen(kFfpSm5HlslSource));

    if (g_cfg.enableShaderDiskCache && !g_cfg.cacheDir.empty()) {
        CreateDirectoryA(g_cfg.cacheDir.c_str(), nullptr);
    }

    ID3DBlob* psBlob = nullptr;
    if (!CompileOrLoadShader("ps_ffp", "ps_main", "ps_5_0", nullptr, &psBlob)) {
        Logger::Log("ERROR: StateCache failed to compile FFP SM 5.0 Pixel Shader!");
        return false;
    }

    HRESULT hr = m_dev->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_ffpPS);
    psBlob->Release();
    if (FAILED(hr) || !m_ffpPS) {
        Logger::Log("ERROR: CreatePixelShader failed hr=0x%08X", static_cast<uint32_t>(hr));
        return false;
    }

    // Prewarm the most frequent GTA VC FVFs so gameplay starts with zero shader compile stutter
    static const uint32_t kPrewarmFvfs[] = {
        D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1,                   // 0x144 (CFont, CSprite2d, HUD, Radar)
        D3DFVF_XYZRHW | D3DFVF_DIFFUSE,                                 // 0x044 (Solid 2D rects, MemoryHud)
        D3DFVF_XYZ    | D3DFVF_DIFFUSE | D3DFVF_TEX1,                   // 0x142 (World buildings, Im3D, water)
        D3DFVF_XYZ    | D3DFVF_DIFFUSE,                                 // 0x042 (Sky, untextured Im3D)
        D3DFVF_XYZ    | D3DFVF_NORMAL  | D3DFVF_DIFFUSE | D3DFVF_TEX1,  // 0x152 (Vehicles, peds, weapons)
        D3DFVF_XYZ    | D3DFVF_NORMAL  | D3DFVF_TEX1,                   // 0x112 (Lit meshes without diffuse)
        D3DFVF_XYZ    | D3DFVF_NORMAL  | D3DFVF_DIFFUSE | D3DFVF_TEX2,  // 0x252 (Dual-UV / MatFX)
        D3DFVF_XYZ    | D3DFVF_DIFFUSE | D3DFVF_TEX2                    // 0x242 (Dual-UV world)
    };
    for (uint32_t fvf : kPrewarmFvfs) {
        GetFvfVertexShader(fvf);
    }

    Logger::Log("StateCache initialized: SM 5.0 FFP PS + %zu prewarmed FVF VS permutations (srcHash=%016llX)",
        m_fvfCache.size(), static_cast<unsigned long long>(m_srcHash));
    return true;
}

void StateCache::Shutdown() {
    for (auto& kv : m_rsCache)   if (kv.second) kv.second->Release();
    for (auto& kv : m_dsCache)   if (kv.second) kv.second->Release();
    for (auto& kv : m_bsCache)   if (kv.second) kv.second->Release();
    for (auto& kv : m_sampCache) if (kv.second) kv.second->Release();
    for (auto& kv : m_fvfCache) {
        if (kv.second.vs)     kv.second.vs->Release();
        if (kv.second.layout) kv.second.layout->Release();
    }
    m_rsCache.clear();
    m_dsCache.clear();
    m_bsCache.clear();
    m_sampCache.clear();
    m_fvfCache.clear();

    if (m_ffpPS) { m_ffpPS->Release(); m_ffpPS = nullptr; }
    m_dev = nullptr;
}

bool StateCache::CompileOrLoadShader(const std::string& cacheTag, const char* entryPoint, const char* profile,
                                     const D3D_SHADER_MACRO* macros, ID3DBlob** outBlob) {
    *outBlob = nullptr;

    char cacheFile[512]{};
    if (g_cfg.enableShaderDiskCache && !g_cfg.cacheDir.empty()) {
        snprintf(cacheFile, sizeof(cacheFile), "%s%s_%016llX.cso",
            g_cfg.cacheDir.c_str(), cacheTag.c_str(), static_cast<unsigned long long>(m_srcHash));
        FILE* f = fopen(cacheFile, "rb");
        if (f) {
            fseek(f, 0, SEEK_END);
            long sz = ftell(f);
            fseek(f, 0, SEEK_SET);
            if (sz > 32 && sz < 16 * 1024 * 1024) {
                ID3DBlob* blob = nullptr;
                if (SUCCEEDED(D3DCreateBlob(static_cast<SIZE_T>(sz), &blob)) && blob) {
                    if (fread(blob->GetBufferPointer(), 1, static_cast<size_t>(sz), f) == static_cast<size_t>(sz)) {
                        fclose(f);
                        *outBlob = blob;
                        return true;
                    }
                    blob->Release();
                }
            }
            fclose(f);
        }
    }

    ID3DBlob* code = nullptr;
    ID3DBlob* err = nullptr;
    UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL3 | D3DCOMPILE_ENABLE_STRICTNESS;
    HRESULT hr = D3DCompile(
        kFfpSm5HlslSource,
        std::strlen(kFfpSm5HlslSource),
        "ffp_sm5.hlsl",
        macros,
        nullptr,
        entryPoint,
        profile,
        flags,
        0,
        &code,
        &err);

    if (FAILED(hr) || !code) {
        Logger::Log("ERROR: D3DCompile(%s, %s, %s) failed hr=0x%08X: %s",
            cacheTag.c_str(), entryPoint, profile, static_cast<uint32_t>(hr),
            err ? static_cast<const char*>(err->GetBufferPointer()) : "(no error text)");
        if (err) err->Release();
        if (code) code->Release();
        return false;
    }
    if (err) err->Release();

    if (g_cfg.enableShaderDiskCache && cacheFile[0] != '\0') {
        std::string tmpPath = std::string(cacheFile) + ".tmp";
        FILE* f = fopen(tmpPath.c_str(), "wb");
        if (f) {
            fwrite(code->GetBufferPointer(), 1, code->GetBufferSize(), f);
            fclose(f);
            MoveFileExA(tmpPath.c_str(), cacheFile, MOVEFILE_REPLACE_EXISTING);
        }
    }

    *outBlob = code;
    return true;
}

ID3D11RasterizerState* StateCache::GetRasterizerState(const RasterizerKey& key) {
    uint64_t h = key.Hash();
    auto it = m_rsCache.find(h);
    if (it != m_rsCache.end()) return it->second;

    D3D11_RASTERIZER_DESC desc{};
    desc.FillMode = (g_cfg.forceWireframe || key.fillMode == D3DFILL_WIREFRAME)
        ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID;
    switch (key.cullMode) {
        case D3DCULL_NONE: desc.CullMode = D3D11_CULL_NONE;  break;
        case D3DCULL_CW:   desc.CullMode = D3D11_CULL_FRONT; break;
        case D3DCULL_CCW:
        default:           desc.CullMode = D3D11_CULL_BACK;  break;
    }
    desc.FrontCounterClockwise = FALSE;
    desc.DepthBias = -static_cast<INT>(key.zBias) * 8;
    desc.DepthBiasClamp = 0.0f;
    desc.SlopeScaledDepthBias = -static_cast<float>(key.zBias) * 0.10f;
    desc.DepthClipEnable = key.depthClipEnable ? TRUE : FALSE;
    desc.ScissorEnable = key.scissorEnable ? TRUE : FALSE;
    desc.MultisampleEnable = FALSE;
    desc.AntialiasedLineEnable = FALSE;

    ID3D11RasterizerState* state = nullptr;
    if (FAILED(m_dev->CreateRasterizerState(&desc, &state))) return nullptr;
    m_rsCache.emplace(h, state);
    return state;
}

ID3D11DepthStencilState* StateCache::GetDepthStencilState(const DepthStencilKey& key) {
    uint64_t h = key.Hash();
    auto it = m_dsCache.find(h);
    if (it != m_dsCache.end()) return it->second;

    D3D11_DEPTH_STENCIL_DESC desc{};
    desc.DepthEnable = key.zEnable ? TRUE : FALSE;
    desc.DepthWriteMask = (key.zEnable && key.zWriteEnable) ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
    desc.DepthFunc = ToD3D11Cmp(key.zFunc);
    desc.StencilEnable = FALSE;
    desc.StencilReadMask = 0xFF;
    desc.StencilWriteMask = 0xFF;

    ID3D11DepthStencilState* state = nullptr;
    if (FAILED(m_dev->CreateDepthStencilState(&desc, &state))) return nullptr;
    m_dsCache.emplace(h, state);
    return state;
}

ID3D11BlendState* StateCache::GetBlendState(const BlendKey& key) {
    uint64_t h = key.Hash();
    auto it = m_bsCache.find(h);
    if (it != m_bsCache.end()) return it->second;

    D3D11_BLEND_DESC desc{};
    desc.AlphaToCoverageEnable = FALSE;
    desc.IndependentBlendEnable = FALSE;
    auto& rt = desc.RenderTarget[0];
    rt.BlendEnable = key.alphaBlendEnable ? TRUE : FALSE;
    rt.SrcBlend = ToD3D11Blend(key.srcBlend, false);
    rt.DestBlend = ToD3D11Blend(key.dstBlend, false);
    rt.BlendOp = ToD3D11BlendOp(key.blendOp);
    rt.SrcBlendAlpha = ToD3D11Blend(key.srcBlend, true);
    rt.DestBlendAlpha = ToD3D11Blend(key.dstBlend, true);
    rt.BlendOpAlpha = ToD3D11BlendOp(key.blendOp);
    rt.RenderTargetWriteMask = key.colorWriteMask & 0x0Fu;

    ID3D11BlendState* state = nullptr;
    if (FAILED(m_dev->CreateBlendState(&desc, &state))) return nullptr;
    m_bsCache.emplace(h, state);
    return state;
}

ID3D11SamplerState* StateCache::GetSamplerState(const SamplerKey& key) {
    uint64_t h = key.Hash();
    auto it = m_sampCache.find(h);
    if (it != m_sampCache.end()) return it->second;

    D3D11_SAMPLER_DESC desc{};
    const bool minLin = (key.minFilter >= D3DTEXF_LINEAR);
    const bool magLin = (key.magFilter >= D3DTEXF_LINEAR);
    const bool mipLin = (key.mipFilter >= D3DTEXF_LINEAR);
    const bool hasMip = (key.mipFilter != D3DTEXF_NONE);
    const uint32_t maxAniso = std::min<uint32_t>(
        std::max<uint32_t>(1u, key.maxAnisotropy), g_cfg.maxAnisotropy);

    if ((key.minFilter == D3DTEXF_ANISOTROPIC || key.magFilter == D3DTEXF_ANISOTROPIC ||
        (g_cfg.maxAnisotropy > 1 && minLin && magLin && hasMip)) && maxAniso > 1u) {
        desc.Filter = D3D11_FILTER_ANISOTROPIC;
        desc.MaxAnisotropy = maxAniso;
    } else if (!minLin && !magLin && !mipLin) {
        desc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        desc.MaxAnisotropy = 1;
    } else if (!minLin && !magLin && mipLin) {
        desc.Filter = D3D11_FILTER_MIN_MAG_POINT_MIP_LINEAR;
        desc.MaxAnisotropy = 1;
    } else if (!minLin && magLin && !mipLin) {
        desc.Filter = D3D11_FILTER_MIN_POINT_MAG_LINEAR_MIP_POINT;
        desc.MaxAnisotropy = 1;
    } else if (!minLin && magLin && mipLin) {
        desc.Filter = D3D11_FILTER_MIN_POINT_MAG_MIP_LINEAR;
        desc.MaxAnisotropy = 1;
    } else if (minLin && !magLin && !mipLin) {
        desc.Filter = D3D11_FILTER_MIN_LINEAR_MAG_MIP_POINT;
        desc.MaxAnisotropy = 1;
    } else if (minLin && !magLin && mipLin) {
        desc.Filter = D3D11_FILTER_MIN_LINEAR_MAG_POINT_MIP_LINEAR;
        desc.MaxAnisotropy = 1;
    } else if (minLin && magLin && !mipLin) {
        desc.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        desc.MaxAnisotropy = 1;
    } else {
        desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        desc.MaxAnisotropy = 1;
    }

    desc.AddressU = ToD3D11Address(key.addressU);
    desc.AddressV = ToD3D11Address(key.addressV);
    desc.AddressW = ToD3D11Address(key.addressW);
    desc.MipLODBias = key.mipLodBias;
    desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    desc.BorderColor[0] = ((key.borderColor >> 16) & 0xFFu) / 255.0f;
    desc.BorderColor[1] = ((key.borderColor >>  8) & 0xFFu) / 255.0f;
    desc.BorderColor[2] = ((key.borderColor >>  0) & 0xFFu) / 255.0f;
    desc.BorderColor[3] = ((key.borderColor >> 24) & 0xFFu) / 255.0f;
    desc.MinLOD = static_cast<float>(key.maxMipLevel);
    desc.MaxLOD = hasMip ? D3D11_FLOAT32_MAX : static_cast<float>(key.maxMipLevel);

    ID3D11SamplerState* state = nullptr;
    if (FAILED(m_dev->CreateSamplerState(&desc, &state))) return nullptr;
    m_sampCache.emplace(h, state);
    return state;
}

uint32_t StateCache::CalcFvfStride(uint32_t fvf) {
    uint32_t stride = 0;
    const uint32_t pos = fvf & D3DFVF_POSITION_MASK;
    switch (pos) {
        case D3DFVF_XYZ:    stride += 12; break;
        case D3DFVF_XYZRHW: stride += 16; break;
        case D3DFVF_XYZB1:  stride += 16; break;
        case D3DFVF_XYZB2:  stride += 20; break;
        case D3DFVF_XYZB3:  stride += 24; break;
        case D3DFVF_XYZB4:  stride += 28; break;
        case D3DFVF_XYZB5:  stride += 32; break;
        default:            stride += 12; break;
    }
    if (fvf & D3DFVF_NORMAL)   stride += 12;
    if (fvf & D3DFVF_PSIZE)    stride += 4;
    if (fvf & D3DFVF_DIFFUSE)  stride += 4;
    if (fvf & D3DFVF_SPECULAR) stride += 4;

    const uint32_t texCount = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
    for (uint32_t i = 0; i < texCount; ++i) {
        stride += GetTexCoordComponentCount(fvf, i) * 4u;
    }
    return stride;
}

const FvfShaderBundle* StateCache::GetFvfVertexShader(uint32_t fvf) {
    // Normalize FVF key (preserve position, normal, psize, diffuse, specular, texcount, ubyte4, texcoord sizes)
    uint32_t normFvf = fvf & 0xFFFF1FFEu;
    if ((normFvf & D3DFVF_POSITION_MASK) == 0u) {
        normFvf |= D3DFVF_XYZ;
    }

    auto it = m_fvfCache.find(normFvf);
    if (it != m_fvfCache.end()) return &it->second;

    std::vector<D3D11_INPUT_ELEMENT_DESC> elems;
    std::vector<D3D_SHADER_MACRO> macros;

    const uint32_t pos = normFvf & D3DFVF_POSITION_MASK;
    const bool lastBetaUbyte4 = (normFvf & D3DFVF_LASTBETA_UBYTE4) != 0;
    uint32_t blendWeights = 0;
    bool hasIndices = false;

    if (pos == D3DFVF_XYZRHW) {
        elems.push_back({ "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
        macros.push_back({ "FVF_RHW", "1" });
    } else {
        elems.push_back({ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
        uint32_t betas = 0;
        switch (pos) {
            case D3DFVF_XYZB1: betas = 1; break;
            case D3DFVF_XYZB2: betas = 2; break;
            case D3DFVF_XYZB3: betas = 3; break;
            case D3DFVF_XYZB4: betas = 4; break;
            case D3DFVF_XYZB5: betas = 5; break;
            default:           betas = 0; break;
        }
        if (betas > 0) {
            if (lastBetaUbyte4 || betas == 5) {
                blendWeights = betas - 1;
                hasIndices = true;
            } else {
                blendWeights = betas;
            }
            if (blendWeights > 0) {
                DXGI_FORMAT wf = DXGI_FORMAT_R32_FLOAT;
                if (blendWeights == 2) wf = DXGI_FORMAT_R32G32_FLOAT;
                else if (blendWeights == 3) wf = DXGI_FORMAT_R32G32B32_FLOAT;
                else if (blendWeights >= 4) wf = DXGI_FORMAT_R32G32B32A32_FLOAT;
                elems.push_back({ "BLENDWEIGHT", 0, wf, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
                macros.push_back({ "FVF_BLEND_WEIGHTS", GetSmallIntStr(blendWeights) });
            }
            if (hasIndices) {
                elems.push_back({ "BLENDINDICES", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
                macros.push_back({ "FVF_LASTBETA_UBYTE4", "1" });
            }
        }
    }

    if (normFvf & D3DFVF_NORMAL) {
        elems.push_back({ "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
        macros.push_back({ "FVF_NORMAL", "1" });
    }
    if (normFvf & D3DFVF_PSIZE) {
        elems.push_back({ "PSIZE", 0, DXGI_FORMAT_R32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
        macros.push_back({ "FVF_PSIZE", "1" });
    }
    if (normFvf & D3DFVF_DIFFUSE) {
        elems.push_back({ "COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
        macros.push_back({ "FVF_DIFFUSE", "1" });
    }
    if (normFvf & D3DFVF_SPECULAR) {
        elems.push_back({ "COLOR", 1, DXGI_FORMAT_B8G8R8A8_UNORM, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
        macros.push_back({ "FVF_SPECULAR", "1" });
    }

    const uint32_t rawTexCount = (normFvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
    const uint32_t vsTexCount = std::min<uint32_t>(rawTexCount, 4u);
    macros.push_back({ "FVF_TEXCOUNT", GetSmallIntStr(vsTexCount) });

    static const char* kTexTypeNames[4] = { "FVF_TEX0_TYPE", "FVF_TEX1_TYPE", "FVF_TEX2_TYPE", "FVF_TEX3_TYPE" };
    static const char* kTexSizeNames[4] = { "FVF_TEX0_SIZE", "FVF_TEX1_SIZE", "FVF_TEX2_SIZE", "FVF_TEX3_SIZE" };

    for (uint32_t t = 0; t < vsTexCount; ++t) {
        uint32_t cnt = GetTexCoordComponentCount(normFvf, t);
        elems.push_back({ "TEXCOORD", t, GetTexCoordFormat(cnt), 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 });
        macros.push_back({ kTexTypeNames[t], GetTexCoordTypeStr(cnt) });
        macros.push_back({ kTexSizeNames[t], GetSmallIntStr(cnt) });
    }

    macros.push_back({ nullptr, nullptr });

    char tag[64]{};
    snprintf(tag, sizeof(tag), "vs_fvf_%08X", normFvf);

    ID3DBlob* vsBlob = nullptr;
    if (!CompileOrLoadShader(tag, "vs_main", "vs_5_0", macros.data(), &vsBlob)) {
        return nullptr;
    }

    FvfShaderBundle bundle{};
    bundle.fvfStride = CalcFvfStride(normFvf);

    HRESULT hr = m_dev->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &bundle.vs);
    if (SUCCEEDED(hr) && bundle.vs) {
        hr = m_dev->CreateInputLayout(elems.data(), static_cast<UINT>(elems.size()),
            vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &bundle.layout);
    }
    vsBlob->Release();

    if (FAILED(hr) || !bundle.vs || !bundle.layout) {
        Logger::Log("ERROR: Failed to create VS/InputLayout for FVF=0x%08X hr=0x%08X",
            normFvf, static_cast<uint32_t>(hr));
        if (bundle.vs) bundle.vs->Release();
        if (bundle.layout) bundle.layout->Release();
        return nullptr;
    }

    Logger::LogVerbose("Compiled FVF VS 0x%08X (stride=%u, elems=%zu)", normFvf, bundle.fvfStride, elems.size());
    auto res = m_fvfCache.emplace(normFvf, bundle);
    return &res.first->second;
}

} // namespace vcdx11
