#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>

#include "Logger.h"

#include <cstdarg>
#include <cstdio>

namespace vcdx11 {

namespace {
CRITICAL_SECTION g_logCs{};
bool             g_logCsInit = false;
FILE*            g_logFile = nullptr;
LARGE_INTEGER    g_qpcFreq{};
LARGE_INTEGER    g_qpcStart{};
bool             g_verbose = false;

double ElapsedSec() {
    if (g_qpcFreq.QuadPart == 0) return 0.0;
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart - g_qpcStart.QuadPart) / static_cast<double>(g_qpcFreq.QuadPart);
}

void WriteLineLocked(const char* fmt, va_list ap) {
    if (!g_logFile) return;
    char msg[2048];
    vsnprintf(msg, sizeof(msg), fmt, ap);
    fprintf(g_logFile, "[%7.3fs][VCDX11] %s\n", ElapsedSec(), msg);
    fflush(g_logFile);
}
} // namespace

void Logger::Init(const std::string& baseDir) {
    if (!g_logCsInit) {
        InitializeCriticalSection(&g_logCs);
        g_logCsInit = true;
    }
    EnterCriticalSection(&g_logCs);
    if (!g_logFile) {
        QueryPerformanceFrequency(&g_qpcFreq);
        QueryPerformanceCounter(&g_qpcStart);
        std::string path = baseDir + "VCDX11.log";
        g_logFile = fopen(path.c_str(), "w");
    }
    LeaveCriticalSection(&g_logCs);
}

void Logger::Shutdown() {
    if (!g_logCsInit) return;
    EnterCriticalSection(&g_logCs);
    if (g_logFile) {
        fflush(g_logFile);
        fclose(g_logFile);
        g_logFile = nullptr;
    }
    LeaveCriticalSection(&g_logCs);
}

void Logger::SetVerbose(bool enabled) {
    g_verbose = enabled;
}

void Logger::Log(const char* fmt, ...) {
    if (!g_logCsInit) return;
    EnterCriticalSection(&g_logCs);
    va_list ap;
    va_start(ap, fmt);
    WriteLineLocked(fmt, ap);
    va_end(ap);
    LeaveCriticalSection(&g_logCs);
}

void Logger::LogVerbose(const char* fmt, ...) {
    if (!g_verbose || !g_logCsInit) return;
    EnterCriticalSection(&g_logCs);
    va_list ap;
    va_start(ap, fmt);
    WriteLineLocked(fmt, ap);
    va_end(ap);
    LeaveCriticalSection(&g_logCs);
}

void Logger::LogProcessMemoryDiagnostics() {
    HMODULE exeMod = GetModuleHandleA(nullptr);
    bool laa = false;
    if (exeMod) {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(exeMod);
        if (dos->e_magic == IMAGE_DOS_SIGNATURE) {
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
                reinterpret_cast<const uint8_t*>(exeMod) + dos->e_lfanew);
            if (nt->Signature == IMAGE_NT_SIGNATURE) {
                laa = (nt->FileHeader.Characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) != 0;
            }
        }
    }

    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    GlobalMemoryStatusEx(&ms);

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc));

    const double vaTotalMB = static_cast<double>(ms.ullTotalVirtual) / (1024.0 * 1024.0);
    const double vaUsedMB  = static_cast<double>(ms.ullTotalVirtual - ms.ullAvailVirtual) / (1024.0 * 1024.0);
    const double vaFreeMB  = static_cast<double>(ms.ullAvailVirtual) / (1024.0 * 1024.0);
    const double wsMB      = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);

    Log("Process VA: LAA=%d | Used=%.1f MB / %.1f MB (Free=%.1f MB) | WorkingSet=%.1f MB",
        laa ? 1 : 0, vaUsedMB, vaTotalMB, vaFreeMB, wsMB);
}

} // namespace vcdx11
