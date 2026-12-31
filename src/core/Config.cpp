#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "Config.h"
#include "Logger.h"

#include <algorithm>
#include <string>

namespace vcdx11 {

Config g_cfg{};

namespace {

bool ReadBool(const char* sec, const char* key, bool defVal, const char* ini) {
    return GetPrivateProfileIntA(sec, key, defVal ? 1 : 0, ini) != 0;
}

uint32_t ReadUint(const char* sec, const char* key, uint32_t defVal, const char* ini) {
    return static_cast<uint32_t>(GetPrivateProfileIntA(sec, key, static_cast<int>(defVal), ini));
}

} // namespace

void LoadConfig(const std::string& baseDir) {
    g_cfg = Config{};
    g_cfg.baseDir  = baseDir;
    g_cfg.cacheDir = baseDir + "vcdx11_cache\\";

    std::string iniPath = baseDir + "VCDX11.ini";
    const char* ini = iniPath.c_str();

    g_cfg.borderlessFullscreen  = ReadBool("DX11", "BorderlessFullscreen", true, ini);
    g_cfg.vsync                 = ReadBool("DX11", "VSync", false, ini);
    g_cfg.maxAnisotropy         = std::clamp(ReadUint("DX11", "MaxAnisotropy", 16, ini), 1u, 16u);
    g_cfg.enableShaderDiskCache = ReadBool("DX11", "EnableShaderDiskCache", true, ini);
    g_cfg.verboseLog            = ReadBool("DX11", "VerboseLog", false, ini);
    g_cfg.forceWireframe        = ReadBool("DX11", "ForceWireframe", false, ini);
    g_cfg.telemetryIntervalSec  = ReadUint("DX11", "TelemetryIntervalSec", 10, ini);

    if (g_cfg.enableShaderDiskCache) {
        CreateDirectoryA(g_cfg.cacheDir.c_str(), nullptr);
    }

    Logger::SetVerbose(g_cfg.verboseLog);
    Logger::Log("Config loaded (%s): Borderless=%d VSync=%d MaxAniso=%u ShaderCache=%d Wireframe=%d Telemetry=%us",
        iniPath.c_str(),
        g_cfg.borderlessFullscreen ? 1 : 0,
        g_cfg.vsync ? 1 : 0,
        g_cfg.maxAnisotropy,
        g_cfg.enableShaderDiskCache ? 1 : 0,
        g_cfg.forceWireframe ? 1 : 0,
        g_cfg.telemetryIntervalSec);
}

void ReloadConfig() {
    LoadConfig(g_cfg.baseDir);
}

} // namespace vcdx11
