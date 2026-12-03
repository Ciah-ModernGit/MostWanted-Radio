#include <windows.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "detour.h"
#include "bridge.h"

extern MWVoiceSharedMemory* g_shm;

namespace {

static InlineHook g_hookUpdateHUD;
typedef void (__thiscall* LocalPlayerUpdateHUD_t)(void* self);
static LocalPlayerUpdateHUD_t g_origUpdateHUD = nullptr;

static InlineHook g_hookPfeTrax;
typedef void (__thiscall* PFEATraxUpdate_t)(void* self);
static PFEATraxUpdate_t g_origPfeTraxUpdate = nullptr;

typedef void* (__thiscall* COMFind_t)(void* comObj, void* iid);
typedef bool  (__thiscall* FindBool_t)(void* simable, void** out);
typedef void* (__cdecl*    GetRacerElement_t)(int oneBasedIdx);
typedef float (__cdecl*    GetSimableSpeedKmh_t)(void* simable);
typedef int   (__cdecl*    GetPlayerBounty_t)();
typedef int   (__thiscall* GetCareerBounty_t)(void* careerSettings);
typedef bool  (__cdecl*    IsCopSpeechPlaying_t)();
typedef bool  (__cdecl*    GPSEngage_t)(const float* pos3, float unk);
typedef void  (__cdecl*    GPSDisengage_t)();
typedef void* (__thiscall* GetInstalledPart_t)(void* custRec, int carType, int slotId);
typedef uint32_t (__thiscall* GetAttrUParam_t)(void* carPart, uint32_t attrHash, uint32_t defVal);
typedef bool  (__cdecl*    HasLocStr_t)(uint32_t hash);
typedef const char* (__cdecl* GetLocStr_t)(uint32_t hash);
typedef void  (__thiscall* PFEATraxPlayTrack_t)(void* pfeTrax, uint32_t trackHash);
typedef void  (__thiscall* EAXApplyAudioSettings_t)(void* eaxSound, void* audioSettings, float masterVol);

static const COMFind_t            COM_Find                 = (COMFind_t)0x005D59F0;
static const FindBool_t           FindIVehicle             = (FindBool_t)0x0040E040;
static const FindBool_t           FindIEngine              = (FindBool_t)0x0040E4A0;
static const FindBool_t           FindIPursuit             = (FindBool_t)0x00609C20;
static const GetRacerElement_t    GetRacerElement          = (GetRacerElement_t)0x0060DB60;
static const GetSimableSpeedKmh_t GetSimableSpeedKmh       = (GetSimableSpeedKmh_t)0x00604E10;
static const GetPlayerBounty_t    GetPlayerBounty          = (GetPlayerBounty_t)0x00612300;
static const GetCareerBounty_t    CareerSettings_GetBounty = (GetCareerBounty_t)0x00590500;
static const IsCopSpeechPlaying_t IsCopSpeechPlaying       = (IsCopSpeechPlaying_t)0x00604A00;
static const GPSEngage_t          GPS_Engage               = (GPSEngage_t)0x0042C830;
static const GPSDisengage_t       GPS_Disengage            = (GPSDisengage_t)0x0041ACE0;
static const GetInstalledPart_t   Cust_GetInstalledPart    = (GetInstalledPart_t)0x0056F250;
static const GetAttrUParam_t      DBCarPart_GetUParam      = (GetAttrUParam_t)0x00747AE0;
static const HasLocStr_t          Loc_HasString            = (HasLocStr_t)0x0056BC00;
static const GetLocStr_t          Loc_GetString            = (GetLocStr_t)0x0056BC10;
static const PFEATraxPlayTrack_t  PFEATrax_PlayTrack       = (PFEATraxPlayTrack_t)0x004F6C80;
static const EAXApplyAudioSettings_t EAX_ApplyAudioSettings = (EAXApplyAudioSettings_t)0x004AECB0;

static DWORD g_lastTelemetryMs = 0;
static DWORD g_lastMusicSyncMs = 0;
static float g_prevNosCap = -1.0f;
static DWORD g_prevNosMs  = 0;
static float g_smoothedRechargeRate = 0.0f;
static DWORD g_lastNosActiveMs = 0;
static float g_savedMusicVol = 0.75f;
static bool  g_loggedFirstTelemetry = false;
static bool  g_loggedFirstRaceNames = false;
static bool  g_loggedFirstVehicleInfo = false;
static bool  g_loggedFirstMusicCatalog = false;

static bool IsReadablePtr(const void* p) {
    uintptr_t v = (uintptr_t)p;
    return v >= 0x00010000u && v < 0x7FFF0000u;
}

static void SafeCopyCStr(char* dst, size_t dstSize, const char* src) {
    if (!dst || dstSize == 0) return;
    dst[0] = '\0';
    if (!IsReadablePtr(src)) return;
    __try {
        size_t slen = 0;
        for (; slen + 1 < dstSize; ++slen) {
            uint8_t c = (uint8_t)src[slen];
            if (c == 0) break;
            if (c < 0x20 || c > 0x7E) {
                dst[0] = '\0';
                return;
            }
            dst[slen] = (char)c;
        }
        while (slen > 0 && dst[slen - 1] == ' ') {
            --slen;
        }
        dst[slen] = '\0';
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        dst[0] = '\0';
    }
}

static void CollectVehicleDetails(
    void* sim,
    char* carModelOut, size_t modelCap,
    char* rimNameOut, size_t rimCap,
    int8_t upgOut[7],
    uint8_t* junkmanOut,
    uint8_t tireDmgOut[4],
    int32_t* blownOut
) {
    if (carModelOut && modelCap > 0) carModelOut[0] = '\0';
    if (rimNameOut && rimCap > 0) rimNameOut[0] = '\0';
    if (upgOut) {
        for (int i = 0; i < 7; ++i) upgOut[i] = 0;
    }
    if (junkmanOut) *junkmanOut = 0;
    if (tireDmgOut) {
        for (int i = 0; i < 4; ++i) tireDmgOut[i] = 0;
    }
    if (blownOut) *blownOut = 0;
    if (!IsReadablePtr(sim)) return;

    __try {
        void* veh = nullptr;
        if (FindIVehicle(sim, &veh) && IsReadablePtr(veh)) {
            void** vehVt = *(void***)veh;
            typedef const char* (__thiscall* GetVehName_t)(void*);
            typedef int32_t     (__thiscall* GetCarType_t)(void*);
            typedef void*       (__thiscall* GetCust_t)(void*);

            const char* model = ((GetVehName_t)vehVt[0x4C / 4])(veh);
            SafeCopyCStr(carModelOut, modelCap, model);

            int32_t carType = ((GetCarType_t)vehVt[0x3C / 4])(veh);
            void* cust = ((GetCust_t)vehVt[0xC8 / 4])(veh);
            if (IsReadablePtr(cust)) {
                if (upgOut) {
                    for (int i = 0; i < 7; ++i) {
                        int32_t lvl = *(int32_t*)((uint8_t*)cust + 0x118 + i * 4);
                        if (lvl < 0) lvl = 0;
                        if (lvl > 4) lvl = 4;
                        upgOut[i] = (int8_t)lvl;
                    }
                }
                if (junkmanOut) {
                    uint32_t jm = *(uint32_t*)((uint8_t*)cust + 0x134);
                    *junkmanOut = (uint8_t)(jm & 0x7Fu);
                }
                if (rimNameOut && rimCap > 0) {
                    void* wheelPart = Cust_GetInstalledPart(cust, carType, 0x42);
                    if (IsReadablePtr(wheelPart)) {
                        uint32_t h = DBCarPart_GetUParam(wheelPart, 0x4732DA07u, 0u); // LANGUAGEHASH
                        if (h == 0u || !Loc_HasString(h)) {
                            h = DBCarPart_GetUParam(wheelPart, 0x24165AE0u, 0u); // WHEEL_MANUFACTURER
                        }
                        if (h == 0u || !Loc_HasString(h)) {
                            h = DBCarPart_GetUParam(wheelPart, 0xEBB03E66u, 0u); // BRAND_NAME
                        }
                        if (h != 0u && Loc_HasString(h)) {
                            SafeCopyCStr(rimNameOut, rimCap, Loc_GetString(h));
                        }
                    }
                    if (rimNameOut[0] == '\0') {
                        strcpy_s(rimNameOut, rimCap, "Stock");
                    }
                }
            }
        }

        void* comObj = *(void**)((uint8_t*)sim + 4);
        void* spike = IsReadablePtr(comObj) ? COM_Find(comObj, (void*)0x0068CC70) : nullptr;
        if (IsReadablePtr(spike)) {
            void** spikeVt = *(void***)spike;
            typedef uint32_t (__thiscall* GetTireDmg_t)(void*, uint32_t);
            typedef uint32_t (__thiscall* GetBlown_t)(void*);
            int32_t blown = (int32_t)((GetBlown_t)spikeVt[0x08 / 4])(spike);
            if (blown < 0) blown = 0;
            if (blown > 4) blown = 4;
            if (blownOut) *blownOut = blown;
            if (tireDmgOut) {
                for (uint32_t w = 0; w < 4; ++w) {
                    uint32_t d = ((GetTireDmg_t)spikeVt[0x04 / 4])(spike, w);
                    tireDmgOut[w] = (uint8_t)(d > 2u ? 2u : d);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void SetGameMusicVolume(float vol01) {
    if (vol01 < 0.0f) vol01 = 0.0f;
    if (vol01 > 1.0f) vol01 = 1.0f;
    void* feDb = *(void**)0x0091CF90;
    if (!IsReadablePtr(feDb)) return;
    void* profile = *(void**)((uint8_t*)feDb + 0x10);
    if (!IsReadablePtr(profile)) return;
    *(float*)((uint8_t*)profile + 0x54) = vol01; // Menu Music Volume
    *(float*)((uint8_t*)profile + 0x58) = vol01; // Game Music Volume
    void* eaxSound = *(void**)0x00911FA8;
    if (IsReadablePtr(eaxSound)) {
        float masterVol = *(float*)((uint8_t*)profile + 0x4C);
        EAX_ApplyAudioSettings(eaxSound, (uint8_t*)profile + 0x4C, masterVol);
    }
}

static float GetGameMusicVolume() {
    void* feDb = *(void**)0x0091CF90;
    if (!IsReadablePtr(feDb)) return 0.75f;
    void* profile = *(void**)((uint8_t*)feDb + 0x10);
    if (!IsReadablePtr(profile)) return 0.75f;
    float v = *(float*)((uint8_t*)profile + 0x58);
    if (!(v >= 0.0f && v <= 1.0f)) return 0.75f;
    return v;
}

static void __fastcall Hook_PFEATraxUpdate(void* self, void* /*edx*/) {
    if (g_origPfeTraxUpdate) {
        g_origPfeTraxUpdate(self);
    }
    if (!g_shm || !IsReadablePtr(self)) return;

    __try {
        // 1. Handle music commands atomically on the audio update thread
        uint32_t mseq = g_shm->music_cmd_seq;
        if (mseq != g_shm->music_cmd_ack_seq) {
            int32_t mcmd = g_shm->music_cmd_type;
            float curVol = GetGameMusicVolume();
            if (curVol > 0.05f) {
                g_savedMusicVol = curVol;
            }
            if (mcmd == MW_MUSIC_CMD_NEXT) {
                if (curVol <= 0.01f) {
                    SetGameMusicVolume(g_savedMusicVol > 0.05f ? g_savedMusicVol : 0.75f);
                }
                PFEATrax_PlayTrack(self, 0u);
                LogMsg("EA Trax: Next track executed");
            } else if (mcmd == MW_MUSIC_CMD_PLAY_HASH) {
                if (curVol <= 0.01f) {
                    SetGameMusicVolume(g_savedMusicVol > 0.05f ? g_savedMusicVol : 0.75f);
                }
                uint32_t thash = g_shm->music_cmd_hash;
                PFEATrax_PlayTrack(self, thash);
                LogMsg("EA Trax: Play track hash=0x%08X", thash);
            } else if (mcmd == MW_MUSIC_CMD_SET_VOL) {
                int32_t vp = g_shm->music_cmd_vol_pct;
                if (vp < 0) vp = 0;
                if (vp > 100) vp = 100;
                float nv = (float)vp / 100.0f;
                if (nv > 0.05f) g_savedMusicVol = nv;
                SetGameMusicVolume(nv);
                LogMsg("EA Trax: Music volume set to %d%%", vp);
            } else if (mcmd == MW_MUSIC_CMD_MUTE) {
                SetGameMusicVolume(0.0f);
                LogMsg("EA Trax: Music muted");
            } else if (mcmd == MW_MUSIC_CMD_UNMUTE) {
                SetGameMusicVolume(g_savedMusicVol > 0.05f ? g_savedMusicVol : 0.75f);
                LogMsg("EA Trax: Music unmuted (%.0f%%)", (g_savedMusicVol > 0.05f ? g_savedMusicVol : 0.75f) * 100.0f);
            }
            MemoryBarrier();
            g_shm->music_cmd_ack_seq = mseq;
        }

        // 2. Sync Now Playing & playlist catalog every 500ms
        DWORD now = GetTickCount();
        if (now - g_lastMusicSyncMs >= 500 || mseq != g_shm->music_cmd_ack_seq) {
            g_lastMusicSyncMs = now;
            g_shm->music_ready = 1;
            g_shm->music_volume_pct = (int32_t)(GetGameMusicVolume() * 100.0f + 0.5f);

            const char* curTitle = *(const char**)0x008F3C48;
            const char* curArtist = *(const char**)0x008F3C4C;
            char titleBuf[64] = {};
            char artistBuf[64] = {};
            SafeCopyCStr(titleBuf, sizeof(titleBuf), curTitle);
            SafeCopyCStr(artistBuf, sizeof(artistBuf), curArtist);

            void** vecStart = *(void***)0x009123D0;
            void** vecEnd   = *(void***)0x009123D4;
            int totalTracks = *(int*)0x008F42C4;

            if (titleBuf[0] == '\0' && IsReadablePtr(vecStart) && IsReadablePtr(vecEnd) && vecEnd > vecStart) {
                int32_t mode = *(int32_t*)((uint8_t*)self + 0x150);
                if (mode >= 0 && mode < 3) {
                    int32_t curIdx = *(int32_t*)(0x008F2090u + (uintptr_t)mode * 24u);
                    int vecCount = (int)(vecEnd - vecStart);
                    if (curIdx >= 0 && curIdx < vecCount) {
                        uint32_t* t = (uint32_t*)vecStart[curIdx];
                        if (IsReadablePtr(t)) {
                            SafeCopyCStr(titleBuf, sizeof(titleBuf), (const char*)t[0]);
                            SafeCopyCStr(artistBuf, sizeof(artistBuf), (const char*)t[1]);
                        }
                    }
                }
            }

            memcpy(g_shm->current_track_title, titleBuf, sizeof(g_shm->current_track_title));
            memcpy(g_shm->current_track_artist, artistBuf, sizeof(g_shm->current_track_artist));

            if (g_shm->track_count == 0 && totalTracks > 0 && IsReadablePtr(vecStart) && IsReadablePtr(vecEnd) && vecEnd > vecStart) {
                int vecCount = (int)(vecEnd - vecStart);
                int n = totalTracks < vecCount ? totalTracks : vecCount;
                if (n > MW_MAX_TRACKS) n = MW_MAX_TRACKS;
                int outN = 0;
                for (int i = 0; i < n; ++i) {
                    uint32_t* t = (uint32_t*)vecStart[i];
                    if (!IsReadablePtr(t)) continue;
                    MWTrackEntry& te = g_shm->tracks[outN++];
                    te.hash = t[4];
                    SafeCopyCStr(te.title, sizeof(te.title), (const char*)t[0]);
                    SafeCopyCStr(te.artist, sizeof(te.artist), (const char*)t[1]);
                }
                g_shm->track_count = outN;
                if (!g_loggedFirstMusicCatalog && outN > 0) {
                    g_loggedFirstMusicCatalog = true;
                    LogMsg("EA Trax catalog captured: %d tracks (now playing: %s - %s)",
                        outN, titleBuf, artistBuf);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static bool IsGamePaused() {
    __try {
        void* feMgr = *(void**)0x0092C678;
        if (!IsReadablePtr(feMgr)) return false;
        void* comObj = *(void**)((uint8_t*)feMgr + 4);
        if (!IsReadablePtr(comObj)) return false;
        void* pauseIf = COM_Find(comObj, (void*)0x006200E0);
        if (!IsReadablePtr(pauseIf)) return false;
        typedef bool (__thiscall* IsPausedFn)(void*);
        void** vt = *(void***)pauseIf;
        return ((IsPausedFn)vt[0x08 / 4])(pauseIf);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static void ShowNativeHudBanner(void* localPlayer, const char* text) {
    if (!g_cfg.hud_notifications || !IsReadablePtr(localPlayer) || !text || !text[0]) return;
    __try {
        void* hudHolder = *(void**)((uint8_t*)localPlayer + 0x74);
        if (!IsReadablePtr(hudHolder)) return;
        void* comObj = *(void**)((uint8_t*)hudHolder + 4);
        if (!IsReadablePtr(comObj)) return;
        void* ihud = COM_Find(comObj, (void*)0x005650B0);
        if (!IsReadablePtr(ihud)) return;
        typedef void (__thiscall* SetMsgFn)(void*, const char*, int, uint32_t, int, int, int);
        void** vt = *(void***)ihud;
        ((SetMsgFn)vt[0x04 / 4])(ihud, text, 0, 0x8AB83EDBu, 0, 0, 5);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void ProcessMainThreadCommands(void* localPlayer) {
    if (!g_shm) return;
    uint32_t seq = g_shm->cmd_seq;
    if (seq == g_shm->cmd_ack_seq) return;

    int32_t cmd = g_shm->cmd_type;
    if (cmd == MW_CMD_SET_GPS) {
        __try {
            float* gpsPos = (float*)0x0091E0BC;
            gpsPos[0] = g_shm->gps_target[0];
            gpsPos[1] = g_shm->gps_target[1];
            gpsPos[2] = g_shm->gps_target[2];
            GPS_Engage(gpsPos, 0.0f);

            char lbl[64] = {};
            memcpy(lbl, g_shm->hud_msg, sizeof(lbl) - 1);
            lbl[sizeof(lbl) - 1] = '\0';
            if (lbl[0] == '\0') {
                strcpy_s(lbl, "ESCAPE ROUTE");
            }
            memcpy(g_shm->gps_label, lbl, sizeof(g_shm->gps_label));
            g_shm->gps_active = 1;

            char banner[80] = {};
            sprintf_s(banner, "GPS -> %s", lbl);
            ShowNativeHudBanner(localPlayer, banner);
            LogMsg("MainThread: GPS_Engage(%.1f, %.1f, %.1f) [%s]", gpsPos[0], gpsPos[1], gpsPos[2], lbl);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            LogMsg("MainThread: GPS_Engage exception");
        }
    } else if (cmd == MW_CMD_CLEAR_GPS) {
        __try {
            GPS_Disengage();
            g_shm->gps_active = 0;
            g_shm->gps_label[0] = '\0';
            LogMsg("MainThread: GPS_Disengage");
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    } else if (cmd == MW_CMD_SHOW_HUD) {
        char msgBuf[128] = {};
        memcpy(msgBuf, g_shm->hud_msg, sizeof(msgBuf) - 1);
        ShowNativeHudBanner(localPlayer, msgBuf);
    } else if (cmd == MW_CMD_SET_LANG) {
        int32_t targetLang = g_shm->lang_target;
        if (targetLang == MW_LANG_ENGLISH || targetLang == MW_LANG_INDONESIA) {
            g_cfg.language_id = targetLang;
            SyncSharedSettings();
            SaveConfigSettings();
            ShowNativeHudBanner(localPlayer,
                targetLang == MW_LANG_ENGLISH ? "AI RADIO: ENGLISH" : "AI RADIO: INDONESIA");
        }
    } else if (cmd == MW_CMD_SET_VOICE_VOL) {
        int32_t v = g_shm->lang_target;
        if (v < 0) v = 0;
        if (v > 200) v = 200;
        g_cfg.voice_volume_pct = ((v + 5) / 10) * 10;
        SyncSharedSettings();
        SaveConfigSettings();
        char banner[64] = {};
        sprintf_s(banner, "AI RADIO VOL: %d%%", g_cfg.voice_volume_pct);
        ShowNativeHudBanner(localPlayer, banner);
        LogMsg("MainThread: AI Radio Volume -> %d%%", g_cfg.voice_volume_pct);
    } else if (cmd == MW_CMD_SET_SUBTITLES) {
        g_cfg.subtitles_enabled = g_shm->lang_target ? 1 : 0;
        SyncSharedSettings();
        SaveConfigSettings();
        ShowNativeHudBanner(localPlayer,
            g_cfg.subtitles_enabled ? "AI SUBTITLES: ON" : "AI SUBTITLES: OFF");
        LogMsg("MainThread: AI Subtitles -> %s", g_cfg.subtitles_enabled ? "ON" : "OFF");
    }

    MemoryBarrier();
    g_shm->cmd_ack_seq = seq;
}

static float VecDist3(const float* a, const float* b) {
    float dx = a[0] - b[0];
    float dy = a[1] - b[1];
    float dz = a[2] - b[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static void CollectTelemetry(void* localPlayer, DWORD nowMs) {
    if (!g_shm || !IsReadablePtr(localPlayer)) return;

    // 1. Player Simable, position, forward, speed, gear, NOS
    void* sim = nullptr;
    __try {
        typedef void* (__thiscall* GetSimableFn)(void*);
        void* holder = (uint8_t*)localPlayer + 0x2C;
        void** vt = *(void***)holder;
        sim = ((GetSimableFn)vt[0x0C / 4])(holder);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        sim = nullptr;
    }

    if (!IsReadablePtr(sim)) {
        g_shm->in_game = 0;
        return;
    }

    float playerPos[3] = { 0, 0, 0 };
    float playerFwd[4] = { 0, 0, 1, 0 };
    float speedKmh = 0.0f;
    int32_t gear = 0;
    int32_t hasNos = 0;
    float nosCap = 0.0f;
    int32_t nosActive = 0;
    float heatLevel = 0.0f;
    char playerCarModel[32] = {};
    char playerRimName[32] = {};
    int8_t playerUpg[7] = {};
    uint8_t playerJunkman = 0;
    uint8_t playerTireDmg[4] = {};
    int32_t playerBlown = 0;

    CollectVehicleDetails(
        sim,
        playerCarModel, sizeof(playerCarModel),
        playerRimName, sizeof(playerRimName),
        playerUpg, &playerJunkman,
        playerTireDmg, &playerBlown
    );

    __try {
        typedef const float* (__thiscall* GetPosFn)(void*);
        typedef void*        (__thiscall* GetRB_t)(void*);
        void** simVt = *(void***)sim;
        const float* pos = ((GetPosFn)simVt[0x60 / 4])(sim);
        if (IsReadablePtr(pos)) {
            playerPos[0] = pos[0];
            playerPos[1] = pos[1];
            playerPos[2] = pos[2];
        }

        void* rb = ((GetRB_t)simVt[0x54 / 4])(sim);
        if (IsReadablePtr(rb)) {
            typedef float (__thiscall* GetSpeed_t)(void*);
            typedef void  (__thiscall* GetFwd_t)(void*, float*);
            void** rbVt = *(void***)rb;
            speedKmh = ((GetSpeed_t)rbVt[0x2C / 4])(rb) * 3.6f;
            ((GetFwd_t)rbVt[0x34 / 4])(rb, playerFwd);
        }

        void* veh = nullptr;
        if (FindIVehicle(sim, &veh) && IsReadablePtr(veh)) {
            typedef float (__thiscall* GetHeat_t)(void*);
            void** vehVt = *(void***)veh;
            heatLevel = ((GetHeat_t)vehVt[0x90 / 4])(veh);
            if (!(heatLevel >= 0.0f && heatLevel <= 10.0f)) {
                heatLevel = 0.0f;
            }
        }

        void* engine = nullptr;
        if (FindIEngine(sim, &engine) && IsReadablePtr(engine)) {
            typedef bool  (__thiscall* HasNos_t)(void*);
            typedef float (__thiscall* GetNosCap_t)(void*);
            typedef bool  (__thiscall* IsNosActive_t)(void*);
            void** engVt = *(void***)engine;
            hasNos = ((HasNos_t)engVt[0x2C / 4])(engine) ? 1 : 0;
            if (hasNos) {
                nosCap = ((GetNosCap_t)engVt[0x1C / 4])(engine);
                nosActive = ((IsNosActive_t)engVt[0x20 / 4])(engine) ? 1 : 0;
                if (nosCap < 0.0f) nosCap = 0.0f;
                if (nosCap > 1.0f) nosCap = 1.0f;
            }
        }

        void* comObj = *(void**)((uint8_t*)sim + 4);
        void* trans = IsReadablePtr(comObj) ? COM_Find(comObj, (void*)0x00403F90) : nullptr;
        if (IsReadablePtr(trans)) {
            typedef void* (__thiscall* GetTransData_t)(void*);
            void** trVt = *(void***)trans;
            void* trData = ((GetTransData_t)trVt[0x08 / 4])(trans);
            if (IsReadablePtr(trData)) {
                gear = *(int32_t*)((uint8_t*)trData + 0x14);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }

    // Compute NOS recharge rate & ETA
    int32_t nosState = MW_NOS_NONE;
    float etaSec = 0.0f;
    if (hasNos) {
        if (nosActive) {
            nosState = MW_NOS_ACTIVE;
            g_lastNosActiveMs = nowMs;
            g_smoothedRechargeRate = 0.0f;
        } else if (nosCap >= 0.995f) {
            nosState = MW_NOS_FULL;
            g_smoothedRechargeRate = 0.0f;
        } else {
            if (g_prevNosCap >= 0.0f && g_prevNosMs > 0 && nowMs > g_prevNosMs) {
                float dt = (float)(nowMs - g_prevNosMs) * 0.001f;
                float dCap = nosCap - g_prevNosCap;
                if (dt > 0.01f && dCap > 0.0002f) {
                    float instRate = dCap / dt;
                    g_smoothedRechargeRate = (g_smoothedRechargeRate > 0.001f)
                        ? (0.7f * g_smoothedRechargeRate + 0.3f * instRate)
                        : instRate;
                }
            }
            if (g_smoothedRechargeRate > 0.001f) {
                nosState = MW_NOS_RECHARGING;
                etaSec = (1.0f - nosCap) / g_smoothedRechargeRate;
            } else {
                nosState = MW_NOS_COOLDOWN_DELAY;
                etaSec = -1.0f; // recharging paused / delay after usage
            }
        }
    }
    g_prevNosCap = nosCap;
    g_prevNosMs = nowMs;

    int32_t cash = 0;
    int32_t bounty = 0;
    int32_t copSpeech = 0;
    __try {
        void* feDb = *(void**)0x0091CF90;
        if (IsReadablePtr(feDb)) {
            void* profile = *(void**)((uint8_t*)feDb + 0x10);
            if (IsReadablePtr(profile)) {
                cash = *(int32_t*)((uint8_t*)profile + 0xB4);
                int cb = CareerSettings_GetBounty((uint8_t*)profile + 0x414);
                if (cb > 0) bounty = cb;
            }
        }
        if (bounty == 0) {
            bounty = GetPlayerBounty();
        }
        copSpeech = IsCopSpeechPlaying() ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }

    // 2. Racers (GRaceStatus::fObj @ 0x0091E000)
    int32_t inRace = 0;
    int32_t playerRank = 0;
    int32_t racerCount = 0;
    MWRacerEntry racersBuf[MW_MAX_RACERS] = {};

    __try {
        void* raceStatus = *(void**)0x0091E000;
        if (IsReadablePtr(raceStatus)) {
            int rawCount = *(int*)((uint8_t*)raceStatus + 0x1958);
            if (rawCount > 0 && rawCount <= 16) {
                inRace = 1;
                int outIdx = 0;
                for (int i = 0; i < rawCount && outIdx < MW_MAX_RACERS; ++i) {
                    uint8_t* rInfo = (uint8_t*)raceStatus + 0x18 + i * 0x194;
                    int rank = *(int*)(rInfo + 0x10);
                    void* rSim = GetRacerElement(i + 1);
                    if (!IsReadablePtr(rSim)) continue;

                    MWRacerEntry& ent = racersBuf[outIdx++];
                    ent.rank = rank;
                    ent.is_player = (rSim == sim) ? 1 : 0;
                    if (ent.is_player) playerRank = rank;

                    void** rVt = *(void***)rSim;
                    typedef const float* (__thiscall* GetPosFn)(void*);
                    const float* rPos = ((GetPosFn)rVt[0x60 / 4])(rSim);
                    if (IsReadablePtr(rPos)) {
                        ent.pos[0] = rPos[0];
                        ent.pos[1] = rPos[1];
                        ent.pos[2] = rPos[2];
                    }
                    ent.speed_kmh = GetSimableSpeedKmh(rSim);

                    float dx = ent.pos[0] - playerPos[0];
                    float dy = ent.pos[1] - playerPos[1];
                    float dz = ent.pos[2] - playerPos[2];
                    ent.dist_3d = sqrtf(dx * dx + dy * dy + dz * dz);
                    ent.signed_ahead_m = dx * playerFwd[0] + dy * playerFwd[1] + dz * playerFwd[2];

                    // GRacerInfo + 0x08 holds const char* mName (verified at 0x00600790 / 0x00601FF8 / 0x005DC8A0 / 0x005E8C50)
                    const char* namePtr = *(const char**)(rInfo + 0x08);
                    bool validStr = false;
                    int slen = 0;
                    if (IsReadablePtr(namePtr)) {
                        validStr = true;
                        for (; slen < 31; ++slen) {
                            uint8_t c = (uint8_t)namePtr[slen];
                            if (c == 0) break;
                            if (c < 0x20 || c == 0x7F) { validStr = false; break; }
                        }
                        while (validStr && slen > 0 && namePtr[slen - 1] == ' ') {
                            --slen;
                        }
                    }
                    if (validStr && slen >= 1) {
                        int k = 0;
                        for (; k < slen && k < (int)sizeof(ent.name) - 1; ++k) {
                            ent.name[k] = namePtr[k];
                        }
                        ent.name[k] = '\0';
                    } else if (ent.is_player) {
                        strcpy_s(ent.name, "Player");
                    } else {
                        sprintf_s(ent.name, "Rival #%d", rank > 0 ? rank : (i + 1));
                    }

                    int8_t rUpg[7] = {};
                    CollectVehicleDetails(
                        rSim,
                        ent.car_model, sizeof(ent.car_model),
                        ent.rim_name, sizeof(ent.rim_name),
                        rUpg, &ent.junkman_mask,
                        ent.tire_damage, &ent.blown_tires
                    );
                    ent.upg_tires        = rUpg[0];
                    ent.upg_brakes       = rUpg[1];
                    ent.upg_chassis      = rUpg[2];
                    ent.upg_transmission = rUpg[3];
                    ent.upg_engine       = rUpg[4];
                    ent.upg_induction    = rUpg[5];
                    ent.upg_nos          = rUpg[6];
                }
                racerCount = outIdx;
                if (racerCount > 0 && !g_loggedFirstRaceNames) {
                    g_loggedFirstRaceNames = true;
                    char summary[256] = {};
                    int pos = 0;
                    for (int k = 0; k < racerCount && pos < (int)sizeof(summary) - 48; ++k) {
                        pos += sprintf_s(
                            summary + pos,
                            sizeof(summary) - pos,
                            "%sP%d:%s%s",
                            k > 0 ? ", " : "",
                            racersBuf[k].rank,
                            racersBuf[k].name,
                            racersBuf[k].is_player ? "(You)" : ""
                        );
                    }
                    LogMsg("Race roster captured: %s", summary);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }

    // 3. Police Pursuit, Heat, Cops, Helicopter, Roadblocks
    int32_t inPursuit = 0;
    int32_t isEvading = 0;
    float cooldownProg = 0.0f;
    float bustedProg = 0.0f;
    int32_t copCount = 0;
    int32_t heliPresent = 0;
    MWCopEntry copsBuf[MW_MAX_COPS] = {};
    int32_t rbCount = 0;
    MWRoadblockEntry rbsBuf[MW_MAX_ROADBLOCKS] = {};

    __try {
        void* pursuit = nullptr;
        if (FindIPursuit(sim, &pursuit) && IsReadablePtr(pursuit)) {
            inPursuit = 1;
            typedef bool (__thiscall* BoolFn)(void*);
            void** pVt = *(void***)pursuit;
            // Slots [1] (+0x04) and [4] (+0x10) verified in LocalPlayer::UpdateHUD (0x006EE7D5 / 0x006EE7E0)
            bool f1 = ((BoolFn)pVt[0x04 / 4])(pursuit);
            bool f4 = ((BoolFn)pVt[0x10 / 4])(pursuit);
            isEvading = (!f1 && f4) ? 1 : 0;
        }

        // Live Cop Vehicles (0x0092CE9C, count @ 0x0092CEA4)
        void** copList = *(void***)0x0092CE9C;
        int rawCops = *(int*)0x0092CEA4;
        uint32_t heliTypeId = *(uint32_t*)0x0092C4F4;
        if (IsReadablePtr(copList) && rawCops > 0 && rawCops < 128) {
            int outC = 0;
            for (int i = 0; i < rawCops && outC < MW_MAX_COPS; ++i) {
                void* copVeh = copList[i];
                if (!IsReadablePtr(copVeh)) continue;
                void** cvVt = *(void***)copVeh;
                typedef bool (__thiscall* IsActive_t)(void*);
                if (!((IsActive_t)cvVt[0x88 / 4])(copVeh)) continue;

                typedef void* (__thiscall* GetSim_t)(void*);
                void* cSim = ((GetSim_t)cvVt[0x04 / 4])(copVeh);
                if (!IsReadablePtr(cSim)) continue;

                typedef const float* (__thiscall* GetPosFn)(void*);
                void** csVt = *(void***)cSim;
                const float* cPos = ((GetPosFn)csVt[0x60 / 4])(cSim);
                if (!IsReadablePtr(cPos)) continue;

                MWCopEntry& ce = copsBuf[outC++];
                ce.pos[0] = cPos[0];
                ce.pos[1] = cPos[1];
                ce.pos[2] = cPos[2];
                ce.dist_m = VecDist3(ce.pos, playerPos);

                typedef uint32_t* (__thiscall* GetVehType_t)(void*);
                uint32_t* vtIdPtr = ((GetVehType_t)cvVt[0x44 / 4])(copVeh);
                ce.is_heli = (IsReadablePtr(vtIdPtr) && *vtIdPtr == heliTypeId) ? 1 : 0;
                if (ce.is_heli) heliPresent = 1;
            }
            copCount = outC;
            if (copCount > 0) inPursuit = 1;
        }

        // Live Roadblocks (0x0092FD5C, count @ 0x0092FD64)
        void** rbList = *(void***)0x0092FD5C;
        int rawRbs = *(int*)0x0092FD64;
        if (IsReadablePtr(rbList) && rawRbs > 0 && rawRbs < 64) {
            int outR = 0;
            for (int i = 0; i < rawRbs && outR < MW_MAX_ROADBLOCKS; ++i) {
                void* rb = rbList[i];
                if (!IsReadablePtr(rb)) continue;
                void** rbVt = *(void***)rb;
                typedef const float* (__thiscall* GetVec_t)(void*);
                const float* rPos = ((GetVec_t)rbVt[0x38 / 4])(rb);
                const float* rDir = ((GetVec_t)rbVt[0x3C / 4])(rb);
                if (!IsReadablePtr(rPos)) continue;

                MWRoadblockEntry& re = rbsBuf[outR++];
                re.pos[0] = rPos[0];
                re.pos[1] = rPos[1];
                re.pos[2] = rPos[2];
                if (IsReadablePtr(rDir)) {
                    re.dir[0] = rDir[0];
                    re.dir[1] = rDir[1];
                    re.dir[2] = rDir[2];
                }
                re.dist_m = VecDist3(re.pos, playerPos);
            }
            rbCount = outR;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }

    // Write snapshot cleanly to SHM
    g_shm->telemetry_seq++;
    MemoryBarrier();

    g_shm->last_tick_ms = nowMs;
    g_shm->in_game = (*(int*)0x008F86E0 != 0) ? 1 : 0;
    g_shm->is_paused = IsGamePaused() ? 1 : 0;
    g_shm->cop_speech_playing = copSpeech;

    g_shm->pos[0] = playerPos[0];
    g_shm->pos[1] = playerPos[1];
    g_shm->pos[2] = playerPos[2];
    g_shm->fwd[0] = playerFwd[0];
    g_shm->fwd[1] = playerFwd[1];
    g_shm->fwd[2] = playerFwd[2];
    g_shm->speed_kmh = speedKmh;
    g_shm->gear = gear;
    g_shm->has_nos = hasNos;
    g_shm->nos_capacity = nosCap;
    g_shm->nos_active = nosActive;
    g_shm->nos_state = nosState;
    g_shm->nos_recharge_rate = g_smoothedRechargeRate;
    g_shm->nos_eta_full_sec = etaSec;
    g_shm->cash = cash;
    g_shm->bounty = bounty;
    g_shm->district_name[0] = '\0';

    if (g_shm->gps_active != 0) {
        float gdx = g_shm->gps_target[0] - playerPos[0];
        float gdz = g_shm->gps_target[2] - playerPos[2];
        if (hypotf(gdx, gdz) < 35.0f) {
            __try {
                GPS_Disengage();
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
            g_shm->gps_active = 0;
            g_shm->gps_label[0] = '\0';
            LogMsg("MainThread: GPS target reached -> disengaged");
        }
    }

    g_shm->in_race = inRace;
    g_shm->player_rank = playerRank;
    g_shm->racer_count = racerCount;
    memcpy(g_shm->racers, racersBuf, sizeof(racersBuf));

    g_shm->in_pursuit = inPursuit;
    g_shm->heat_level = heatLevel;
    g_shm->is_evading = isEvading;
    g_shm->cooldown_progress = cooldownProg;
    g_shm->busted_progress = bustedProg;
    g_shm->cop_count = copCount;
    g_shm->heli_present = heliPresent;
    memcpy(g_shm->cops, copsBuf, sizeof(copsBuf));
    g_shm->roadblock_count = rbCount;
    memcpy(g_shm->roadblocks, rbsBuf, sizeof(rbsBuf));

    memcpy(g_shm->player_car_model, playerCarModel, sizeof(playerCarModel));
    memcpy(g_shm->player_rim_name, playerRimName, sizeof(playerRimName));
    memcpy(g_shm->player_upg, playerUpg, sizeof(playerUpg));
    g_shm->player_junkman_mask = playerJunkman;
    memcpy(g_shm->player_tire_damage, playerTireDmg, sizeof(playerTireDmg));
    g_shm->player_blown_tires = playerBlown;

    MemoryBarrier();
    g_shm->telemetry_seq++;

    if (!g_loggedFirstVehicleInfo && playerCarModel[0] != '\0') {
        g_loggedFirstVehicleInfo = true;
        LogMsg("Player vehicle: model=%s tires_lvl=%d rim=%s blown=%d",
            playerCarModel, (int)playerUpg[0], playerRimName, playerBlown);
    }

    if (!g_loggedFirstTelemetry) {
        g_loggedFirstTelemetry = true;
        LogMsg("Telemetry first frame captured OK (speed=%.1f km/h, hasNos=%d, heat=%.2f, cash=%d, bounty=%d, racers=%d, cops=%d)",
            speedKmh, hasNos, heatLevel, cash, bounty, racerCount, copCount);
    }
}

static void __fastcall Hook_LocalPlayerUpdateHUD(void* self, void* /*edx*/) {
    if (g_origUpdateHUD) {
        g_origUpdateHUD(self);
    }

    ProcessMainThreadCommands(self);

    DWORD now = GetTickCount();
    if (now - g_lastTelemetryMs >= 50) { // 20 Hz
        g_lastTelemetryMs = now;
        CollectTelemetry(self, now);
    }
}

} // namespace

bool InstallTelemetryHook() {
    g_origUpdateHUD = (LocalPlayerUpdateHUD_t)g_hookUpdateHUD.CreateTrampoline();
    // Install requires setting target & original first; let's install then create trampoline properly!
    if (g_origUpdateHUD) {
        VirtualFree((void*)g_origUpdateHUD, 0, MEM_RELEASE);
        g_origUpdateHUD = nullptr;
    }
    if (!g_hookUpdateHUD.Install(0x006EE490u, (void*)&Hook_LocalPlayerUpdateHUD, 7)) {
        LogMsg("Failed to install LocalPlayer::UpdateHUD hook!");
        return false;
    }
    g_origUpdateHUD = (LocalPlayerUpdateHUD_t)g_hookUpdateHUD.CreateTrampoline();
    LogMsg("Telemetry hook installed at 0x006EE490 (trampoline=0x%p)", g_origUpdateHUD);

    if (g_hookPfeTrax.Install(0x004F6EA0u, (void*)&Hook_PFEATraxUpdate, 5)) {
        g_origPfeTraxUpdate = (PFEATraxUpdate_t)g_hookPfeTrax.CreateTrampoline();
        LogMsg("EA Trax hook installed at 0x004F6EA0 (trampoline=0x%p)", g_origPfeTraxUpdate);
    } else {
        LogMsg("Warning: failed to install EA Trax hook at 0x004F6EA0");
    }

    return g_origUpdateHUD != nullptr;
}

void UninstallTelemetryHook() {
    g_hookPfeTrax.Uninstall();
    if (g_origPfeTraxUpdate) {
        VirtualFree((void*)g_origPfeTraxUpdate, 0, MEM_RELEASE);
        g_origPfeTraxUpdate = nullptr;
    }
    g_hookUpdateHUD.Uninstall();
    if (g_origUpdateHUD) {
        VirtualFree((void*)g_origUpdateHUD, 0, MEM_RELEASE);
        g_origUpdateHUD = nullptr;
    }
}
