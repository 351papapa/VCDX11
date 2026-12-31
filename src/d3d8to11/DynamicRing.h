#pragma once
// DynamicRing.h - Preallocated dynamic VB/IB ring buffers + TriFan->TriList index expansion

#include <d3d11.h>
#include <cstdint>

namespace vcdx11 {

class DynamicRing {
public:
    DynamicRing() = default;
    ~DynamicRing();

    bool Init(ID3D11Device* dev, uint32_t vbBytes = 4 * 1024 * 1024, uint32_t ibBytes = 2 * 1024 * 1024);
    void Shutdown();

    // Allocate & upload vertex bytes into ring VB. Returns byte offset in outOffset.
    ID3D11Buffer* UploadVertices(ID3D11DeviceContext* ctx, const void* data, uint32_t bytes, uint32_t& outOffset);

    // Allocate & upload index bytes into ring IB. Returns byte offset in outOffset.
    ID3D11Buffer* UploadIndices(ID3D11DeviceContext* ctx, const void* data, uint32_t bytes, uint32_t& outOffset);

    // Static preallocated immutable TriFan -> TriList index buffer (uint32_t) for non-indexed TRIANGLEFAN
    // Covers up to maxFanTris triangles in zero-copy DrawIndexed(primCount * 3, 0, StartVertex).
    ID3D11Buffer* GetStaticFanIB(ID3D11Device* dev, uint32_t primCount);

    // Expand indexed TRIANGLEFAN (16-bit or 32-bit indices) into 32-bit TriList indices in the ring IB
    ID3D11Buffer* UploadIndexedFan(ID3D11DeviceContext* ctx, const void* srcIndices, bool is32Bit,
                                   uint32_t primCount, uint32_t& outFirstIndex);

private:
    bool EnsureVB(ID3D11Device* dev, uint32_t minBytes);
    bool EnsureIB(ID3D11Device* dev, uint32_t minBytes);

    ID3D11Device* m_dev = nullptr;
    ID3D11Buffer* m_vb = nullptr;
    uint32_t      m_vbSize = 0;
    uint32_t      m_vbOffset = 0;

    ID3D11Buffer* m_ib = nullptr;
    uint32_t      m_ibSize = 0;
    uint32_t      m_ibOffset = 0;

    ID3D11Buffer* m_staticFanIB = nullptr;
    uint32_t      m_staticFanMaxTris = 0;
};

} // namespace vcdx11
