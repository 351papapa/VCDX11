#include "FormatMap.h"
#include <algorithm>
#include <cstring>

namespace vcdx11 {

FormatInfo GetFormatInfo(D3DFORMAT fmt) {
    FormatInfo fi{};
    fi.d3dFormat = fmt;

    switch (static_cast<uint32_t>(fmt)) {
        case D3DFMT_A8R8G8B8:
            fi.dxgiFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
            fi.srcBytesPerPixelOrBlock = 4;
            fi.gpuBytesPerPixelOrBlock = 4;
            break;
        case D3DFMT_X8R8G8B8:
            fi.dxgiFormat = DXGI_FORMAT_B8G8R8X8_UNORM;
            fi.srcBytesPerPixelOrBlock = 4;
            fi.gpuBytesPerPixelOrBlock = 4;
            break;
        case D3DFMT_A8B8G8R8:
            fi.dxgiFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
            fi.srcBytesPerPixelOrBlock = 4;
            fi.gpuBytesPerPixelOrBlock = 4;
            break;
        case D3DFMT_X8B8G8R8:
            fi.dxgiFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
            fi.srcBytesPerPixelOrBlock = 4;
            fi.gpuBytesPerPixelOrBlock = 4;
            fi.needsCpuConversion = true;
            break;
        case D3DFMT_R8G8B8:
            fi.dxgiFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
            fi.srcBytesPerPixelOrBlock = 3;
            fi.gpuBytesPerPixelOrBlock = 4;
            fi.needsCpuConversion = true;
            break;
        case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5:
        case D3DFMT_A4R4G4B4:
        case D3DFMT_X4R4G4B4:
        case D3DFMT_A8L8:
            // Universal BGRA8 conversion avoids optional D3D11 16-bit format gaps across GPUs
            fi.dxgiFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
            fi.srcBytesPerPixelOrBlock = 2;
            fi.gpuBytesPerPixelOrBlock = 4;
            fi.needsCpuConversion = true;
            break;
        case D3DFMT_A8:
        case D3DFMT_L8:
            fi.dxgiFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
            fi.srcBytesPerPixelOrBlock = 1;
            fi.gpuBytesPerPixelOrBlock = 4;
            fi.needsCpuConversion = true;
            break;
        case D3DFMT_P8:
            // Stored natively as R8_UNORM palette indices; resolved with bilinear lookup in PS
            fi.dxgiFormat = DXGI_FORMAT_R8_UNORM;
            fi.srcBytesPerPixelOrBlock = 1;
            fi.gpuBytesPerPixelOrBlock = 1;
            fi.isPalettized = true;
            break;
        case D3DFMT_DXT1:
            fi.dxgiFormat = DXGI_FORMAT_BC1_UNORM;
            fi.srcBytesPerPixelOrBlock = 8;
            fi.gpuBytesPerPixelOrBlock = 8;
            fi.isCompressed = true;
            break;
        case D3DFMT_DXT2:
        case D3DFMT_DXT3:
            fi.dxgiFormat = DXGI_FORMAT_BC2_UNORM;
            fi.srcBytesPerPixelOrBlock = 16;
            fi.gpuBytesPerPixelOrBlock = 16;
            fi.isCompressed = true;
            break;
        case D3DFMT_DXT4:
        case D3DFMT_DXT5:
            fi.dxgiFormat = DXGI_FORMAT_BC3_UNORM;
            fi.srcBytesPerPixelOrBlock = 16;
            fi.gpuBytesPerPixelOrBlock = 16;
            fi.isCompressed = true;
            break;
        case D3DFMT_D32:
        case D3DFMT_D24S8:
        case D3DFMT_D24X8:
        case D3DFMT_D24X4S4:
            fi.dxgiFormat = DXGI_FORMAT_D32_FLOAT;
            fi.srcBytesPerPixelOrBlock = 4;
            fi.gpuBytesPerPixelOrBlock = 4;
            break;
        case D3DFMT_D16:
        case D3DFMT_D16_LOCKABLE:
        case D3DFMT_D15S1:
            fi.dxgiFormat = DXGI_FORMAT_D32_FLOAT;
            fi.srcBytesPerPixelOrBlock = 2;
            fi.gpuBytesPerPixelOrBlock = 4;
            break;
        default:
            fi.dxgiFormat = DXGI_FORMAT_UNKNOWN;
            break;
    }

    return fi;
}

bool IsSupportedTextureFormat(D3DFORMAT fmt) {
    switch (static_cast<uint32_t>(fmt)) {
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8:
        case D3DFMT_A8B8G8R8:
        case D3DFMT_X8B8G8R8:
        case D3DFMT_R8G8B8:
        case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5:
        case D3DFMT_A4R4G4B4:
        case D3DFMT_X4R4G4B4:
        case D3DFMT_P8:
        case D3DFMT_A8:
        case D3DFMT_L8:
        case D3DFMT_A8L8:
        case D3DFMT_DXT1:
        case D3DFMT_DXT2:
        case D3DFMT_DXT3:
        case D3DFMT_DXT4:
        case D3DFMT_DXT5:
            return true;
        default:
            return false;
    }
}

bool IsSupportedDepthFormat(D3DFORMAT fmt) {
    switch (static_cast<uint32_t>(fmt)) {
        case D3DFMT_D32:
        case D3DFMT_D24S8:
        case D3DFMT_D24X8:
        case D3DFMT_D24X4S4:
        case D3DFMT_D16:
        case D3DFMT_D16_LOCKABLE:
        case D3DFMT_D15S1:
            return true;
        default:
            return false;
    }
}

uint32_t CalcFullMipCount(uint32_t w, uint32_t h) {
    uint32_t m = std::max(w, h);
    uint32_t levels = 1;
    while (m > 1) {
        m >>= 1;
        ++levels;
    }
    return levels;
}

MipDimensions CalcMipDimensions(uint32_t baseW, uint32_t baseH, D3DFORMAT fmt, uint32_t level) {
    FormatInfo fi = GetFormatInfo(fmt);
    MipDimensions md{};
    md.width  = std::max<uint32_t>(1u, baseW >> level);
    md.height = std::max<uint32_t>(1u, baseH >> level);

    if (fi.isCompressed) {
        const uint32_t bx = std::max<uint32_t>(1u, (md.width + 3u) >> 2);
        const uint32_t by = std::max<uint32_t>(1u, (md.height + 3u) >> 2);
        md.numRows       = by;
        md.srcRowPitch   = bx * fi.srcBytesPerPixelOrBlock;
        md.srcTotalBytes = md.srcRowPitch * by;
        md.gpuRowPitch   = bx * fi.gpuBytesPerPixelOrBlock;
        md.gpuTotalBytes = md.gpuRowPitch * by;
    } else {
        md.numRows       = md.height;
        md.srcRowPitch   = md.width * fi.srcBytesPerPixelOrBlock;
        md.srcTotalBytes = md.srcRowPitch * md.height;
        md.gpuRowPitch   = md.width * fi.gpuBytesPerPixelOrBlock;
        md.gpuTotalBytes = md.gpuRowPitch * md.height;
    }
    return md;
}

void ConvertToBGRA8(D3DFORMAT srcFmt, const uint8_t* src, uint32_t srcPitch,
                    uint8_t* dst, uint32_t dstPitch, uint32_t width, uint32_t height) {
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* sRow = src + static_cast<size_t>(y) * srcPitch;
        uint8_t* dRow = dst + static_cast<size_t>(y) * dstPitch;

        switch (static_cast<uint32_t>(srcFmt)) {
            case D3DFMT_R5G6B5: {
                const auto* s16 = reinterpret_cast<const uint16_t*>(sRow);
                for (uint32_t x = 0; x < width; ++x) {
                    uint16_t p = s16[x];
                    uint8_t r = static_cast<uint8_t>(((p >> 11) & 0x1F) * 255 / 31);
                    uint8_t g = static_cast<uint8_t>(((p >>  5) & 0x3F) * 255 / 63);
                    uint8_t b = static_cast<uint8_t>(( p        & 0x1F) * 255 / 31);
                    dRow[x * 4 + 0] = b;
                    dRow[x * 4 + 1] = g;
                    dRow[x * 4 + 2] = r;
                    dRow[x * 4 + 3] = 255;
                }
                break;
            }
            case D3DFMT_X1R5G5B5:
            case D3DFMT_A1R5G5B5: {
                const bool hasA = (srcFmt == D3DFMT_A1R5G5B5);
                const auto* s16 = reinterpret_cast<const uint16_t*>(sRow);
                for (uint32_t x = 0; x < width; ++x) {
                    uint16_t p = s16[x];
                    uint8_t a = hasA ? ((p & 0x8000) ? 255 : 0) : 255;
                    uint8_t r = static_cast<uint8_t>(((p >> 10) & 0x1F) * 255 / 31);
                    uint8_t g = static_cast<uint8_t>(((p >>  5) & 0x1F) * 255 / 31);
                    uint8_t b = static_cast<uint8_t>(( p        & 0x1F) * 255 / 31);
                    dRow[x * 4 + 0] = b;
                    dRow[x * 4 + 1] = g;
                    dRow[x * 4 + 2] = r;
                    dRow[x * 4 + 3] = a;
                }
                break;
            }
            case D3DFMT_A4R4G4B4:
            case D3DFMT_X4R4G4B4: {
                const bool hasA = (srcFmt == D3DFMT_A4R4G4B4);
                const auto* s16 = reinterpret_cast<const uint16_t*>(sRow);
                for (uint32_t x = 0; x < width; ++x) {
                    uint16_t p = s16[x];
                    uint8_t a = hasA ? static_cast<uint8_t>(((p >> 12) & 0xF) * 17) : 255;
                    uint8_t r = static_cast<uint8_t>(((p >>  8) & 0xF) * 17);
                    uint8_t g = static_cast<uint8_t>(((p >>  4) & 0xF) * 17);
                    uint8_t b = static_cast<uint8_t>(( p        & 0xF) * 17);
                    dRow[x * 4 + 0] = b;
                    dRow[x * 4 + 1] = g;
                    dRow[x * 4 + 2] = r;
                    dRow[x * 4 + 3] = a;
                }
                break;
            }
            case D3DFMT_R8G8B8: {
                for (uint32_t x = 0; x < width; ++x) {
                    dRow[x * 4 + 0] = sRow[x * 3 + 0];
                    dRow[x * 4 + 1] = sRow[x * 3 + 1];
                    dRow[x * 4 + 2] = sRow[x * 3 + 2];
                    dRow[x * 4 + 3] = 255;
                }
                break;
            }
            case D3DFMT_X8B8G8R8: {
                for (uint32_t x = 0; x < width; ++x) {
                    dRow[x * 4 + 0] = sRow[x * 4 + 2];
                    dRow[x * 4 + 1] = sRow[x * 4 + 1];
                    dRow[x * 4 + 2] = sRow[x * 4 + 0];
                    dRow[x * 4 + 3] = 255;
                }
                break;
            }
            case D3DFMT_A8: {
                for (uint32_t x = 0; x < width; ++x) {
                    dRow[x * 4 + 0] = 255;
                    dRow[x * 4 + 1] = 255;
                    dRow[x * 4 + 2] = 255;
                    dRow[x * 4 + 3] = sRow[x];
                }
                break;
            }
            case D3DFMT_L8: {
                for (uint32_t x = 0; x < width; ++x) {
                    uint8_t l = sRow[x];
                    dRow[x * 4 + 0] = l;
                    dRow[x * 4 + 1] = l;
                    dRow[x * 4 + 2] = l;
                    dRow[x * 4 + 3] = 255;
                }
                break;
            }
            case D3DFMT_A8L8: {
                for (uint32_t x = 0; x < width; ++x) {
                    uint8_t l = sRow[x * 2 + 0];
                    uint8_t a = sRow[x * 2 + 1];
                    dRow[x * 4 + 0] = l;
                    dRow[x * 4 + 1] = l;
                    dRow[x * 4 + 2] = l;
                    dRow[x * 4 + 3] = a;
                }
                break;
            }
            default:
                std::memcpy(dRow, sRow, std::min(srcPitch, dstPitch));
                break;
        }
    }
}

void ConvertFromBGRA8(D3DFORMAT dstFmt, const uint8_t* src, uint32_t srcPitch,
                      uint8_t* dst, uint32_t dstPitch, uint32_t width, uint32_t height) {
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* sRow = src + static_cast<size_t>(y) * srcPitch;
        uint8_t* dRow = dst + static_cast<size_t>(y) * dstPitch;

        switch (static_cast<uint32_t>(dstFmt)) {
            case D3DFMT_R5G6B5: {
                auto* d16 = reinterpret_cast<uint16_t*>(dRow);
                for (uint32_t x = 0; x < width; ++x) {
                    uint16_t b = sRow[x * 4 + 0] >> 3;
                    uint16_t g = sRow[x * 4 + 1] >> 2;
                    uint16_t r = sRow[x * 4 + 2] >> 3;
                    d16[x] = static_cast<uint16_t>((r << 11) | (g << 5) | b);
                }
                break;
            }
            case D3DFMT_X1R5G5B5:
            case D3DFMT_A1R5G5B5: {
                auto* d16 = reinterpret_cast<uint16_t*>(dRow);
                for (uint32_t x = 0; x < width; ++x) {
                    uint16_t b = sRow[x * 4 + 0] >> 3;
                    uint16_t g = sRow[x * 4 + 1] >> 3;
                    uint16_t r = sRow[x * 4 + 2] >> 3;
                    uint16_t a = (sRow[x * 4 + 3] >= 128) ? 1 : 0;
                    d16[x] = static_cast<uint16_t>((a << 15) | (r << 10) | (g << 5) | b);
                }
                break;
            }
            case D3DFMT_A4R4G4B4:
            case D3DFMT_X4R4G4B4: {
                auto* d16 = reinterpret_cast<uint16_t*>(dRow);
                for (uint32_t x = 0; x < width; ++x) {
                    uint16_t b = sRow[x * 4 + 0] >> 4;
                    uint16_t g = sRow[x * 4 + 1] >> 4;
                    uint16_t r = sRow[x * 4 + 2] >> 4;
                    uint16_t a = sRow[x * 4 + 3] >> 4;
                    d16[x] = static_cast<uint16_t>((a << 12) | (r << 8) | (g << 4) | b);
                }
                break;
            }
            case D3DFMT_R8G8B8: {
                for (uint32_t x = 0; x < width; ++x) {
                    dRow[x * 3 + 0] = sRow[x * 4 + 0];
                    dRow[x * 3 + 1] = sRow[x * 4 + 1];
                    dRow[x * 3 + 2] = sRow[x * 4 + 2];
                }
                break;
            }
            case D3DFMT_X8B8G8R8: {
                for (uint32_t x = 0; x < width; ++x) {
                    dRow[x * 4 + 0] = sRow[x * 4 + 2];
                    dRow[x * 4 + 1] = sRow[x * 4 + 1];
                    dRow[x * 4 + 2] = sRow[x * 4 + 0];
                    dRow[x * 4 + 3] = 255;
                }
                break;
            }
            case D3DFMT_A8: {
                for (uint32_t x = 0; x < width; ++x) dRow[x] = sRow[x * 4 + 3];
                break;
            }
            case D3DFMT_L8: {
                for (uint32_t x = 0; x < width; ++x) dRow[x] = sRow[x * 4 + 2];
                break;
            }
            case D3DFMT_A8L8: {
                for (uint32_t x = 0; x < width; ++x) {
                    dRow[x * 2 + 0] = sRow[x * 4 + 2];
                    dRow[x * 2 + 1] = sRow[x * 4 + 3];
                }
                break;
            }
            default:
                std::memcpy(dRow, sRow, std::min(srcPitch, dstPitch));
                break;
        }
    }
}

} // namespace vcdx11
