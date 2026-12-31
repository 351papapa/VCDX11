#pragma once
// Config.h - Configuration for VCDX11 (Pure Direct3D 8 to Direct3D 11 wrapper)

#include <cstdint>
#include <string>

namespace vcdx11 {

struct Config {
    std::string baseDir;
    std::string cacheDir;

    // [DX11]
    bool     borderlessFullscreen  = true;
    bool     vsync                 = false;
    uint32_t maxAnisotropy         = 16;
    bool     enableShaderDiskCache = true;
    bool     verboseLog            = false;
    bool     forceWireframe        = false;
    uint32_t telemetryIntervalSec  = 10;
};

extern Config g_cfg;

void LoadConfig(const std::string& baseDir);
void ReloadConfig();

} // namespace vcdx11
