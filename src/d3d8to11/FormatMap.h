#pragma once
// FormatMap.h - D3D8 D3DFORMAT <-> DXGI_FORMAT mapping, mip layout, and CPU pixel conversion

#include "D3D8Interfaces.h"
#include <d3d11.h>
#include <cstdint>
#include <vector>

namespace vcdx11 {

struct FormatInfo {
    D3DFORMAT   d3dFormat = D3DFMT_UNKNOWN;
    DXGI_FORMAT dxgiFormat = DXGI_FORMAT_UNKNOWN;
    uint32_t    srcBytesPerPixelOrBlock = 0; // bytes per pixel (uncompressed) or per 4x4 block (BCn)
    uint32_t    gpuBytesPerPixelOrBlock = 0;
    bool        isCompressed = false;
    bool        isPalettized = false;
    bool        needsCpuConversion = false;  // true if CPU format converts to/from BGRA8 on upload/readback
};

struct MipDimensions {
    uint32_t width = 1;
    uint32_t height = 1;
    uint32_t numRows = 1;      // pixel rows or block rows
    uint32_t srcRowPitch = 0;
    uint32_t srcTotalBytes = 0;
    uint32_t gpuRowPitch = 0;
    uint32_t gpuTotalBytes = 0;
};

FormatInfo    GetFormatInfo(D3DFORMAT fmt);
bool          IsSupportedTextureFormat(D3DFORMAT fmt);
bool          IsSupportedDepthFormat(D3DFORMAT fmt);
uint32_t      CalcFullMipCount(uint32_t w, uint32_t h);
MipDimensions CalcMipDimensions(uint32_t baseW, uint32_t baseH, D3DFORMAT fmt, uint32_t level);

// Convert D3D8 source pixel rows to BGRA8 (DXGI_FORMAT_B8G8R8A8_UNORM) for GPU upload
void ConvertToBGRA8(D3DFORMAT srcFmt, const uint8_t* src, uint32_t srcPitch,
                    uint8_t* dst, uint32_t dstPitch, uint32_t width, uint32_t height);

// Convert BGRA8 GPU readback rows back into D3D8 format for re-LockRect
void ConvertFromBGRA8(D3DFORMAT dstFmt, const uint8_t* src, uint32_t srcPitch,
                      uint8_t* dst, uint32_t dstPitch, uint32_t width, uint32_t height);

} // namespace vcdx11
