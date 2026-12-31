#pragma once
// Logger.h - Thread-safe timestamped file logger for VCDX11.log

#include <string>

namespace vcdx11 {

class Logger {
public:
    static void Init(const std::string& baseDir);
    static void Shutdown();
    static void Log(const char* fmt, ...);
    static void LogVerbose(const char* fmt, ...);
    static void SetVerbose(bool enabled);
    static void LogProcessMemoryDiagnostics();
};

} // namespace vcdx11
