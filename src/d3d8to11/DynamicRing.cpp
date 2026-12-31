#include "DynamicRing.h"
#include "../core/Logger.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace vcdx11 {

DynamicRing::~DynamicRing() {
    Shutdown();
}

bool DynamicRing::Init(ID3D11Device* dev, uint32_t vbBytes, uint32_t ibBytes) {
    m_dev = dev;
    if (!EnsureVB(dev, vbBytes)) return false;
    if (!EnsureIB(dev, ibBytes)) return false;
    if (!GetStaticFanIB(dev, 8192)) return false;
    return true;
}

void DynamicRing::Shutdown() {
    if (m_vb) { m_vb->Release(); m_vb = nullptr; }
    if (m_ib) { m_ib->Release(); m_ib = nullptr; }
    if (m_staticFanIB) { m_staticFanIB->Release(); m_staticFanIB = nullptr; }
    m_vbSize = m_vbOffset = 0;
    m_ibSize = m_ibOffset = 0;
    m_staticFanMaxTris = 0;
    m_dev = nullptr;
}

bool DynamicRing::EnsureVB(ID3D11Device* dev, uint32_t minBytes) {
    if (m_vb && m_vbSize >= minBytes) return true;
    if (m_vb) { m_vb->Release(); m_vb = nullptr; }

    uint32_t cap = std::max<uint32_t>(m_vbSize ? m_vbSize : (4u * 1024u * 1024u), minBytes);
    cap = (cap + 65535u) & ~65535u;

    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = cap;
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    if (FAILED(dev->CreateBuffer(&desc, nullptr, &m_vb))) {
        Logger::Log("ERROR: DynamicRing failed to create VB (%u bytes)", cap);
        m_vbSize = 0;
        return false;
    }
    m_vbSize = cap;
    m_vbOffset = 0;
    return true;
}

bool DynamicRing::EnsureIB(ID3D11Device* dev, uint32_t minBytes) {
    if (m_ib && m_ibSize >= minBytes) return true;
    if (m_ib) { m_ib->Release(); m_ib = nullptr; }

    uint32_t cap = std::max<uint32_t>(m_ibSize ? m_ibSize : (2u * 1024u * 1024u), minBytes);
    cap = (cap + 65535u) & ~65535u;

    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = cap;
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    if (FAILED(dev->CreateBuffer(&desc, nullptr, &m_ib))) {
        Logger::Log("ERROR: DynamicRing failed to create IB (%u bytes)", cap);
        m_ibSize = 0;
        return false;
    }
    m_ibSize = cap;
    m_ibOffset = 0;
    return true;
}

ID3D11Buffer* DynamicRing::UploadVertices(ID3D11DeviceContext* ctx, const void* data, uint32_t bytes, uint32_t& outOffset) {
    if (!m_dev || !ctx || !data || bytes == 0) return nullptr;
    const uint32_t aligned = (bytes + 15u) & ~15u;
    if (aligned > m_vbSize) {
        if (!EnsureVB(m_dev, aligned * 2u)) return nullptr;
    }

    D3D11_MAP mapType = D3D11_MAP_WRITE_NO_OVERWRITE;
    if (m_vbOffset + aligned > m_vbSize || m_vbOffset == 0) {
        m_vbOffset = 0;
        mapType = D3D11_MAP_WRITE_DISCARD;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(ctx->Map(m_vb, 0, mapType, 0, &mapped))) return nullptr;
    std::memcpy(static_cast<uint8_t*>(mapped.pData) + m_vbOffset, data, bytes);
    ctx->Unmap(m_vb, 0);

    outOffset = m_vbOffset;
    m_vbOffset += aligned;
    return m_vb;
}

ID3D11Buffer* DynamicRing::UploadIndices(ID3D11DeviceContext* ctx, const void* data, uint32_t bytes, uint32_t& outOffset) {
    if (!m_dev || !ctx || !data || bytes == 0) return nullptr;
    const uint32_t aligned = (bytes + 15u) & ~15u;
    if (aligned > m_ibSize) {
        if (!EnsureIB(m_dev, aligned * 2u)) return nullptr;
    }

    D3D11_MAP mapType = D3D11_MAP_WRITE_NO_OVERWRITE;
    if (m_ibOffset + aligned > m_ibSize || m_ibOffset == 0) {
        m_ibOffset = 0;
        mapType = D3D11_MAP_WRITE_DISCARD;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(ctx->Map(m_ib, 0, mapType, 0, &mapped))) return nullptr;
    std::memcpy(static_cast<uint8_t*>(mapped.pData) + m_ibOffset, data, bytes);
    ctx->Unmap(m_ib, 0);

    outOffset = m_ibOffset;
    m_ibOffset += aligned;
    return m_ib;
}

ID3D11Buffer* DynamicRing::GetStaticFanIB(ID3D11Device* dev, uint32_t primCount) {
    if (m_staticFanIB && m_staticFanMaxTris >= primCount) return m_staticFanIB;
    if (m_staticFanIB) { m_staticFanIB->Release(); m_staticFanIB = nullptr; }

    uint32_t maxTris = std::max<uint32_t>(primCount, 8192u);
    std::vector<uint32_t> indices(static_cast<size_t>(maxTris) * 3u);
    for (uint32_t i = 0; i < maxTris; ++i) {
        indices[i * 3u + 0u] = 0u;
        indices[i * 3u + 1u] = i + 1u;
        indices[i * 3u + 2u] = i + 2u;
    }

    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = static_cast<UINT>(indices.size() * sizeof(uint32_t));
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA initData{};
    initData.pSysMem = indices.data();

    if (FAILED(dev->CreateBuffer(&desc, &initData, &m_staticFanIB))) {
        m_staticFanMaxTris = 0;
        return nullptr;
    }
    m_staticFanMaxTris = maxTris;
    return m_staticFanIB;
}

ID3D11Buffer* DynamicRing::UploadIndexedFan(ID3D11DeviceContext* ctx, const void* srcIndices, bool is32Bit,
                                            uint32_t primCount, uint32_t& outFirstIndex) {
    if (!m_dev || !ctx || !srcIndices || primCount == 0) return nullptr;
    const uint32_t outIdxCount = primCount * 3u;
    const uint32_t bytes = outIdxCount * sizeof(uint32_t);
    const uint32_t aligned = (bytes + 15u) & ~15u;
    if (aligned > m_ibSize) {
        if (!EnsureIB(m_dev, aligned * 2u)) return nullptr;
    }

    // Align offset to 4 bytes (already 16-byte aligned)
    D3D11_MAP mapType = D3D11_MAP_WRITE_NO_OVERWRITE;
    if (m_ibOffset + aligned > m_ibSize || m_ibOffset == 0) {
        m_ibOffset = 0;
        mapType = D3D11_MAP_WRITE_DISCARD;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(ctx->Map(m_ib, 0, mapType, 0, &mapped))) return nullptr;
    auto* dst = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(mapped.pData) + m_ibOffset);

    if (is32Bit) {
        const auto* src = static_cast<const uint32_t*>(srcIndices);
        const uint32_t v0 = src[0];
        for (uint32_t i = 0; i < primCount; ++i) {
            dst[i * 3u + 0u] = v0;
            dst[i * 3u + 1u] = src[i + 1u];
            dst[i * 3u + 2u] = src[i + 2u];
        }
    } else {
        const auto* src = static_cast<const uint16_t*>(srcIndices);
        const uint32_t v0 = src[0];
        for (uint32_t i = 0; i < primCount; ++i) {
            dst[i * 3u + 0u] = v0;
            dst[i * 3u + 1u] = src[i + 1u];
            dst[i * 3u + 2u] = src[i + 2u];
        }
    }

    ctx->Unmap(m_ib, 0);

    outFirstIndex = m_ibOffset / sizeof(uint32_t);
    m_ibOffset += aligned;
    return m_ib;
}

} // namespace vcdx11
