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

struct ActiveVehicleHack {
    bool  active;
    void* sim;
    bool  is_cop;
    char  target_name[48];
    DWORD start_ms;
    DWORD end_ms;
    DWORD last_step_ms;
    DWORD cooldown_end_ms;
    DWORD last_pause_ms;
    bool  was_paused;
    float max_horiz_speed;
};

static ActiveVehicleHack g_hack = {};

static char ToLowerAscii(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static void ToUpperAsciiCopy(char* dst, size_t cap, const char* src) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    for (; src && src[i] && i + 1 < cap; ++i) {
        char c = src[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        dst[i] = c;
    }
    dst[i] = '\0';
}

static bool ContainsInsensitive(const char* haystack, const char* needle) {
    if (!haystack || !needle || !needle[0]) return false;
    for (size_t i = 0; haystack[i]; ++i) {
        size_t j = 0;
        while (needle[j] && haystack[i + j] && ToLowerAscii(haystack[i + j]) == ToLowerAscii(needle[j])) {
            ++j;
        }
        if (needle[j] == '\0') return true;
    }
    return false;
}

static void* GetPlayerSimable(void* localPlayer) {
    if (!IsReadablePtr(localPlayer)) return nullptr;
    __try {
        typedef void* (__thiscall* GetSimableFn)(void*);
        void* holder = (uint8_t*)localPlayer + 0x2C;
        void** vt = *(void***)holder;
        return ((GetSimableFn)vt[0x0C / 4])(holder);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

static bool IsHackTargetStillAlive(void* targetSim, bool isCop) {
    if (!IsReadablePtr(targetSim)) return false;
    __try {
        if (!isCop) {
            void* raceStatus = *(void**)0x0091E000;
            if (!IsReadablePtr(raceStatus)) return false;
            int rawCount = *(int*)((uint8_t*)raceStatus + 0x1958);
            if (rawCount <= 0 || rawCount > 16) return false;
            for (int i = 0; i < rawCount; ++i) {
                if (GetRacerElement(i + 1) == targetSim) {
                    return true;
                }
            }
            return false;
        } else {
            void** copList = *(void***)0x0092CE9C;
            int rawCops = *(int*)0x0092CEA4;
            if (!IsReadablePtr(copList) || rawCops <= 0 || rawCops >= 128) return false;
            for (int i = 0; i < rawCops; ++i) {
                void* copVeh = copList[i];
                if (!IsReadablePtr(copVeh)) continue;
                void** cvVt = *(void***)copVeh;
                typedef bool (__thiscall* IsActive_t)(void*);
                if (!((IsActive_t)cvVt[0x88 / 4])(copVeh)) continue;
                typedef void* (__thiscall* GetSim_t)(void*);
                if (((GetSim_t)cvVt[0x04 / 4])(copVeh) == targetSim) {
                    return true;
                }
            }
            return false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static void ApplyEmergencyBrakeFrame(void* targetSim, float dtSec, float& ioMaxHorizSpeed) {
    if (!IsReadablePtr(targetSim)) return;
    __try {
        void* veh = nullptr;
        if (FindIVehicle(targetSim, &veh) && IsReadablePtr(veh)) {
            void** vehVt = *(void***)veh;
            typedef void (__thiscall* ForceStopOn_t)(void*, uint32_t);
            ((ForceStopOn_t)vehVt[0xA0 / 4])(veh, 0x03u); // FORCESTOP_GAS | FORCESTOP_BRAKE
        }

        void* comObj = *(void**)((uint8_t*)targetSim + 4);
        void* inputIf = IsReadablePtr(comObj) ? COM_Find(comObj, (void*)0x00403F90) : nullptr;
        if (IsReadablePtr(inputIf)) {
            void** inVt = *(void***)inputIf;
            typedef void (__thiscall* SetControl_t)(void*, float);
            ((SetControl_t)inVt[0x18 / 4])(inputIf, 0.0f); // SetControlGas(0)
            ((SetControl_t)inVt[0x1C / 4])(inputIf, 1.0f); // SetControlBrake(1)
            ((SetControl_t)inVt[0x24 / 4])(inputIf, 1.0f); // SetControlHandBrake(1)
        }

        void** simVt = *(void***)targetSim;
        typedef void* (__thiscall* GetRB_t)(void*);
        void* rb = ((GetRB_t)simVt[0x54 / 4])(targetSim);
        if (IsReadablePtr(rb)) {
            void** rbVt = *(void***)rb;
            typedef const float* (__thiscall* GetVel_t)(void*);
            typedef void (__thiscall* SetVel_t)(void*, const float*);
            const float* curVel = ((GetVel_t)rbVt[0x24 / 4])(rb);
            if (IsReadablePtr(curVel)) {
                float vx = curVel[0];
                float vy = curVel[1];
                float vz = curVel[2];
                float horiz = hypotf(vx, vz);

                if (ioMaxHorizSpeed < 0.0f) {
                    ioMaxHorizSpeed = horiz;
                }
                ioMaxHorizSpeed -= 22.0f * dtSec; // ~2.2G realistic hard emergency braking
                if (ioMaxHorizSpeed < 0.0f) ioMaxHorizSpeed = 0.0f;

                float targetHoriz = (horiz < ioMaxHorizSpeed) ? horiz : ioMaxHorizSpeed;
                if (targetHoriz < 0.8f) targetHoriz = 0.0f;

                if (horiz > 1e-4f) {
                    float scale = targetHoriz / horiz;
                    float nextVel[4] = { vx * scale, vy, vz * scale, 0.0f };
                    ((SetVel_t)rbVt[0x60 / 4])(rb, nextVel);
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void ReleaseVehicleHack(void* targetSim, bool isCop) {
    if (!IsHackTargetStillAlive(targetSim, isCop)) return;
    __try {
        void* veh = nullptr;
        if (FindIVehicle(targetSim, &veh) && IsReadablePtr(veh)) {
            void** vehVt = *(void***)veh;
            typedef void (__thiscall* ForceStopOff_t)(void*, uint32_t);
            ((ForceStopOff_t)vehVt[0xA4 / 4])(veh, 0x03u);
        }

        void* comObj = *(void**)((uint8_t*)targetSim + 4);
        void* inputIf = IsReadablePtr(comObj) ? COM_Find(comObj, (void*)0x00403F90) : nullptr;
        if (IsReadablePtr(inputIf)) {
            void** inVt = *(void***)inputIf;
            typedef void (__thiscall* SetControl_t)(void*, float);
            ((SetControl_t)inVt[0x1C / 4])(inputIf, 0.0f);
            ((SetControl_t)inVt[0x24 / 4])(inputIf, 0.0f);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static bool ResolveHackTarget(
    void* playerSim,
    int32_t targetKind,
    const char* targetQuery,
    void** outSim,
    bool* outIsCop,
    char* outName,
    size_t outNameCap
) {
    if (outSim) *outSim = nullptr;
    if (outIsCop) *outIsCop = false;
    if (outName && outNameCap > 0) outName[0] = '\0';

    float playerPos[3] = { g_shm ? g_shm->pos[0] : 0.0f, g_shm ? g_shm->pos[1] : 0.0f, g_shm ? g_shm->pos[2] : 0.0f };
    float playerFwd[3] = { g_shm ? g_shm->fwd[0] : 0.0f, g_shm ? g_shm->fwd[1] : 0.0f, g_shm ? g_shm->fwd[2] : 1.0f };
    bool havePlayerPos = false;
    if (IsReadablePtr(playerSim)) {
        __try {
            typedef const float* (__thiscall* GetPosFn)(void*);
            typedef void* (__thiscall* GetRB_t)(void*);
            void** simVt = *(void***)playerSim;
            const float* pp = ((GetPosFn)simVt[0x60 / 4])(playerSim);
            if (IsReadablePtr(pp)) {
                playerPos[0] = pp[0]; playerPos[1] = pp[1]; playerPos[2] = pp[2];
                havePlayerPos = true;
            }
            void* rb = ((GetRB_t)simVt[0x54 / 4])(playerSim);
            if (IsReadablePtr(rb)) {
                typedef void (__thiscall* GetFwd_t)(void*, float*);
                float f4[4] = { 0, 0, 1, 0 };
                ((GetFwd_t)(*(void***)rb)[0x34 / 4])(rb, f4);
                playerFwd[0] = f4[0]; playerFwd[1] = f4[1]; playerFwd[2] = f4[2];
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }

    auto tryPickCop = [&]() -> bool {
        __try {
            void** copList = *(void***)0x0092CE9C;
            int rawCops = *(int*)0x0092CEA4;
            uint32_t heliTypeId = *(uint32_t*)0x0092C4F4;
            if (!IsReadablePtr(copList) || rawCops <= 0 || rawCops >= 128) return false;
            void* bestSim = nullptr;
            float bestDist = 1e9f;
            for (int i = 0; i < rawCops; ++i) {
                void* copVeh = copList[i];
                if (!IsReadablePtr(copVeh)) continue;
                void** cvVt = *(void***)copVeh;
                typedef bool (__thiscall* IsActive_t)(void*);
                if (!((IsActive_t)cvVt[0x88 / 4])(copVeh)) continue;
                typedef uint32_t* (__thiscall* GetVehType_t)(void*);
                uint32_t* vtIdPtr = ((GetVehType_t)cvVt[0x44 / 4])(copVeh);
                if (IsReadablePtr(vtIdPtr) && *vtIdPtr == heliTypeId) continue;
                typedef void* (__thiscall* GetSim_t)(void*);
                void* cSim = ((GetSim_t)cvVt[0x04 / 4])(copVeh);
                if (!IsReadablePtr(cSim) || cSim == playerSim) continue;
                float d = 100.0f;
                typedef const float* (__thiscall* GetPosFn)(void*);
                const float* cPos = ((GetPosFn)(*(void***)cSim)[0x60 / 4])(cSim);
                if (IsReadablePtr(cPos) && havePlayerPos) {
                    float dx = cPos[0] - playerPos[0];
                    float dy = cPos[1] - playerPos[1];
                    float dz = cPos[2] - playerPos[2];
                    d = sqrtf(dx * dx + dy * dy + dz * dz);
                }
                if (d < bestDist) {
                    bestDist = d;
                    bestSim = cSim;
                }
            }
            if (bestSim) {
                if (outSim) *outSim = bestSim;
                if (outIsCop) *outIsCop = true;
                if (outName && outNameCap > 0) {
                    strcpy_s(outName, outNameCap, (g_cfg.language_id == MW_LANG_ENGLISH) ? "POLICE" : "POLISI");
                }
                return true;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
        return false;
    };

    if (targetKind == -2) {
        return tryPickCop();
    }

    __try {
        void* raceStatus = *(void**)0x0091E000;
        if (IsReadablePtr(raceStatus)) {
            int rawCount = *(int*)((uint8_t*)raceStatus + 0x1958);
            if (rawCount > 0 && rawCount <= 16) {
                void* rankSim = nullptr;
                char rankName[48] = {};
                void* nameSim = nullptr;
                char matchName[48] = {};
                void* aheadSim = nullptr;
                char aheadName[48] = {};
                float bestAheadDist = 1e9f;
                void* closeSim = nullptr;
                char closeName[48] = {};
                float bestCloseDist = 1e9f;

                for (int i = 0; i < rawCount; ++i) {
                    uint8_t* rInfo = (uint8_t*)raceStatus + 0x18 + i * 0x194;
                    int rank = *(int*)(rInfo + 0x10);
                    void* rSim = GetRacerElement(i + 1);
                    if (!IsReadablePtr(rSim) || rSim == playerSim) continue;

                    char rName[48] = {};
                    const char* namePtr = *(const char**)(rInfo + 0x08);
                    SafeCopyCStr(rName, sizeof(rName), namePtr);
                    if (rName[0] == '\0') {
                        sprintf_s(rName, "Rival #%d", rank > 0 ? rank : (i + 1));
                    }

                    char modelName[32] = {};
                    void* veh = nullptr;
                    if (FindIVehicle(rSim, &veh) && IsReadablePtr(veh)) {
                        typedef const char* (__thiscall* GetVehName_t)(void*);
                        SafeCopyCStr(modelName, sizeof(modelName), ((GetVehName_t)(*(void***)veh)[0x4C / 4])(veh));
                    }

                    float dist3 = 9999.0f;
                    float signedAhead = 0.0f;
                    const float* rPos = ((const float* (__thiscall*)(void*))(*(void***)rSim)[0x60 / 4])(rSim);
                    if (IsReadablePtr(rPos)) {
                        float dx = rPos[0] - playerPos[0];
                        float dy = rPos[1] - playerPos[1];
                        float dz = rPos[2] - playerPos[2];
                        dist3 = sqrtf(dx * dx + dy * dy + dz * dz);
                        signedAhead = dx * playerFwd[0] + dy * playerFwd[1] + dz * playerFwd[2];
                    }

                    if (targetKind > 0 && rank == targetKind && !rankSim) {
                        rankSim = rSim;
                        strcpy_s(rankName, rName);
                    }
                    if (targetKind == 0 && targetQuery && targetQuery[0] && !nameSim) {
                        if (ContainsInsensitive(rName, targetQuery) || ContainsInsensitive(modelName, targetQuery)) {
                            nameSim = rSim;
                            strcpy_s(matchName, rName);
                        }
                    }
                    if (signedAhead > 0.0f && dist3 < bestAheadDist) {
                        bestAheadDist = dist3;
                        aheadSim = rSim;
                        strcpy_s(aheadName, rName);
                    }
                    if (dist3 < bestCloseDist) {
                        bestCloseDist = dist3;
                        closeSim = rSim;
                        strcpy_s(closeName, rName);
                    }
                }

                void* picked = nullptr;
                const char* pickedName = nullptr;
                if (targetKind > 0 && rankSim) {
                    picked = rankSim; pickedName = rankName;
                } else if (targetKind == 0 && nameSim) {
                    picked = nameSim; pickedName = matchName;
                } else if (aheadSim) {
                    picked = aheadSim; pickedName = aheadName;
                } else if (closeSim) {
                    picked = closeSim; pickedName = closeName;
                }

                if (picked) {
                    if (outSim) *outSim = picked;
                    if (outIsCop) *outIsCop = false;
                    if (outName && outNameCap > 0) strcpy_s(outName, outNameCap, pickedName);
                    return true;
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }

    return tryPickCop();
}

static void UpdateActiveVehicleHack(DWORD now) {
    if (!g_shm) return;

    bool paused = IsGamePaused();
    if (paused) {
        if (!g_hack.was_paused) {
            g_hack.was_paused = true;
            g_hack.last_pause_ms = now;
        }
        return;
    } else if (g_hack.was_paused) {
        DWORD pausedDur = now - g_hack.last_pause_ms;
        if (g_hack.active) {
            g_hack.end_ms += pausedDur;
            g_hack.last_step_ms += pausedDur;
        }
        if (g_hack.cooldown_end_ms > g_hack.last_pause_ms) {
            g_hack.cooldown_end_ms += pausedDur;
        }
        g_hack.was_paused = false;
    }

    if (g_hack.active) {
        if (!IsHackTargetStillAlive(g_hack.sim, g_hack.is_cop) || now >= g_hack.end_ms) {
            ReleaseVehicleHack(g_hack.sim, g_hack.is_cop);
            g_hack.active = false;
            g_hack.sim = nullptr;
            g_shm->hack_active = 0;
            g_shm->hack_remaining_sec = 0.0f;
            LogMsg("MainThread: ECU hack released for [%s]", g_hack.target_name);
        } else {
            float dt = (now > g_hack.last_step_ms) ? (float)(now - g_hack.last_step_ms) * 0.001f : 0.016f;
            if (dt > 0.05f) dt = 0.05f;
            g_hack.last_step_ms = now;
            ApplyEmergencyBrakeFrame(g_hack.sim, dt, g_hack.max_horiz_speed);
            g_shm->hack_active = 1;
            g_shm->hack_remaining_sec = (float)(g_hack.end_ms - now) * 0.001f;
        }
    } else {
        g_shm->hack_active = 0;
        g_shm->hack_remaining_sec = 0.0f;
    }

    if (g_hack.cooldown_end_ms > now) {
        g_shm->hack_cooldown_sec = (float)(g_hack.cooldown_end_ms - now) * 0.001f;
    } else {
        g_shm->hack_cooldown_sec = 0.0f;
    }
}

struct ActiveOverclock {
    bool  active;
    DWORD end_ms;
    DWORD last_step_ms;
    DWORD cooldown_end_ms;
    DWORD last_pause_ms;
    bool  was_paused;
    float cap_speed_mps;
};

struct SlipstreamState {
    float charge;
    int32_t mode; // 0=off, 1=drafting, 2=slingshot
    DWORD last_step_ms;
    DWORD slingshot_end_ms;
    DWORD slingshot_cooldown_end_ms;
    DWORD last_pause_ms;
    bool  was_paused;
    float slingshot_cap_mps;
    char  target_name[32];
    float target_dist_m;
};

static ActiveOverclock g_overclock = {};
static SlipstreamState g_slip = {};

static float ApplyForwardSpeedDelta(void* sim, float addMps, float capMps) {
    if (!IsReadablePtr(sim)) return 0.0f;
    __try {
        void** simVt = *(void***)sim;
        typedef void* (__thiscall* GetRB_t)(void*);
        void* rb = ((GetRB_t)simVt[0x54 / 4])(sim);
        if (!IsReadablePtr(rb)) return 0.0f;

        void** rbVt = *(void***)rb;
        typedef const float* (__thiscall* GetVel_t)(void*);
        typedef void (__thiscall* SetVel_t)(void*, const float*);
        typedef void (__thiscall* GetFwd_t)(void*, float*);

        const float* curVel = ((GetVel_t)rbVt[0x24 / 4])(rb);
        if (!IsReadablePtr(curVel)) return 0.0f;

        float fwd[4] = { 0, 0, 1, 0 };
        ((GetFwd_t)rbVt[0x34 / 4])(rb, fwd);
        float flen = hypotf(fwd[0], fwd[2]);
        if (flen < 1e-4f) return 0.0f;
        float fx = fwd[0] / flen;
        float fz = fwd[2] / flen;

        float vx = curVel[0];
        float vy = curVel[1];
        float vz = curVel[2];
        float forwardProj = vx * fx + vz * fz;
        float horiz = hypotf(vx, vz);

        // Only assist when driving forward above 50 km/h (avoid reversing/crash glitches)
        if (addMps > 0.0f && forwardProj > 13.8f && horiz < capMps) {
            float targetHoriz = horiz + addMps;
            if (targetHoriz > capMps) targetHoriz = capMps;
            float delta = targetHoriz - horiz;
            if (delta > 0.0f) {
                float nextVel[4] = { vx + fx * delta, vy, vz + fz * delta, 0.0f };
                ((SetVel_t)rbVt[0x60 / 4])(rb, nextVel);
                return targetHoriz;
            }
        }
        return horiz;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0.0f;
    }
}

static bool TryChargePlayerNOS(void* sim, float delta) {
    if (!IsReadablePtr(sim)) return false;
    __try {
        void* engine = nullptr;
        if (FindIEngine(sim, &engine) && IsReadablePtr(engine)) {
            typedef bool (__thiscall* HasNos_t)(void*);
            typedef void (__thiscall* ChargeNos_t)(void*, float);
            void** engVt = *(void***)engine;
            if (((HasNos_t)engVt[0x2C / 4])(engine)) {
                ((ChargeNos_t)engVt[0x30 / 4])(engine, delta);
                return true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

static void UpdateActiveOverclock(void* localPlayer, DWORD now) {
    if (!g_shm) return;
    bool paused = IsGamePaused();
    if (paused) {
        if (!g_overclock.was_paused) {
            g_overclock.was_paused = true;
            g_overclock.last_pause_ms = now;
        }
        return;
    } else if (g_overclock.was_paused) {
        DWORD pausedDur = now - g_overclock.last_pause_ms;
        if (g_overclock.active) {
            g_overclock.end_ms += pausedDur;
            g_overclock.last_step_ms += pausedDur;
        }
        if (g_overclock.cooldown_end_ms > g_overclock.last_pause_ms) {
            g_overclock.cooldown_end_ms += pausedDur;
        }
        g_overclock.was_paused = false;
    }

    if (g_overclock.active) {
        void* playerSim = GetPlayerSimable(localPlayer);
        if (!IsReadablePtr(playerSim) || now >= g_overclock.end_ms) {
            g_overclock.active = false;
            g_shm->overclock_active = 0;
            g_shm->overclock_remaining_sec = 0.0f;
            LogMsg("MainThread: Overclock Nitro overboost ended");
        } else {
            float dt = (now > g_overclock.last_step_ms) ? (float)(now - g_overclock.last_step_ms) * 0.001f : 0.016f;
            if (dt > 0.05f) dt = 0.05f;
            g_overclock.last_step_ms = now;
            ApplyForwardSpeedDelta(playerSim, 5.5f * dt, g_overclock.cap_speed_mps);
            g_shm->overclock_active = 1;
            g_shm->overclock_remaining_sec = (float)(g_overclock.end_ms - now) * 0.001f;
        }
    } else {
        g_shm->overclock_active = 0;
        g_shm->overclock_remaining_sec = 0.0f;
    }

    if (g_overclock.cooldown_end_ms > now) {
        g_shm->overclock_cooldown_sec = (float)(g_overclock.cooldown_end_ms - now) * 0.001f;
    } else {
        g_shm->overclock_cooldown_sec = 0.0f;
    }
}

static void UpdateSlipstreamAssist(void* localPlayer, DWORD now) {
    if (!g_shm) return;
    bool paused = IsGamePaused();
    if (paused) {
        if (!g_slip.was_paused) {
            g_slip.was_paused = true;
            g_slip.last_pause_ms = now;
        }
        return;
    } else if (g_slip.was_paused) {
        DWORD pausedDur = now - g_slip.last_pause_ms;
        g_slip.last_step_ms += pausedDur;
        if (g_slip.mode == 2) g_slip.slingshot_end_ms += pausedDur;
        if (g_slip.slingshot_cooldown_end_ms > g_slip.last_pause_ms) {
            g_slip.slingshot_cooldown_end_ms += pausedDur;
        }
        g_slip.was_paused = false;
    }

    float dt = (g_slip.last_step_ms > 0 && now > g_slip.last_step_ms) ? (float)(now - g_slip.last_step_ms) * 0.001f : 0.016f;
    if (dt > 0.05f) dt = 0.05f;
    g_slip.last_step_ms = now;

    void* playerSim = GetPlayerSimable(localPlayer);
    if (!IsReadablePtr(playerSim) || g_shm->in_race == 0 || g_shm->in_game == 0) {
        g_slip.charge = 0.0f;
        g_slip.mode = 0;
        g_slip.target_name[0] = '\0';
        g_slip.target_dist_m = 0.0f;
        g_shm->slipstream_active = 0;
        g_shm->slipstream_charge = 0.0f;
        g_shm->slipstream_dist_m = 0.0f;
        g_shm->slipstream_target[0] = '\0';
        return;
    }

    float playerPos[3] = { 0, 0, 0 };
    float fx = 0.0f, fz = 1.0f;
    float speedMps = 0.0f;
    __try {
        void** simVt = *(void***)playerSim;
        const float* pPos = ((const float* (__thiscall*)(void*))simVt[0x60 / 4])(playerSim);
        if (IsReadablePtr(pPos)) {
            playerPos[0] = pPos[0]; playerPos[1] = pPos[1]; playerPos[2] = pPos[2];
        }
        void* rb = ((void* (__thiscall*)(void*))simVt[0x54 / 4])(playerSim);
        if (IsReadablePtr(rb)) {
            float fwd[4] = { 0, 0, 1, 0 };
            ((void (__thiscall*)(void*, float*))(*(void***)rb)[0x34 / 4])(rb, fwd);
            float flen = hypotf(fwd[0], fwd[2]);
            if (flen > 1e-4f) {
                fx = fwd[0] / flen;
                fz = fwd[2] / flen;
            }
            speedMps = ((float (__thiscall*)(void*))(*(void***)rb)[0x2C / 4])(rb);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }

    // Active 1.8s Slingshot Surge after 100% draft charge
    if (g_slip.mode == 2) {
        if (now < g_slip.slingshot_end_ms) {
            ApplyForwardSpeedDelta(playerSim, 4.2f * dt, g_slip.slingshot_cap_mps);
            g_shm->slipstream_active = 2;
            g_shm->slipstream_charge = 1.0f;
            return;
        }
        g_slip.mode = 0;
        g_slip.charge = 0.0f;
    }

    bool draftingNow = false;
    char bestName[32] = {};
    float bestAhead = 999.0f;

    if (speedMps >= 30.5f) { // requires >= 110 km/h
        __try {
            void* raceStatus = *(void**)0x0091E000;
            if (IsReadablePtr(raceStatus)) {
                int rawCount = *(int*)((uint8_t*)raceStatus + 0x1958);
                if (rawCount > 0 && rawCount <= 16) {
                    for (int i = 0; i < rawCount; ++i) {
                        void* rSim = GetRacerElement(i + 1);
                        if (!IsReadablePtr(rSim) || rSim == playerSim) continue;
                        if (GetSimableSpeedKmh(rSim) < 90.0f) continue;

                        const float* rPos = ((const float* (__thiscall*)(void*))(*(void***)rSim)[0x60 / 4])(rSim);
                        if (!IsReadablePtr(rPos)) continue;
                        float dx = rPos[0] - playerPos[0];
                        float dz = rPos[2] - playerPos[2];
                        float ahead = dx * fx + dz * fz;
                        float lat = fabsf(dx * (-fz) + dz * fx);

                        // Skill window: 5m..36m ahead and tightly aligned within 3.6m lane width
                        if (ahead >= 5.0f && ahead <= 36.0f && lat <= 3.6f && ahead < bestAhead) {
                            bestAhead = ahead;
                            draftingNow = true;
                            uint8_t* rInfo = (uint8_t*)raceStatus + 0x18 + i * 0x194;
                            SafeCopyCStr(bestName, sizeof(bestName), *(const char**)(rInfo + 0x08));
                            if (bestName[0] == '\0') strcpy_s(bestName, "Rival");
                        }
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }

    if (draftingNow) {
        g_slip.charge += dt / 2.2f; // 2.2s alignment to reach full Slingshot
        if (g_slip.charge > 1.0f) g_slip.charge = 1.0f;
        g_slip.mode = 1;
        strcpy_s(g_slip.target_name, bestName);
        g_slip.target_dist_m = bestAhead;

        // Subtle realistic aerodynamic pull during drafting
        ApplyForwardSpeedDelta(playerSim, 1.6f * g_slip.charge * dt, 97.2f); // <= 350 km/h

        if (g_slip.charge >= 1.0f && now >= g_slip.slingshot_cooldown_end_ms) {
            g_slip.mode = 2;
            g_slip.slingshot_end_ms = now + 1800u;
            g_slip.slingshot_cooldown_end_ms = now + 8000u;
            g_slip.slingshot_cap_mps = speedMps + 8.3f;
            if (g_slip.slingshot_cap_mps > 102.7f) g_slip.slingshot_cap_mps = 102.7f; // max +30 km/h delta, cap 370 km/h
            TryChargePlayerNOS(playerSim, 0.08f); // +8% NOS skill bonus
            g_shm->slipstream_slingshot_seq++;
            ShowNativeHudBanner(localPlayer,
                (g_cfg.language_id == MW_LANG_ENGLISH) ? "SLINGSHOT ACTIVE! OVERTAKE NOW!" : "SLINGSHOT AKTIF! SALIP SEKARANG!");
            LogMsg("MainThread: Slipstream Slingshot triggered behind [%s] (%.1fm)", bestName, bestAhead);
        }
    } else {
        g_slip.charge -= 0.75f * dt;
        if (g_slip.charge <= 0.0f) {
            g_slip.charge = 0.0f;
            g_slip.mode = 0;
            g_slip.target_name[0] = '\0';
            g_slip.target_dist_m = 0.0f;
        }
    }

    g_shm->slipstream_active = g_slip.mode;
    g_shm->slipstream_charge = g_slip.charge;
    g_shm->slipstream_dist_m = g_slip.target_dist_m;
    memcpy(g_shm->slipstream_target, g_slip.target_name, sizeof(g_shm->slipstream_target));
}

struct ActiveFriendAmbush {
    bool  active;
    void* friend_sim;
    void* target_sim;
    bool  target_is_cop;
    char  friend_label[24];
    char  target_name[48];
    DWORD start_ms;
    DWORD end_ms;
    DWORD last_step_ms;
    DWORD cooldown_end_ms;
    DWORD last_pause_ms;
    bool  was_paused;
};

static ActiveFriendAmbush g_ambush = {};

static bool IsTrafficSimStillAlive(void* targetSim) {
    if (!IsReadablePtr(targetSim)) return false;
    __try {
        void** trafficList = *(void***)0x0092CEFC;
        int rawTraffic = *(int*)0x0092CF04;
        if (!IsReadablePtr(trafficList) || rawTraffic <= 0 || rawTraffic >= 128) return false;
        for (int i = 0; i < rawTraffic; ++i) {
            void* veh = trafficList[i];
            if (!IsReadablePtr(veh)) continue;
            void** vVt = *(void***)veh;
            typedef bool (__thiscall* IsActive_t)(void*);
            if (!((IsActive_t)vVt[0x88 / 4])(veh)) continue;
            typedef void* (__thiscall* GetSim_t)(void*);
            if (((GetSim_t)vVt[0x04 / 4])(veh) == targetSim) {
                return true;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

static void FormatTrafficCarLabel(const char* rawModel, char* out, size_t cap) {
    if (!out || cap == 0) return;
    if (!rawModel || !rawModel[0]) {
        strcpy_s(out, cap, "STREET CAR");
        return;
    }
    if (ContainsInsensitive(rawModel, "suv")) strcpy_s(out, cap, "SUV");
    else if (ContainsInsensitive(rawModel, "mini")) strcpy_s(out, cap, "MINIVAN");
    else if (ContainsInsensitive(rawModel, "news")) strcpy_s(out, cap, "NEWS VAN");
    else if (ContainsInsensitive(rawModel, "van")) strcpy_s(out, cap, "VAN");
    else if (ContainsInsensitive(rawModel, "semi") || ContainsInsensitive(rawModel, "truck") || ContainsInsensitive(rawModel, "dump") || ContainsInsensitive(rawModel, "cem")) strcpy_s(out, cap, "TRUK");
    else if (ContainsInsensitive(rawModel, "pizza")) strcpy_s(out, cap, "PIZZA CAR");
    else if (ContainsInsensitive(rawModel, "pickup") || ContainsInsensitive(rawModel, "4x4")) strcpy_s(out, cap, "PICKUP");
    else if (ContainsInsensitive(rawModel, "taxi")) strcpy_s(out, cap, "TAXI");
    else if (ContainsInsensitive(rawModel, "coupe") || ContainsInsensitive(rawModel, "sport")) strcpy_s(out, cap, "COUPE");
    else if (ContainsInsensitive(rawModel, "4d") || ContainsInsensitive(rawModel, "sedan")) strcpy_s(out, cap, "SEDAN");
    else strcpy_s(out, cap, "STREET CAR");
}

static void SetRigidBodyYaw(void* rb, float dirX, float dirZ) {
    float len = hypotf(dirX, dirZ);
    if (len < 1e-4f || !IsReadablePtr(rb)) return;
    float fx = dirX / len;
    float fz = dirZ / len;
    float mat[16] = {
         fz,  0.0f, -fx,  0.0f, // Row 0: Right = Cross(Up, Fwd)
        0.0f, 1.0f, 0.0f, 0.0f, // Row 1: Up
         fx,  0.0f,  fz,  0.0f, // Row 2: Forward
        0.0f, 0.0f, 0.0f, 1.0f,
    };
    void** rbVt = *(void***)rb;
    typedef void (__thiscall* SetOrient_t)(void*, const float*);
    ((SetOrient_t)rbVt[0x70 / 4])(rb, mat);
}

static bool PickRandomTrafficFriend(
    void* playerSim,
    void* targetSim,
    const float* playerPos,
    void** outFriendSim,
    char* outLabel,
    size_t outLabelCap
) {
    if (outFriendSim) *outFriendSim = nullptr;
    if (outLabel && outLabelCap > 0) outLabel[0] = '\0';

    struct Cand { void* sim; char label[24]; };
    Cand farCands[64] = {};
    int farCount = 0;
    Cand anyCands[64] = {};
    int anyCount = 0;

    __try {
        void** trafficList = *(void***)0x0092CEFC;
        int rawTraffic = *(int*)0x0092CF04;
        if (!IsReadablePtr(trafficList) || rawTraffic <= 0 || rawTraffic >= 128) return false;
        for (int i = 0; i < rawTraffic; ++i) {
            void* veh = trafficList[i];
            if (!IsReadablePtr(veh)) continue;
            void** vVt = *(void***)veh;
            typedef bool (__thiscall* IsActive_t)(void*);
            if (!((IsActive_t)vVt[0x88 / 4])(veh)) continue;

            typedef void* (__thiscall* GetSim_t)(void*);
            void* tSim = ((GetSim_t)vVt[0x04 / 4])(veh);
            if (!IsReadablePtr(tSim) || tSim == playerSim || tSim == targetSim) continue;
            if (g_hack.active && tSim == g_hack.sim) continue;

            typedef const char* (__thiscall* GetVehName_t)(void*);
            char rawModel[32] = {};
            SafeCopyCStr(rawModel, sizeof(rawModel), ((GetVehName_t)vVt[0x4C / 4])(veh));
            char lbl[24] = {};
            FormatTrafficCarLabel(rawModel, lbl, sizeof(lbl));

            float distToPlayer = 100.0f;
            const float* tPos = ((const float* (__thiscall*)(void*))(*(void***)tSim)[0x60 / 4])(tSim);
            if (IsReadablePtr(tPos) && playerPos) {
                float dx = tPos[0] - playerPos[0];
                float dz = tPos[2] - playerPos[2];
                distToPlayer = hypotf(dx, dz);
            }

            if (anyCount < 64) {
                anyCands[anyCount].sim = tSim;
                strcpy_s(anyCands[anyCount].label, lbl);
                anyCount++;
            }
            if (distToPlayer > 35.0f && farCount < 64) {
                farCands[farCount].sim = tSim;
                strcpy_s(farCands[farCount].label, lbl);
                farCount++;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }

    Cand* pool = (farCount > 0) ? farCands : anyCands;
    int poolCount = (farCount > 0) ? farCount : anyCount;
    if (poolCount <= 0) return false;

    DWORD seed = GetTickCount();
    int pick = (int)((seed ^ (seed >> 4) ^ (DWORD)(poolCount * 7)) % (DWORD)poolCount);
    if (outFriendSim) *outFriendSim = pool[pick].sim;
    if (outLabel && outLabelCap > 0) strcpy_s(outLabel, outLabelCap, pool[pick].label);
    return true;
}

static void PositionFriendForAmbush(void* friendSim, void* targetSim, const float* playerPos) {
    if (!IsReadablePtr(friendSim) || !IsReadablePtr(targetSim)) return;
    __try {
        void** tVt = *(void***)targetSim;
        const float* tPos = ((const float* (__thiscall*)(void*))tVt[0x60 / 4])(targetSim);
        void* tRb = ((void* (__thiscall*)(void*))tVt[0x54 / 4])(targetSim);
        if (!IsReadablePtr(tPos) || !IsReadablePtr(tRb)) return;

        float tFwd[4] = { 0, 0, 1, 0 };
        ((void (__thiscall*)(void*, float*))(*(void***)tRb)[0x34 / 4])(tRb, tFwd);
        float flen = hypotf(tFwd[0], tFwd[2]);
        float fx = (flen > 1e-4f) ? (tFwd[0] / flen) : 0.0f;
        float fz = (flen > 1e-4f) ? (tFwd[2] / flen) : 1.0f;
        float rx = fz;
        float rz = -fx;

        float sideSign = (GetTickCount() & 1u) ? 1.0f : -1.0f;
        float aheadDist = 44.0f;
        float spawnPos[4] = {
            tPos[0] + fx * aheadDist + rx * (6.5f * sideSign),
            tPos[1] + 0.35f,
            tPos[2] + fz * aheadDist + rz * (6.5f * sideSign),
            1.0f
        };

        if (playerPos) {
            float pd = hypotf(spawnPos[0] - playerPos[0], spawnPos[2] - playerPos[2]);
            if (pd < 22.0f) {
                spawnPos[0] += fx * 24.0f;
                spawnPos[2] += fz * 24.0f;
            }
        }

        float tSpeed = ((float (__thiscall*)(void*))(*(void***)tRb)[0x2C / 4])(tRb);
        float lead = (tSpeed * 0.45f < 20.0f) ? (tSpeed * 0.45f) : 20.0f;
        float aimX = tPos[0] + fx * lead;
        float aimZ = tPos[2] + fz * lead;
        float dx = aimX - spawnPos[0];
        float dz = aimZ - spawnPos[2];
        float dlen = hypotf(dx, dz);
        float dxu = (dlen > 1e-4f) ? (dx / dlen) : -fx;
        float dzu = (dlen > 1e-4f) ? (dz / dlen) : -fz;

        void** fVt = *(void***)friendSim;
        void* fRb = ((void* (__thiscall*)(void*))fVt[0x54 / 4])(friendSim);
        if (!IsReadablePtr(fRb)) return;
        void** rbVt = *(void***)fRb;
        typedef void (__thiscall* SetVec_t)(void*, const float*);

        ((SetVec_t)rbVt[0x5C / 4])(fRb, spawnPos); // SetPosition
        SetRigidBodyYaw(fRb, dxu, dzu);
        float zeroAng[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        ((SetVec_t)rbVt[0x64 / 4])(fRb, zeroAng); // SetAngularVelocity
        float initVel[4] = { dxu * 32.0f, 0.0f, dzu * 32.0f, 0.0f };
        ((SetVec_t)rbVt[0x60 / 4])(fRb, initVel); // SetLinearVelocity (~115 km/h entry)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void ReleaseFriendControls(void* friendSim) {
    if (!IsTrafficSimStillAlive(friendSim)) return;
    __try {
        void* comObj = *(void**)((uint8_t*)friendSim + 4);
        void* inputIf = IsReadablePtr(comObj) ? COM_Find(comObj, (void*)0x00403F90) : nullptr;
        if (IsReadablePtr(inputIf)) {
            void** inVt = *(void***)inputIf;
            typedef void (__thiscall* SetControl_t)(void*, float);
            ((SetControl_t)inVt[0x18 / 4])(inputIf, 0.0f);
            ((SetControl_t)inVt[0x1C / 4])(inputIf, 0.0f);
            ((SetControl_t)inVt[0x24 / 4])(inputIf, 0.0f);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static float VecDist3(const float* a, const float* b) {
    float dx = a[0] - b[0];
    float dy = a[1] - b[1];
    float dz = a[2] - b[2];
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static void UpdateActiveAmbush(void* localPlayer, DWORD now) {
    if (!g_shm) return;
    bool paused = IsGamePaused();
    if (paused) {
        if (!g_ambush.was_paused) {
            g_ambush.was_paused = true;
            g_ambush.last_pause_ms = now;
        }
        return;
    } else if (g_ambush.was_paused) {
        DWORD pausedDur = now - g_ambush.last_pause_ms;
        if (g_ambush.active) {
            g_ambush.start_ms += pausedDur;
            g_ambush.end_ms += pausedDur;
            g_ambush.last_step_ms += pausedDur;
        }
        if (g_ambush.cooldown_end_ms > g_ambush.last_pause_ms) {
            g_ambush.cooldown_end_ms += pausedDur;
        }
        g_ambush.was_paused = false;
    }

    if (g_ambush.active) {
        if (!IsTrafficSimStillAlive(g_ambush.friend_sim) || !IsHackTargetStillAlive(g_ambush.target_sim, g_ambush.target_is_cop)) {
            ReleaseFriendControls(g_ambush.friend_sim);
            g_ambush.active = false;
            g_ambush.friend_sim = nullptr;
            g_ambush.target_sim = nullptr;
            g_shm->ambush_active = 0;
            g_shm->ambush_remaining_sec = 0.0f;
            LogMsg("MainThread: Crew Ambush ended (vehicle despawned)");
        } else if (now >= g_ambush.end_ms) {
            ReleaseFriendControls(g_ambush.friend_sim);
            g_ambush.active = false;
            g_ambush.friend_sim = nullptr;
            g_ambush.target_sim = nullptr;
            g_shm->ambush_active = 0;
            g_shm->ambush_remaining_sec = 0.0f;
            LogMsg("MainThread: Crew Ambush timed out naturally (10s) -> traffic AI resumed");
        } else {
            float dt = (now > g_ambush.last_step_ms) ? (float)(now - g_ambush.last_step_ms) * 0.001f : 0.016f;
            if (dt > 0.05f) dt = 0.05f;
            g_ambush.last_step_ms = now;

            bool ramHit = false;
            __try {
                void** fVt = *(void***)g_ambush.friend_sim;
                void** tVt = *(void***)g_ambush.target_sim;
                const float* fPos = ((const float* (__thiscall*)(void*))fVt[0x60 / 4])(g_ambush.friend_sim);
                const float* tPos = ((const float* (__thiscall*)(void*))tVt[0x60 / 4])(g_ambush.target_sim);
                void* fRb = ((void* (__thiscall*)(void*))fVt[0x54 / 4])(g_ambush.friend_sim);
                void* tRb = ((void* (__thiscall*)(void*))tVt[0x54 / 4])(g_ambush.target_sim);

                if (IsReadablePtr(fPos) && IsReadablePtr(tPos) && IsReadablePtr(fRb) && IsReadablePtr(tRb)) {
                    float d3 = VecDist3(fPos, tPos);
                    void** fRbVt = *(void***)fRb;
                    void** tRbVt = *(void***)tRb;
                    typedef const float* (__thiscall* GetVel_t)(void*);
                    typedef void (__thiscall* SetVec_t)(void*, const float*);
                    const float* fVel = ((GetVel_t)fRbVt[0x24 / 4])(fRb);
                    const float* tVel = ((GetVel_t)tRbVt[0x24 / 4])(tRb);

                    if (d3 <= 4.8f && (now - g_ambush.start_ms) >= 200u) {
                        // Impact! Apply realistic spin/shunt + speed loss onto target
                        if (IsReadablePtr(tVel) && IsReadablePtr(fVel)) {
                            float fHoriz = hypotf(fVel[0], fVel[2]);
                            float pushX = (fHoriz > 1e-3f) ? (fVel[0] / fHoriz) * 7.5f : 0.0f;
                            float pushZ = (fHoriz > 1e-3f) ? (fVel[2] / fHoriz) * 7.5f : 0.0f;
                            float tHoriz = hypotf(tVel[0], tVel[2]);
                            float slowed = (tHoriz > 14.0f) ? (tHoriz - 14.0f) : 5.0f;
                            if (tHoriz < 5.0f) slowed = tHoriz;
                            float sc = (tHoriz > 1e-3f) ? (slowed / tHoriz) : 0.0f;
                            float hitVel[4] = { tVel[0] * sc + pushX, tVel[1], tVel[2] * sc + pushZ, 0.0f };
                            ((SetVec_t)tRbVt[0x60 / 4])(tRb, hitVel);
                        }
                        ramHit = true;
                    } else if (IsReadablePtr(tVel) && IsReadablePtr(fVel)) {
                        // Intercept steering & smooth velocity blend toward predicted target path
                        float leadT = d3 / 55.0f;
                        if (leadT > 0.65f) leadT = 0.65f;
                        float aimX = tPos[0] + tVel[0] * leadT;
                        float aimZ = tPos[2] + tVel[2] * leadT;
                        float dx = aimX - fPos[0];
                        float dz = aimZ - fPos[2];
                        float dlen = hypotf(dx, dz);
                        if (dlen > 1e-3f) {
                            float ux = dx / dlen;
                            float uz = dz / dlen;
                            float tSpd = hypotf(tVel[0], tVel[2]);
                            float chaseSpd = tSpd + 18.0f;
                            if (chaseSpd < 38.0f) chaseSpd = 38.0f;
                            if (chaseSpd > 62.0f) chaseSpd = 62.0f;

                            float blend = 1.0f - expf(-6.0f * dt);
                            float newVx = fVel[0] + (ux * chaseSpd - fVel[0]) * blend;
                            float newVz = fVel[2] + (uz * chaseSpd - fVel[2]) * blend;
                            float nextVel[4] = { newVx, fVel[1], newVz, 0.0f };
                            ((SetVec_t)fRbVt[0x60 / 4])(fRb, nextVel);
                            SetRigidBodyYaw(fRb, newVx, newVz);
                        }

                        void* comObj = *(void**)((uint8_t*)g_ambush.friend_sim + 4);
                        void* inputIf = IsReadablePtr(comObj) ? COM_Find(comObj, (void*)0x00403F90) : nullptr;
                        if (IsReadablePtr(inputIf)) {
                            void** inVt = *(void***)inputIf;
                            typedef void (__thiscall* SetControl_t)(void*, float);
                            ((SetControl_t)inVt[0x18 / 4])(inputIf, 1.0f);
                            ((SetControl_t)inVt[0x1C / 4])(inputIf, 0.0f);
                            ((SetControl_t)inVt[0x24 / 4])(inputIf, 0.0f);
                        }
                    }
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }

            if (ramHit) {
                ReleaseFriendControls(g_ambush.friend_sim);
                char upperFriend[24] = {};
                char upperTarget[48] = {};
                ToUpperAsciiCopy(upperFriend, sizeof(upperFriend), g_ambush.friend_label);
                ToUpperAsciiCopy(upperTarget, sizeof(upperTarget), g_ambush.target_name);
                if (g_cfg.language_id == MW_LANG_ENGLISH) {
                    sprintf_s(g_shm->ambush_popup_text, "FRIEND (%s) RAMMED %s!", upperFriend, upperTarget);
                } else {
                    sprintf_s(g_shm->ambush_popup_text, "TEMAN (%s) MENABRAK %s!", upperFriend, upperTarget);
                }
                g_ambush.active = false;
                g_ambush.friend_sim = nullptr;
                g_ambush.target_sim = nullptr;
                g_shm->ambush_active = 0;
                g_shm->ambush_remaining_sec = 0.0f;
                MemoryBarrier();
                g_shm->ambush_hit_seq++;
                ShowNativeHudBanner(localPlayer, g_shm->ambush_popup_text);
                LogMsg("MainThread: Crew Ambush IMPACT -> [%s] rammed [%s]!", g_ambush.friend_label, g_ambush.target_name);
            } else {
                g_shm->ambush_active = 1;
                g_shm->ambush_remaining_sec = (float)(g_ambush.end_ms - now) * 0.001f;
            }
        }
    } else {
        g_shm->ambush_active = 0;
        g_shm->ambush_remaining_sec = 0.0f;
    }

    if (g_ambush.cooldown_end_ms > now) {
        g_shm->ambush_cooldown_sec = (float)(g_ambush.cooldown_end_ms - now) * 0.001f;
    } else {
        g_shm->ambush_cooldown_sec = 0.0f;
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
    } else if (cmd == MW_CMD_HACK_VEHICLE) {
        DWORD now = GetTickCount();
        if (now < g_hack.cooldown_end_ms) {
            LogMsg("MainThread: ECU hack ignored (cooldown %.1fs left)", (float)(g_hack.cooldown_end_ms - now) * 0.001f);
        } else {
            char targetQuery[64] = {};
            memcpy(targetQuery, g_shm->hud_msg, sizeof(targetQuery) - 1);
            targetQuery[sizeof(targetQuery) - 1] = '\0';

            float durSec = g_shm->gps_target[0];
            if (!(durSec >= 1.0f && durSec <= 6.0f)) durSec = 3.0f;

            void* playerSim = GetPlayerSimable(localPlayer);
            void* targetSim = nullptr;
            bool isCop = false;
            char resolvedName[48] = {};
            if (ResolveHackTarget(playerSim, g_shm->lang_target, targetQuery, &targetSim, &isCop, resolvedName, sizeof(resolvedName))) {
                if (g_hack.active && g_hack.sim) {
                    ReleaseVehicleHack(g_hack.sim, g_hack.is_cop);
                }

                g_hack.active = true;
                g_hack.sim = targetSim;
                g_hack.is_cop = isCop;
                strcpy_s(g_hack.target_name, resolvedName);
                g_hack.start_ms = now;
                g_hack.end_ms = now + (DWORD)(durSec * 1000.0f);
                g_hack.last_step_ms = now;
                g_hack.cooldown_end_ms = now + 20000u;
                g_hack.was_paused = false;
                g_hack.max_horiz_speed = -1.0f;

                char upperTarget[48] = {};
                ToUpperAsciiCopy(upperTarget, sizeof(upperTarget), resolvedName);
                if (g_cfg.language_id == MW_LANG_ENGLISH) {
                    sprintf_s(g_shm->hack_popup_text, "%s VEHICLE DISABLED FOR %d SECONDS!", upperTarget, (int)(durSec + 0.5f));
                } else {
                    sprintf_s(g_shm->hack_popup_text, "KENDARAAN %s DIBERHENTIKAN %d DETIK!", upperTarget, (int)(durSec + 0.5f));
                }
                g_shm->hack_active = 1;
                g_shm->hack_remaining_sec = durSec;
                g_shm->hack_cooldown_sec = 20.0f;
                MemoryBarrier();
                g_shm->hack_seq++;

                ApplyEmergencyBrakeFrame(targetSim, 0.016f, g_hack.max_horiz_speed);
                ShowNativeHudBanner(localPlayer, g_shm->hack_popup_text);
                LogMsg("MainThread: ECU Hack engaged on [%s] (isCop=%d) for %.1fs (CD=20s)", resolvedName, isCop ? 1 : 0, durSec);
            } else {
                LogMsg("MainThread: ECU Hack target not found (kind=%d, query='%s')", g_shm->lang_target, targetQuery);
            }
        }
    } else if (cmd == MW_CMD_OVERCLOCK_NITRO) {
        DWORD now = GetTickCount();
        if (now < g_overclock.cooldown_end_ms) {
            LogMsg("MainThread: Overclock Nitro ignored (cooldown %.1fs left)", (float)(g_overclock.cooldown_end_ms - now) * 0.001f);
        } else {
            void* playerSim = GetPlayerSimable(localPlayer);
            float curSpeedMps = g_shm->speed_kmh / 3.6f;
            float nosDelta = g_shm->gps_target[0];
            float durSec = g_shm->gps_target[1];
            if (!(nosDelta >= 0.05f && nosDelta <= 0.60f)) nosDelta = 0.40f;
            if (!(durSec >= 1.0f && durSec <= 5.0f)) durSec = 2.5f;

            if (curSpeedMps >= (60.0f / 3.6f) && TryChargePlayerNOS(playerSim, nosDelta)) {
                float capMps = curSpeedMps + 9.72f; // max +35 km/h above entry speed
                if (capMps > 105.5f) capMps = 105.5f; // hard cap 380 km/h
                g_overclock.active = true;
                g_overclock.end_ms = now + (DWORD)(durSec * 1000.0f);
                g_overclock.last_step_ms = now;
                g_overclock.cooldown_end_ms = now + 30000u;
                g_overclock.was_paused = false;
                g_overclock.cap_speed_mps = capMps;

                if (g_cfg.language_id == MW_LANG_ENGLISH) {
                    strcpy_s(g_shm->overclock_popup_text, "+40% NITRO PURGE & TURBO OVERBOOST!");
                } else {
                    strcpy_s(g_shm->overclock_popup_text, "PURGE NITRO +40% & OVERBOOST TURBO!");
                }
                g_shm->overclock_active = 1;
                g_shm->overclock_remaining_sec = durSec;
                g_shm->overclock_cooldown_sec = 30.0f;
                MemoryBarrier();
                g_shm->overclock_seq++;

                ApplyForwardSpeedDelta(playerSim, 0.6f, capMps);
                ShowNativeHudBanner(localPlayer, g_shm->overclock_popup_text);
                LogMsg("MainThread: Overclock Nitro engaged (+%.0f%% NOS, %.1fs boost, CD=30s)", nosDelta * 100.0f, durSec);
            } else {
                LogMsg("MainThread: Overclock Nitro rejected (speed=%.1f km/h or no NOS)", g_shm->speed_kmh);
            }
        }
    } else if (cmd == MW_CMD_CALL_FRIEND_RAM) {
        DWORD now = GetTickCount();
        if (now < g_ambush.cooldown_end_ms) {
            LogMsg("MainThread: Crew Ambush ignored (cooldown %.1fs left)", (float)(g_ambush.cooldown_end_ms - now) * 0.001f);
        } else {
            char targetQuery[64] = {};
            memcpy(targetQuery, g_shm->hud_msg, sizeof(targetQuery) - 1);
            targetQuery[sizeof(targetQuery) - 1] = '\0';

            float durSec = g_shm->gps_target[0];
            if (!(durSec >= 3.0f && durSec <= 15.0f)) durSec = 10.0f;

            void* playerSim = GetPlayerSimable(localPlayer);
            void* targetSim = nullptr;
            bool isCop = false;
            char resolvedTarget[48] = {};
            if (ResolveHackTarget(playerSim, g_shm->lang_target, targetQuery, &targetSim, &isCop, resolvedTarget, sizeof(resolvedTarget))) {
                void* friendSim = nullptr;
                char friendLbl[24] = {};
                if (PickRandomTrafficFriend(playerSim, targetSim, g_shm->pos, &friendSim, friendLbl, sizeof(friendLbl))) {
                    if (g_ambush.active && g_ambush.friend_sim) {
                        ReleaseFriendControls(g_ambush.friend_sim);
                    }
                    PositionFriendForAmbush(friendSim, targetSim, g_shm->pos);

                    g_ambush.active = true;
                    g_ambush.friend_sim = friendSim;
                    g_ambush.target_sim = targetSim;
                    g_ambush.target_is_cop = isCop;
                    strcpy_s(g_ambush.friend_label, friendLbl);
                    strcpy_s(g_ambush.target_name, resolvedTarget);
                    g_ambush.start_ms = now;
                    g_ambush.end_ms = now + (DWORD)(durSec * 1000.0f);
                    g_ambush.last_step_ms = now;
                    g_ambush.cooldown_end_ms = now + 30000u;
                    g_ambush.was_paused = false;

                    char upperFriend[24] = {};
                    char upperTarget[48] = {};
                    ToUpperAsciiCopy(upperFriend, sizeof(upperFriend), friendLbl);
                    ToUpperAsciiCopy(upperTarget, sizeof(upperTarget), resolvedTarget);
                    if (g_cfg.language_id == MW_LANG_ENGLISH) {
                        sprintf_s(g_shm->ambush_popup_text, "FRIEND (%s) INTERCEPTING %s!", upperFriend, upperTarget);
                    } else {
                        sprintf_s(g_shm->ambush_popup_text, "TEMAN (%s) MELUNCUR TABRAK %s!", upperFriend, upperTarget);
                    }
                    g_shm->ambush_active = 1;
                    g_shm->ambush_remaining_sec = durSec;
                    g_shm->ambush_cooldown_sec = 30.0f;
                    MemoryBarrier();
                    g_shm->ambush_seq++;

                    ShowNativeHudBanner(localPlayer, g_shm->ambush_popup_text);
                    LogMsg("MainThread: Crew Ambush dispatched [%s] -> [%s] for %.1fs (CD=30s)", friendLbl, resolvedTarget, durSec);
                } else {
                    LogMsg("MainThread: Crew Ambush aborted (no active traffic vehicles loaded nearby)");
                }
            } else {
                LogMsg("MainThread: Crew Ambush target not found (kind=%d, query='%s')", g_shm->lang_target, targetQuery);
            }
        }
    }

    MemoryBarrier();
    g_shm->cmd_ack_seq = seq;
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
    UpdateActiveVehicleHack(now);
    UpdateActiveOverclock(self, now);
    UpdateSlipstreamAssist(self, now);
    UpdateActiveAmbush(self, now);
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
