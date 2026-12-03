#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "bridge.h"

MWVoiceSharedMemory* g_shm = nullptr;

namespace {

static HANDLE g_hMapFile = nullptr;
static HANDLE g_hJob     = nullptr;
static HANDLE g_hSidecar = nullptr;
static HANDLE g_hThread  = nullptr;
static volatile LONG g_stopThread = 0;

static bool IsSpeedWindowFocused() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

static void KillSidecarProcess() {
    if (g_hSidecar) {
        if (WaitForSingleObject(g_hSidecar, 0) == WAIT_TIMEOUT) {
            TerminateProcess(g_hSidecar, 0);
        }
        CloseHandle(g_hSidecar);
        g_hSidecar = nullptr;
    }
    if (g_hJob) {
        CloseHandle(g_hJob);
        g_hJob = nullptr;
    }
}

static void LaunchSidecarProcess() {
    if (!g_cfg.auto_launch_sidecar || !g_cfg.enabled) return;
    if (g_hSidecar && WaitForSingleObject(g_hSidecar, 0) == WAIT_TIMEOUT) {
        return; // already running
    }
    KillSidecarProcess();

    char pyExe[MAX_PATH] = {};
    char scriptPath[MAX_PATH] = {};
    char workDir[MAX_PATH] = {};
    sprintf_s(pyExe, "%s\\scripts\\MWVoiceAI\\.venv\\Scripts\\pythonw.exe", g_gameDir);
    if (GetFileAttributesA(pyExe) == INVALID_FILE_ATTRIBUTES) {
        sprintf_s(pyExe, "%s\\scripts\\MWVoiceAI\\.venv\\Scripts\\python.exe", g_gameDir);
    }
    if (GetFileAttributesA(pyExe) == INVALID_FILE_ATTRIBUTES) {
        LogMsg("Sidecar venv python not found at %s", pyExe);
        return;
    }
    sprintf_s(scriptPath, "%s\\scripts\\MWVoiceAI\\gemini_sidecar.py", g_gameDir);
    if (GetFileAttributesA(scriptPath) == INVALID_FILE_ATTRIBUTES) {
        LogMsg("Sidecar script not found at %s", scriptPath);
        return;
    }
    sprintf_s(workDir, "%s\\scripts\\MWVoiceAI", g_gameDir);

    g_hJob = CreateJobObjectA(nullptr, nullptr);
    if (g_hJob) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(g_hJob, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
    }

    char cmdLine[1024] = {};
    sprintf_s(cmdLine, "\"%s\" \"%s\"", pyExe, scriptPath);

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};

    BOOL ok = CreateProcessA(
        pyExe,
        cmdLine,
        nullptr,
        nullptr,
        FALSE,
        CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB,
        nullptr,
        workDir,
        &si,
        &pi
    );
    if (!ok) {
        ok = CreateProcessA(pyExe, cmdLine, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, workDir, &si, &pi);
    }
    if (ok) {
        if (g_hJob) AssignProcessToJobObject(g_hJob, pi.hProcess);
        CloseHandle(pi.hThread);
        g_hSidecar = pi.hProcess;
        LogMsg("Launched Gemini Live sidecar (PID=%lu)", pi.dwProcessId);
    } else {
        LogMsg("Failed to launch sidecar (err=%lu)", GetLastError());
    }
}

static DWORD WINAPI WatcherThreadProc(LPVOID) {
    while (!InterlockedCompareExchange(&g_stopThread, 0, 0)) {
        UpdateBackgroundTick();
        Sleep(20);
    }
    return 0;
}

} // namespace

void SyncSharedSettings() {
    if (!g_shm) return;
    g_shm->voice_enabled = g_cfg.enabled;
    g_shm->language_id   = g_cfg.language_id;
    g_shm->ptt_key_vk    = g_cfg.ptt_key_vk;
    g_shm->voice_volume_pct = g_cfg.voice_volume_pct;
    g_shm->subtitles_enabled = g_cfg.subtitles_enabled;
    int idx = (g_cfg.voice_model_idx >= 0 && g_cfg.voice_model_idx < kVoiceModelCount) ? g_cfg.voice_model_idx : 0;
    g_shm->voice_model_idx = idx;
    strcpy_s(g_shm->voice_model_name, kVoiceModelNames[idx]);
}

void TriggerVoicePreview() {
    if (!g_shm) return;
    MemoryBarrier();
    g_shm->preview_seq++;
}

void EnsureSidecarState() {
    if (g_cfg.enabled && g_cfg.auto_launch_sidecar) {
        LaunchSidecarProcess();
    } else if (!g_cfg.enabled) {
        // Sidecar also watches shm->voice_enabled and disconnects WS cleanly; keep process or let it idle
    }
}

void UpdateBackgroundTick() {
    if (!g_shm) return;
    bool focused = IsSpeedWindowFocused();
    SHORT keyState = GetAsyncKeyState(g_cfg.ptt_key_vk);
    bool pttHeld = focused && ((keyState & 0x8000) != 0);

    g_shm->game_focused = focused ? 1 : 0;
    g_shm->ptt_held     = pttHeld ? 1 : 0;
    g_shm->in_game      = (*(int*)0x008F86E0 != 0) ? 1 : 0;
    g_shm->last_tick_ms = GetTickCount();

    // Keep Cash & Career Bounty updated in menu/safehouse when CollectTelemetry isn't running
    if (g_shm->in_game == 0) {
        __try {
            void* feDb = *(void**)0x0091CF90;
            uintptr_t feAddr = (uintptr_t)feDb;
            if (feAddr >= 0x00010000u && feAddr < 0x7FFF0000u) {
                void* profile = *(void**)((uint8_t*)feDb + 0x10);
                uintptr_t profAddr = (uintptr_t)profile;
                if (profAddr >= 0x00010000u && profAddr < 0x7FFF0000u) {
                    g_shm->cash = *(int32_t*)((uint8_t*)profile + 0xB4);
                    typedef int (__thiscall* GetCareerBounty_t)(void*);
                    int cb = ((GetCareerBounty_t)0x00590500)((uint8_t*)profile + 0x414);
                    if (cb >= 0) {
                        g_shm->bounty = cb;
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }

    // If not in driving loop, handle SET_LANG / SET_VOICE_VOL / SET_SUBTITLES mailbox commands here too
    if (g_shm->in_game == 0 && g_shm->cmd_seq != g_shm->cmd_ack_seq) {
        int32_t cmd = g_shm->cmd_type;
        if (cmd == MW_CMD_SET_LANG) {
            int32_t t = g_shm->lang_target;
            if (t == MW_LANG_ENGLISH || t == MW_LANG_INDONESIA) {
                g_cfg.language_id = t;
                SyncSharedSettings();
                SaveConfigSettings();
            }
            MemoryBarrier();
            g_shm->cmd_ack_seq = g_shm->cmd_seq;
        } else if (cmd == MW_CMD_SET_VOICE_VOL) {
            int32_t v = g_shm->lang_target;
            if (v < 0) v = 0;
            if (v > 200) v = 200;
            g_cfg.voice_volume_pct = ((v + 5) / 10) * 10;
            SyncSharedSettings();
            SaveConfigSettings();
            LogMsg("MenuThread: AI Radio Volume -> %d%%", g_cfg.voice_volume_pct);
            MemoryBarrier();
            g_shm->cmd_ack_seq = g_shm->cmd_seq;
        } else if (cmd == MW_CMD_SET_SUBTITLES) {
            g_cfg.subtitles_enabled = g_shm->lang_target ? 1 : 0;
            SyncSharedSettings();
            SaveConfigSettings();
            LogMsg("MenuThread: AI Subtitles -> %s", g_cfg.subtitles_enabled ? "ON" : "OFF");
            MemoryBarrier();
            g_shm->cmd_ack_seq = g_shm->cmd_seq;
        }
    }
}

bool InitSharedMemoryAndSidecar() {
    g_hMapFile = CreateFileMappingA(
        INVALID_HANDLE_VALUE,
        nullptr,
        PAGE_READWRITE,
        0,
        sizeof(MWVoiceSharedMemory),
        MW_VOICE_SHM_NAME
    );
    if (!g_hMapFile) {
        LogMsg("CreateFileMappingA failed (err=%lu)", GetLastError());
        return false;
    }

    g_shm = (MWVoiceSharedMemory*)MapViewOfFile(g_hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(MWVoiceSharedMemory));
    if (!g_shm) {
        LogMsg("MapViewOfFile failed (err=%lu)", GetLastError());
        CloseHandle(g_hMapFile);
        g_hMapFile = nullptr;
        return false;
    }

    memset(g_shm, 0, sizeof(MWVoiceSharedMemory));
    g_shm->magic    = MW_VOICE_MAGIC;
    g_shm->version  = MW_VOICE_VERSION;
    g_shm->game_pid = GetCurrentProcessId();
    SyncSharedSettings();

    g_stopThread = 0;
    g_hThread = CreateThread(nullptr, 0, WatcherThreadProc, nullptr, 0, nullptr);

    EnsureSidecarState();
    return true;
}

void ShutdownSharedMemoryAndSidecar() {
    InterlockedExchange(&g_stopThread, 1);
    if (g_hThread) {
        WaitForSingleObject(g_hThread, 1000);
        CloseHandle(g_hThread);
        g_hThread = nullptr;
    }
    if (g_shm) {
        g_shm->voice_enabled = 0;
        g_shm->ptt_held = 0;
        MemoryBarrier();
    }
    KillSidecarProcess();
    if (g_shm) {
        UnmapViewOfFile(g_shm);
        g_shm = nullptr;
    }
    if (g_hMapFile) {
        CloseHandle(g_hMapFile);
        g_hMapFile = nullptr;
    }
}
