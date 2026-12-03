#include <windows.h>
#include "config.h"
#include "bridge.h"

namespace {

static HANDLE g_initThread = nullptr;

static DWORD WINAPI InitThreadProc(LPVOID) {
    // Wait briefly until speed.exe main module is initialized
    Sleep(300);
    LogMsg("=== MWVoiceBridge.asi starting (PID=%lu) ===", GetCurrentProcessId());
    InitSharedMemoryAndSidecar();
    InstallAudioOptionsHooks();
    InstallTelemetryHook();
    InstallOverlayHook();
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID /*reserved*/) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        InitPaths(hModule);
        LoadConfig();
        g_initThread = CreateThread(nullptr, 0, InitThreadProc, nullptr, 0, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        UninstallOverlayHook();
        UninstallTelemetryHook();
        UninstallAudioOptionsHooks();
        ShutdownSharedMemoryAndSidecar();
        if (g_initThread) {
            CloseHandle(g_initThread);
            g_initThread = nullptr;
        }
    }
    return TRUE;
}
