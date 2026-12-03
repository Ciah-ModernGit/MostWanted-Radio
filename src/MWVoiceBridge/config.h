#pragma once

#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <string>
#include "shared_protocol.h"

static const int kVoiceModelCount = 16;
static const char* const kVoiceModelNames[kVoiceModelCount] = {
    "Charon", "Orus", "Fenrir", "Puck", "Alnilam",
    "Sadaltager", "Iapetus", "Rasalgethi", "Algenib", "Schedar",
    "Kore", "Aoede", "Zephyr", "Gacrux", "Sulafat", "Leda"
};

struct MWVoiceConfig {
    int32_t enabled = 1;
    int32_t language_id = MW_LANG_INDONESIA; // 0 = English, 1 = Indonesia
    int32_t ptt_key_vk = 0x42;               // 'B' key
    int32_t auto_launch_sidecar = 1;
    int32_t hud_notifications = 1;
    int32_t radio_filter = 1;
    int32_t subtitles_enabled = 1;
    int32_t voice_volume_pct = 150;
    int32_t voice_model_idx = 0;
    char model[64] = "gemini-3.8-live";
    char voice_en[32] = "Charon";
    char voice_id[32] = "Charon";
};

inline MWVoiceConfig g_cfg;
inline char g_gameDir[MAX_PATH] = {};
inline char g_iniPath[MAX_PATH] = {};
inline char g_logPath[MAX_PATH] = {};

inline void LogMsg(const char* fmt, ...) {
    if (!g_logPath[0]) return;
    FILE* f = nullptr;
    fopen_s(&f, g_logPath, "a");
    if (!f) return;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    fprintf(f, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fprintf(f, "\n");
    fclose(f);
}

inline void InitPaths(HMODULE hMod) {
    char dllPath[MAX_PATH] = {};
    GetModuleFileNameA(hMod, dllPath, MAX_PATH);
    // dll is in <gameDir>\scripts\MWVoiceBridge.asi (or <gameDir>\MWVoiceBridge.asi)
    char* lastSlash = strrchr(dllPath, '\\');
    if (lastSlash) *lastSlash = '\0';
    // Check if parent folder is "scripts" or "plugins"
    char* folderName = strrchr(dllPath, '\\');
    if (folderName && (_stricmp(folderName + 1, "scripts") == 0 || _stricmp(folderName + 1, "plugins") == 0)) {
        *folderName = '\0';
    }
    strcpy_s(g_gameDir, dllPath);
    sprintf_s(g_iniPath, "%s\\scripts\\MWVoiceAI.ini", g_gameDir);
    sprintf_s(g_logPath, "%s\\scripts\\MWVoiceBridge.log", g_gameDir);
}

inline void LoadConfig() {
    g_cfg.enabled = GetPrivateProfileIntA("VoiceAI", "Enabled", 1, g_iniPath) ? 1 : 0;

    char langBuf[32] = {};
    GetPrivateProfileStringA("VoiceAI", "Language", "Indonesia", langBuf, sizeof(langBuf), g_iniPath);
    if (_stricmp(langBuf, "English") == 0 || _stricmp(langBuf, "en") == 0 || strcmp(langBuf, "0") == 0) {
        g_cfg.language_id = MW_LANG_ENGLISH;
    } else {
        g_cfg.language_id = MW_LANG_INDONESIA;
    }

    char pttBuf[16] = {};
    GetPrivateProfileStringA("VoiceAI", "PushToTalkKey", "B", pttBuf, sizeof(pttBuf), g_iniPath);
    if (pttBuf[0] == '0' && (pttBuf[1] == 'x' || pttBuf[1] == 'X')) {
        g_cfg.ptt_key_vk = (int32_t)strtol(pttBuf, nullptr, 16);
    } else if (pttBuf[0] >= 'a' && pttBuf[0] <= 'z') {
        g_cfg.ptt_key_vk = pttBuf[0] - ('a' - 'A');
    } else if (pttBuf[0] >= 'A' && pttBuf[0] <= 'Z') {
        g_cfg.ptt_key_vk = pttBuf[0];
    } else if (pttBuf[0] >= '0' && pttBuf[0] <= '9') {
        g_cfg.ptt_key_vk = pttBuf[0];
    } else {
        g_cfg.ptt_key_vk = 0x42; // 'B'
    }

    g_cfg.auto_launch_sidecar = GetPrivateProfileIntA("VoiceAI", "AutoLaunchSidecar", 1, g_iniPath) ? 1 : 0;
    g_cfg.hud_notifications = GetPrivateProfileIntA("VoiceAI", "HudNotifications", 1, g_iniPath) ? 1 : 0;
    g_cfg.radio_filter = GetPrivateProfileIntA("VoiceAI", "RadioFilter", 1, g_iniPath) ? 1 : 0;
    g_cfg.subtitles_enabled = GetPrivateProfileIntA("VoiceAI", "Subtitles", 1, g_iniPath) ? 1 : 0;

    int vol = (int)GetPrivateProfileIntA("VoiceAI", "VoiceVolume", 150, g_iniPath);
    if (vol < 0) vol = 0;
    if (vol > 200) vol = 200;
    g_cfg.voice_volume_pct = ((vol + 5) / 10) * 10;

    GetPrivateProfileStringA("VoiceAI", "Model", "gemini-3.8-live", g_cfg.model, sizeof(g_cfg.model), g_iniPath);
    GetPrivateProfileStringA("VoiceAI", "VoiceEn", "Charon", g_cfg.voice_en, sizeof(g_cfg.voice_en), g_iniPath);
    GetPrivateProfileStringA("VoiceAI", "VoiceId", "Charon", g_cfg.voice_id, sizeof(g_cfg.voice_id), g_iniPath);

    g_cfg.voice_model_idx = 0;
    for (int i = 0; i < kVoiceModelCount; ++i) {
        if (_stricmp(g_cfg.voice_id, kVoiceModelNames[i]) == 0) {
            g_cfg.voice_model_idx = i;
            break;
        }
    }
}

inline void SaveConfigSettings() {
    CreateDirectoryA((std::string(g_gameDir) + "\\scripts").c_str(), nullptr);
    WritePrivateProfileStringA("VoiceAI", "Enabled", g_cfg.enabled ? "1" : "0", g_iniPath);
    WritePrivateProfileStringA("VoiceAI", "Language", g_cfg.language_id == MW_LANG_ENGLISH ? "English" : "Indonesia", g_iniPath);
    WritePrivateProfileStringA("VoiceAI", "Subtitles", g_cfg.subtitles_enabled ? "1" : "0", g_iniPath);
    char volStr[16] = {};
    sprintf_s(volStr, "%d", g_cfg.voice_volume_pct);
    WritePrivateProfileStringA("VoiceAI", "VoiceVolume", volStr, g_iniPath);
    int idx = (g_cfg.voice_model_idx >= 0 && g_cfg.voice_model_idx < kVoiceModelCount) ? g_cfg.voice_model_idx : 0;
    WritePrivateProfileStringA("VoiceAI", "VoiceEn", kVoiceModelNames[idx], g_iniPath);
    WritePrivateProfileStringA("VoiceAI", "VoiceId", kVoiceModelNames[idx], g_iniPath);
}
