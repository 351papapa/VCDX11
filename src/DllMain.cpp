#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "core/Config.h"
#include "core/Logger.h"
#include "d3d8to11/D3D11Device8.h"
#include "d3d8to11/Direct3D8.h"

#include <string>

namespace {

HMODULE g_selfModule = nullptr;
bool    g_initialized = false;

std::string GetModuleDir(HMODULE mod) {
    char path[MAX_PATH]{};
    DWORD len = GetModuleFileNameA(mod, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return "";
    std::string s(path, len);
    size_t slash = s.find_last_of("\\/");
    return (slash != std::string::npos) ? s.substr(0, slash + 1) : "";
}

void EnsureBootInit() {
    if (g_initialized) return;
    g_initialized = true;
    std::string dir = GetModuleDir(g_selfModule);
    vcdx11::Logger::Init(dir);
    vcdx11::Logger::Log("=== VCDX11 (Pure Direct3D 8 to Direct3D 11 SM 5.0 FFP Wrapper) ===");
    vcdx11::LoadConfig(dir);
    vcdx11::Logger::LogProcessMemoryDiagnostics();
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_selfModule = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        vcdx11::Logger::Log("VCDX11 shutting down.");
        vcdx11::Logger::Shutdown();
    }
    return TRUE;
}

extern "C" {

IDirect3D8* WINAPI Direct3DCreate8(UINT SDKVersion) {
    EnsureBootInit();
    vcdx11::Logger::Log("Direct3DCreate8(SDKVersion=%u)", SDKVersion);

    auto* d3d = new vcdx11::Direct3D8_11();
    if (!d3d->Initialize()) {
        d3d->Release();
        return nullptr;
    }
    return d3d;
}

HRESULT WINAPI ValidatePixelShader(const DWORD*, const D3DCAPS8*, BOOL, char**) { return S_OK; }
HRESULT WINAPI ValidateVertexShader(const DWORD*, const DWORD*, const D3DCAPS8*, BOOL, char**) { return S_OK; }
void    WINAPI DebugSetMute() {}

int   WINAPI D3DPERF_BeginEvent(D3DCOLOR, LPCWSTR) { return 0; }
int   WINAPI D3DPERF_EndEvent() { return 0; }
DWORD WINAPI D3DPERF_GetStatus() { return 0; }
BOOL  WINAPI D3DPERF_QueryRepeatFrame() { return FALSE; }
void  WINAPI D3DPERF_SetMarker(D3DCOLOR, LPCWSTR) {}
void  WINAPI D3DPERF_SetOptions(DWORD) {}
void  WINAPI D3DPERF_SetRegion(D3DCOLOR, LPCWSTR) {}

} // extern "C"
