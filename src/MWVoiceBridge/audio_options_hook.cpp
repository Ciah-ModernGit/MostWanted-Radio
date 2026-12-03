#include <windows.h>
#include <stdint.h>
#include "config.h"
#include "detour.h"
#include "bridge.h"

namespace {

static const uint32_t HASH_TITLE_RADIO  = 0xA1000001u;
static const uint32_t HASH_TITLE_LANG   = 0xA1000002u;
static const uint32_t HASH_VAL_LANG_EN  = 0xA1000003u;
static const uint32_t HASH_VAL_LANG_ID  = 0xA1000004u;
static const uint32_t HASH_TITLE_VOL    = 0xA1000005u;
static const uint32_t HASH_TITLE_MODEL  = 0xA1000006u;
static const uint32_t HASH_TITLE_COMBINED = 0xA1000007u;
static const uint32_t HASH_TITLE_SUBTITLES = 0xA1000008u;
static const uint32_t HASH_TITLE_VOLSUB    = 0xA1000009u;
static const uint32_t HASH_VAL_VOL_BASE = 0xA1000010u; // +0..+20 => 0%..200%
static const uint32_t HASH_VAL_MODEL_BASE = 0xA1000028u; // +0..+15 => kVoiceModelNames
static const uint32_t HASH_VAL_COMBINED_BASE = 0xA1000040u; // +0 (Off), +1..+16 (ID), +17..+32 (EN)
static const uint32_t HASH_VAL_RADIO_LANG_BASE = 0xA1000080u; // +0 (Off), +1 (Indonesia), +2 (English)
static const uint32_t HASH_VAL_VOLSUB_BASE = 0xA1000090u; // +0..+20 (Sub OFF), +21..+41 (Sub ON)

static const uint32_t HASH_COMMON_ON    = 0x417B2604u;
static const uint32_t HASH_COMMON_OFF   = 0x70DFE5C2u;

static const uint32_t FE_MSG_LEFT       = 0x9120409Eu;
static const uint32_t FE_MSG_RIGHT      = 0xB5971BF1u;

static const int kCombinedCount = 1 + kVoiceModelCount * 2;

static const char g_strTitleRadio[] = "AI Voice Radio";
static const char g_strTitleLang[]  = "AI Voice Language";
static const char g_strLangEn[]     = "English";
static const char g_strLangId[]     = "Indonesia";
static const char g_strTitleVol[]   = "AI Voice Volume";
static const char g_strVolLabels[21][8] = {
    "0%", "10%", "20%", "30%", "40%", "50%", "60%", "70%", "80%", "90%", "100%",
    "110%", "120%", "130%", "140%", "150%", "160%", "170%", "180%", "190%", "200%"
};
static const char g_strTitleModel[] = "AI Voice Model";
static const char g_strModelLabels[kVoiceModelCount][28] = {
    "Charon (M Pro)",
    "Orus (M Firm)",
    "Fenrir (M Bold)",
    "Puck (M Casual)",
    "Alnilam (M Deep)",
    "Sadaltager (M Calm)",
    "Iapetus (M Clear)",
    "Rasalgethi (M Brief)",
    "Algenib (M Gravel)",
    "Schedar (M Steady)",
    "Kore (F Firm)",
    "Aoede (F Soft)",
    "Zephyr (F Bright)",
    "Gacrux (F Mature)",
    "Sulafat (F Warm)",
    "Leda (F Youth)"
};
static const char g_strTitleCombined[] = "AI Voice";
static const char g_strCombinedLabels[kCombinedCount][28] = {
    "Off",
    "ID: Charon (M Pro)",
    "ID: Orus (M Firm)",
    "ID: Fenrir (M Bold)",
    "ID: Puck (M Casual)",
    "ID: Alnilam (M Deep)",
    "ID: Sadaltager (M Calm)",
    "ID: Iapetus (M Clear)",
    "ID: Rasalgethi (M Brief)",
    "ID: Algenib (M Gravel)",
    "ID: Schedar (M Steady)",
    "ID: Kore (F Firm)",
    "ID: Aoede (F Soft)",
    "ID: Zephyr (F Bright)",
    "ID: Gacrux (F Mature)",
    "ID: Sulafat (F Warm)",
    "ID: Leda (F Youth)",
    "EN: Charon (M Pro)",
    "EN: Orus (M Firm)",
    "EN: Fenrir (M Bold)",
    "EN: Puck (M Casual)",
    "EN: Alnilam (M Deep)",
    "EN: Sadaltager (M Calm)",
    "EN: Iapetus (M Clear)",
    "EN: Rasalgethi (M Brief)",
    "EN: Algenib (M Gravel)",
    "EN: Schedar (M Steady)",
    "EN: Kore (F Firm)",
    "EN: Aoede (F Soft)",
    "EN: Zephyr (F Bright)",
    "EN: Gacrux (F Mature)",
    "EN: Sulafat (F Warm)",
    "EN: Leda (F Youth)"
};
static const char g_strRadioLangLabels[3][16] = {
    "Off",
    "Indonesia",
    "English"
};
static const char g_strTitleSubtitles[] = "AI Subtitles";
static const char g_strTitleVolSub[]    = "AI Vol / Sub";
static const char g_strVolSubLabels[42][20] = {
    "0% (Sub OFF)",   "10% (Sub OFF)",  "20% (Sub OFF)",  "30% (Sub OFF)",  "40% (Sub OFF)",  "50% (Sub OFF)",  "60% (Sub OFF)",
    "70% (Sub OFF)",  "80% (Sub OFF)",  "90% (Sub OFF)",  "100% (Sub OFF)", "110% (Sub OFF)", "120% (Sub OFF)", "130% (Sub OFF)",
    "140% (Sub OFF)", "150% (Sub OFF)", "160% (Sub OFF)", "170% (Sub OFF)", "180% (Sub OFF)", "190% (Sub OFF)", "200% (Sub OFF)",
    "0% (Sub ON)",    "10% (Sub ON)",   "20% (Sub ON)",   "30% (Sub ON)",   "40% (Sub ON)",   "50% (Sub ON)",   "60% (Sub ON)",
    "70% (Sub ON)",   "80% (Sub ON)",   "90% (Sub ON)",   "100% (Sub ON)",  "110% (Sub ON)",  "120% (Sub ON)",  "130% (Sub ON)",
    "140% (Sub ON)",  "150% (Sub ON)",  "160% (Sub ON)",  "170% (Sub ON)",  "180% (Sub ON)",  "190% (Sub ON)",  "200% (Sub ON)"
};

static uintptr_t g_vtRadio[15]     = {};
static uintptr_t g_vtLang[15]      = {};
static uintptr_t g_vtVol[15]       = {};
static uintptr_t g_vtModel[15]     = {};
static uintptr_t g_vtCombined[15]  = {};
static uintptr_t g_vtRadioLang[15] = {};
static uintptr_t g_vtSubtitles[15] = {};
static uintptr_t g_vtVolSub[15]    = {};

static InlineHook g_hookLocString;
static InlineHook g_hookAudioSetup;

typedef void* (__cdecl* GameNew_t)(size_t size);
typedef void  (__cdecl* GameDelete_t)(void* ptr);
typedef void* (__thiscall* DiscreteOptionCtor_t)(void* self, int arg);
typedef void  (__thiscall* AudioSettingsAddChoice_t)(void* audioSettings, void* option, int flag);
typedef void* (__thiscall* LookupFESlot_t)(void* audioSettings, const char* prefix);
typedef void  (__thiscall* RefreshLangObj_t)(void* langMgr, void* feObj);
typedef void  (__thiscall* OptionDraw_t)(void* self);
typedef void  (__thiscall* OptionPostAct_t)(void* self, uint32_t msgHash);

static const GameNew_t                GameNew                = (GameNew_t)0x00652AD0;
static const GameDelete_t             GameDelete             = (GameDelete_t)0x00652B00;
static const DiscreteOptionCtor_t     DiscreteOptionCtor     = (DiscreteOptionCtor_t)0x00589300;
static const AudioSettingsAddChoice_t AudioSettingsAddChoice = (AudioSettingsAddChoice_t)0x00588570;
static const LookupFESlot_t           LookupFESlot           = (LookupFESlot_t)0x00573CC0;

static void ApplyTextHashToFEObject(void* feObj, uint32_t hash) {
    if (!feObj) return;
    uint8_t* obj = (uint8_t*)feObj;
    *(uint32_t*)(obj + 0x1C) |= 0x400000u;
    *(uint32_t*)(obj + 0x60) = hash;

    void* langMgr = *(void**)0x0091DD08;
    if (langMgr) {
        void** vt = *(void***)langMgr;
        RefreshLangObj_t refreshFn = (RefreshLangObj_t)vt[0];
        refreshFn(langMgr, feObj);
    }

    uint32_t flags = *(uint32_t*)(obj + 0x1C);
    flags = (flags & 0xFFFFFFFDu) | 0x400000u;
    *(uint32_t*)(obj + 0x1C) = flags;
}

static void* __fastcall Option_ScalarDeletingDtor(void* self, void* /*edx*/, uint8_t flags) {
    // Base BasicOption vtable = 0x0089B8C8
    *(uint32_t*)self = 0x0089B8C8u;
    if (flags & 1) {
        GameDelete(self);
    }
    return self;
}

static void __fastcall OptionRadio_Draw(void* self, void* /*edx*/) {
    __try {
        uint8_t* p = (uint8_t*)self;
        ApplyTextHashToFEObject(*(void**)(p + 0x2C), HASH_TITLE_RADIO);
        ApplyTextHashToFEObject(*(void**)(p + 0x30), g_cfg.enabled ? HASH_COMMON_ON : HASH_COMMON_OFF);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void __fastcall OptionLang_Draw(void* self, void* /*edx*/) {
    __try {
        uint8_t* p = (uint8_t*)self;
        ApplyTextHashToFEObject(*(void**)(p + 0x2C), HASH_TITLE_LANG);
        ApplyTextHashToFEObject(*(void**)(p + 0x30), (g_cfg.language_id == MW_LANG_ENGLISH) ? HASH_VAL_LANG_EN : HASH_VAL_LANG_ID);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void __fastcall OptionRadio_OnAct(void* self, void* /*edx*/, uint32_t /*arg1*/, uint32_t msgHash) {
    if (msgHash == FE_MSG_LEFT || msgHash == FE_MSG_RIGHT) {
        g_cfg.enabled = g_cfg.enabled ? 0 : 1;
        SaveConfigSettings();
        SyncSharedSettings();
        EnsureSidecarState();
        LogMsg("Options > Audio: AI Voice Radio -> %s", g_cfg.enabled ? "ON" : "OFF");
    }
    uint8_t* p = (uint8_t*)self;
    *(uint8_t*)(p + 0x2A) = 1;
    uintptr_t* vt = *(uintptr_t**)self;
    ((OptionPostAct_t)vt[14])(self, msgHash);
    ((OptionDraw_t)vt[3])(self);
}

static void __fastcall OptionLang_OnAct(void* self, void* /*edx*/, uint32_t /*arg1*/, uint32_t msgHash) {
    if (msgHash == FE_MSG_LEFT || msgHash == FE_MSG_RIGHT) {
        g_cfg.language_id = (g_cfg.language_id == MW_LANG_ENGLISH) ? MW_LANG_INDONESIA : MW_LANG_ENGLISH;
        SaveConfigSettings();
        SyncSharedSettings();
        LogMsg("Options > Audio: AI Voice Language -> %s",
               (g_cfg.language_id == MW_LANG_ENGLISH) ? "English" : "Indonesia");
    }
    uint8_t* p = (uint8_t*)self;
    *(uint8_t*)(p + 0x2A) = 1;
    uintptr_t* vt = *(uintptr_t**)self;
    ((OptionPostAct_t)vt[14])(self, msgHash);
    ((OptionDraw_t)vt[3])(self);
}

static int VolToStepIndex(int pct) {
    if (pct < 0) pct = 0;
    if (pct > 200) pct = 200;
    return (pct + 5) / 10;
}

static void __fastcall OptionVol_Draw(void* self, void* /*edx*/) {
    __try {
        uint8_t* p = (uint8_t*)self;
        int idx = VolToStepIndex(g_cfg.voice_volume_pct);
        ApplyTextHashToFEObject(*(void**)(p + 0x2C), HASH_TITLE_VOL);
        ApplyTextHashToFEObject(*(void**)(p + 0x30), HASH_VAL_VOL_BASE + (uint32_t)idx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void __fastcall OptionVol_OnAct(void* self, void* /*edx*/, uint32_t /*arg1*/, uint32_t msgHash) {
    if (msgHash == FE_MSG_LEFT || msgHash == FE_MSG_RIGHT) {
        int v = VolToStepIndex(g_cfg.voice_volume_pct) * 10;
        if (msgHash == FE_MSG_LEFT) {
            v = (v >= 10) ? (v - 10) : 0;
        } else {
            v = (v <= 190) ? (v + 10) : 200;
        }
        g_cfg.voice_volume_pct = v;
        SaveConfigSettings();
        SyncSharedSettings();
        TriggerVoicePreview();
        LogMsg("Options > Audio: AI Voice Volume -> %d%%", g_cfg.voice_volume_pct);
    }
    uint8_t* p = (uint8_t*)self;
    *(uint8_t*)(p + 0x2A) = 1;
    uintptr_t* vt = *(uintptr_t**)self;
    ((OptionPostAct_t)vt[14])(self, msgHash);
    ((OptionDraw_t)vt[3])(self);
}

static void __fastcall OptionModel_Draw(void* self, void* /*edx*/) {
    __try {
        uint8_t* p = (uint8_t*)self;
        int idx = (g_cfg.voice_model_idx >= 0 && g_cfg.voice_model_idx < kVoiceModelCount) ? g_cfg.voice_model_idx : 0;
        ApplyTextHashToFEObject(*(void**)(p + 0x2C), HASH_TITLE_MODEL);
        ApplyTextHashToFEObject(*(void**)(p + 0x30), HASH_VAL_MODEL_BASE + (uint32_t)idx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void __fastcall OptionModel_OnAct(void* self, void* /*edx*/, uint32_t /*arg1*/, uint32_t msgHash) {
    if (msgHash == FE_MSG_LEFT || msgHash == FE_MSG_RIGHT) {
        int idx = (g_cfg.voice_model_idx >= 0 && g_cfg.voice_model_idx < kVoiceModelCount) ? g_cfg.voice_model_idx : 0;
        if (msgHash == FE_MSG_LEFT) {
            idx = (idx + kVoiceModelCount - 1) % kVoiceModelCount;
        } else {
            idx = (idx + 1) % kVoiceModelCount;
        }
        g_cfg.voice_model_idx = idx;
        strcpy_s(g_cfg.voice_en, kVoiceModelNames[idx]);
        strcpy_s(g_cfg.voice_id, kVoiceModelNames[idx]);
        SaveConfigSettings();
        SyncSharedSettings();
        TriggerVoicePreview();
        LogMsg("Options > Audio: AI Voice Model -> %s", kVoiceModelNames[idx]);
    }
    uint8_t* p = (uint8_t*)self;
    *(uint8_t*)(p + 0x2A) = 1;
    uintptr_t* vt = *(uintptr_t**)self;
    ((OptionPostAct_t)vt[14])(self, msgHash);
    ((OptionDraw_t)vt[3])(self);
}

static int CombinedIndexFromConfig() {
    if (!g_cfg.enabled) return 0;
    int m = (g_cfg.voice_model_idx >= 0 && g_cfg.voice_model_idx < kVoiceModelCount) ? g_cfg.voice_model_idx : 0;
    return (g_cfg.language_id == MW_LANG_ENGLISH) ? (1 + kVoiceModelCount + m) : (1 + m);
}

static void __fastcall OptionCombined_Draw(void* self, void* /*edx*/) {
    __try {
        uint8_t* p = (uint8_t*)self;
        int cidx = CombinedIndexFromConfig();
        ApplyTextHashToFEObject(*(void**)(p + 0x2C), HASH_TITLE_COMBINED);
        ApplyTextHashToFEObject(*(void**)(p + 0x30), HASH_VAL_COMBINED_BASE + (uint32_t)cidx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void __fastcall OptionCombined_OnAct(void* self, void* /*edx*/, uint32_t /*arg1*/, uint32_t msgHash) {
    if (msgHash == FE_MSG_LEFT || msgHash == FE_MSG_RIGHT) {
        int cidx = CombinedIndexFromConfig();
        cidx = (msgHash == FE_MSG_LEFT) ? ((cidx + kCombinedCount - 1) % kCombinedCount) : ((cidx + 1) % kCombinedCount);
        if (cidx == 0) {
            g_cfg.enabled = 0;
        } else {
            g_cfg.enabled = 1;
            int m = (cidx <= kVoiceModelCount) ? (cidx - 1) : (cidx - 1 - kVoiceModelCount);
            g_cfg.language_id = (cidx <= kVoiceModelCount) ? MW_LANG_INDONESIA : MW_LANG_ENGLISH;
            g_cfg.voice_model_idx = m;
            strcpy_s(g_cfg.voice_en, kVoiceModelNames[m]);
            strcpy_s(g_cfg.voice_id, kVoiceModelNames[m]);
        }
        SaveConfigSettings();
        SyncSharedSettings();
        EnsureSidecarState();
        if (g_cfg.enabled) {
            TriggerVoicePreview();
        }
        LogMsg("Options > Audio: AI Voice -> %s", g_strCombinedLabels[cidx]);
    }
    uint8_t* p = (uint8_t*)self;
    *(uint8_t*)(p + 0x2A) = 1;
    uintptr_t* vt = *(uintptr_t**)self;
    ((OptionPostAct_t)vt[14])(self, msgHash);
    ((OptionDraw_t)vt[3])(self);
}

static int RadioLangIndexFromConfig() {
    if (!g_cfg.enabled) return 0;
    return (g_cfg.language_id == MW_LANG_ENGLISH) ? 2 : 1;
}

static void __fastcall OptionRadioLang_Draw(void* self, void* /*edx*/) {
    __try {
        uint8_t* p = (uint8_t*)self;
        int ridx = RadioLangIndexFromConfig();
        ApplyTextHashToFEObject(*(void**)(p + 0x2C), HASH_TITLE_RADIO);
        ApplyTextHashToFEObject(*(void**)(p + 0x30), HASH_VAL_RADIO_LANG_BASE + (uint32_t)ridx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void __fastcall OptionRadioLang_OnAct(void* self, void* /*edx*/, uint32_t /*arg1*/, uint32_t msgHash) {
    if (msgHash == FE_MSG_LEFT || msgHash == FE_MSG_RIGHT) {
        int ridx = RadioLangIndexFromConfig();
        ridx = (msgHash == FE_MSG_LEFT) ? ((ridx + 2) % 3) : ((ridx + 1) % 3);
        if (ridx == 0) {
            g_cfg.enabled = 0;
        } else {
            g_cfg.enabled = 1;
            g_cfg.language_id = (ridx == 2) ? MW_LANG_ENGLISH : MW_LANG_INDONESIA;
        }
        SaveConfigSettings();
        SyncSharedSettings();
        EnsureSidecarState();
        if (g_cfg.enabled) {
            TriggerVoicePreview();
        }
        LogMsg("Options > Audio: AI Voice Radio -> %s", g_strRadioLangLabels[ridx]);
    }
    uint8_t* p = (uint8_t*)self;
    *(uint8_t*)(p + 0x2A) = 1;
    uintptr_t* vt = *(uintptr_t**)self;
    ((OptionPostAct_t)vt[14])(self, msgHash);
    ((OptionDraw_t)vt[3])(self);
}

static void __fastcall OptionSubtitles_Draw(void* self, void* /*edx*/) {
    __try {
        uint8_t* p = (uint8_t*)self;
        ApplyTextHashToFEObject(*(void**)(p + 0x2C), HASH_TITLE_SUBTITLES);
        ApplyTextHashToFEObject(*(void**)(p + 0x30), g_cfg.subtitles_enabled ? HASH_COMMON_ON : HASH_COMMON_OFF);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void __fastcall OptionSubtitles_OnAct(void* self, void* /*edx*/, uint32_t /*arg1*/, uint32_t msgHash) {
    if (msgHash == FE_MSG_LEFT || msgHash == FE_MSG_RIGHT) {
        g_cfg.subtitles_enabled = g_cfg.subtitles_enabled ? 0 : 1;
        SaveConfigSettings();
        SyncSharedSettings();
        LogMsg("Options > Audio: AI Subtitles -> %s", g_cfg.subtitles_enabled ? "ON" : "OFF");
    }
    uint8_t* p = (uint8_t*)self;
    *(uint8_t*)(p + 0x2A) = 1;
    uintptr_t* vt = *(uintptr_t**)self;
    ((OptionPostAct_t)vt[14])(self, msgHash);
    ((OptionDraw_t)vt[3])(self);
}

static int VolSubIndexFromConfig() {
    int vIdx = VolToStepIndex(g_cfg.voice_volume_pct);
    return (g_cfg.subtitles_enabled ? 21 : 0) + vIdx;
}

static void __fastcall OptionVolSub_Draw(void* self, void* /*edx*/) {
    __try {
        uint8_t* p = (uint8_t*)self;
        int idx = VolSubIndexFromConfig();
        ApplyTextHashToFEObject(*(void**)(p + 0x2C), HASH_TITLE_VOLSUB);
        ApplyTextHashToFEObject(*(void**)(p + 0x30), HASH_VAL_VOLSUB_BASE + (uint32_t)idx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static void __fastcall OptionVolSub_OnAct(void* self, void* /*edx*/, uint32_t /*arg1*/, uint32_t msgHash) {
    if (msgHash == FE_MSG_LEFT || msgHash == FE_MSG_RIGHT) {
        int prevSub = g_cfg.subtitles_enabled;
        int prevVol = g_cfg.voice_volume_pct;
        int idx = VolSubIndexFromConfig();
        idx = (msgHash == FE_MSG_LEFT) ? ((idx + 41) % 42) : ((idx + 1) % 42);
        g_cfg.subtitles_enabled = (idx >= 21) ? 1 : 0;
        g_cfg.voice_volume_pct = (idx % 21) * 10;
        SaveConfigSettings();
        SyncSharedSettings();
        if (g_cfg.voice_volume_pct != prevVol || g_cfg.subtitles_enabled != prevSub) {
            TriggerVoicePreview();
        }
        LogMsg("Options > Audio: AI Vol / Sub -> %s", g_strVolSubLabels[idx]);
    }
    uint8_t* p = (uint8_t*)self;
    *(uint8_t*)(p + 0x2A) = 1;
    uintptr_t* vt = *(uintptr_t**)self;
    ((OptionPostAct_t)vt[14])(self, msgHash);
    ((OptionDraw_t)vt[3])(self);
}

static int CountFreeOptionSlots(void* audioSettings, int maxProbe) {
    if (!audioSettings) return 0;
    uint8_t* as = (uint8_t*)audioSettings;
    int savedIdx = *(int*)(as + 0x104);
    const char* titleFmt = *(const char**)(as + 0xB0);
    const char* valFmt   = *(const char**)(as + 0xB4);
    int count = 0;
    for (int i = 0; i < maxProbe; ++i) {
        *(int*)(as + 0x104) = savedIdx + i;
        void* titleObj = titleFmt ? LookupFESlot(audioSettings, titleFmt) : nullptr;
        void* valObj   = valFmt ? LookupFESlot(audioSettings, valFmt) : nullptr;
        if (!titleObj || !valObj) {
            break;
        }
        ++count;
    }
    *(int*)(as + 0x104) = savedIdx;
    LogMsg("AudioOptions.fng free slots: %d (startIdx=%d)", count, savedIdx);
    return count;
}

static void AddDiscreteChoiceWithVtable(void* audioSettings, uintptr_t* vt) {
    void* opt = GameNew(0x5Cu);
    if (opt) {
        DiscreteOptionCtor(opt, 1);
        *(uintptr_t**)opt = vt;
        AudioSettingsAddChoice(audioSettings, opt, 1);
    }
}

static void __cdecl AddVoiceOptionsToAudioSettings(void* audioSettings) {
    if (!audioSettings) return;
    __try {
        if (g_vtRadio[0] == 0) {
            const uintptr_t* templateVt = (const uintptr_t*)0x0089B950u;
            for (int i = 0; i < 15; ++i) {
                g_vtRadio[i]     = templateVt[i];
                g_vtLang[i]      = templateVt[i];
                g_vtVol[i]       = templateVt[i];
                g_vtModel[i]     = templateVt[i];
                g_vtCombined[i]  = templateVt[i];
                g_vtRadioLang[i] = templateVt[i];
                g_vtSubtitles[i] = templateVt[i];
                g_vtVolSub[i]    = templateVt[i];
            }
            g_vtRadio[0]     = (uintptr_t)&Option_ScalarDeletingDtor;
            g_vtRadio[1]     = (uintptr_t)&OptionRadio_OnAct;
            g_vtRadio[3]     = (uintptr_t)&OptionRadio_Draw;

            g_vtLang[0]      = (uintptr_t)&Option_ScalarDeletingDtor;
            g_vtLang[1]      = (uintptr_t)&OptionLang_OnAct;
            g_vtLang[3]      = (uintptr_t)&OptionLang_Draw;

            g_vtVol[0]       = (uintptr_t)&Option_ScalarDeletingDtor;
            g_vtVol[1]       = (uintptr_t)&OptionVol_OnAct;
            g_vtVol[3]       = (uintptr_t)&OptionVol_Draw;

            g_vtModel[0]     = (uintptr_t)&Option_ScalarDeletingDtor;
            g_vtModel[1]     = (uintptr_t)&OptionModel_OnAct;
            g_vtModel[3]     = (uintptr_t)&OptionModel_Draw;

            g_vtCombined[0]  = (uintptr_t)&Option_ScalarDeletingDtor;
            g_vtCombined[1]  = (uintptr_t)&OptionCombined_OnAct;
            g_vtCombined[3]  = (uintptr_t)&OptionCombined_Draw;

            g_vtRadioLang[0] = (uintptr_t)&Option_ScalarDeletingDtor;
            g_vtRadioLang[1] = (uintptr_t)&OptionRadioLang_OnAct;
            g_vtRadioLang[3] = (uintptr_t)&OptionRadioLang_Draw;

            g_vtSubtitles[0] = (uintptr_t)&Option_ScalarDeletingDtor;
            g_vtSubtitles[1] = (uintptr_t)&OptionSubtitles_OnAct;
            g_vtSubtitles[3] = (uintptr_t)&OptionSubtitles_Draw;

            g_vtVolSub[0]    = (uintptr_t)&Option_ScalarDeletingDtor;
            g_vtVolSub[1]    = (uintptr_t)&OptionVolSub_OnAct;
            g_vtVolSub[3]    = (uintptr_t)&OptionVolSub_Draw;
        }

        int freeSlots = CountFreeOptionSlots(audioSettings, 4);
        if (freeSlots >= 4) {
            AddDiscreteChoiceWithVtable(audioSettings, g_vtRadioLang);
            AddDiscreteChoiceWithVtable(audioSettings, g_vtModel);
            AddDiscreteChoiceWithVtable(audioSettings, g_vtVol);
            AddDiscreteChoiceWithVtable(audioSettings, g_vtSubtitles);
        } else if (freeSlots == 3) {
            AddDiscreteChoiceWithVtable(audioSettings, g_vtCombined);
            AddDiscreteChoiceWithVtable(audioSettings, g_vtVol);
            AddDiscreteChoiceWithVtable(audioSettings, g_vtSubtitles);
        } else if (freeSlots == 2) {
            AddDiscreteChoiceWithVtable(audioSettings, g_vtCombined);
            AddDiscreteChoiceWithVtable(audioSettings, g_vtVolSub);
        } else if (freeSlots == 1) {
            AddDiscreteChoiceWithVtable(audioSettings, g_vtCombined);
        } else {
            LogMsg("Skipping AI Audio Options: 0 free FE slots available");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        LogMsg("Exception in AddVoiceOptionsToAudioSettings!");
    }
}

static const char* __stdcall LookupCustomVoiceString(uint32_t hash) {
    if (hash == HASH_TITLE_RADIO)    return g_strTitleRadio;
    if (hash == HASH_TITLE_LANG)     return g_strTitleLang;
    if (hash == HASH_VAL_LANG_EN)    return g_strLangEn;
    if (hash == HASH_VAL_LANG_ID)    return g_strLangId;
    if (hash == HASH_TITLE_VOL)       return g_strTitleVol;
    if (hash == HASH_TITLE_MODEL)     return g_strTitleModel;
    if (hash == HASH_TITLE_COMBINED)  return g_strTitleCombined;
    if (hash == HASH_TITLE_SUBTITLES) return g_strTitleSubtitles;
    if (hash == HASH_TITLE_VOLSUB)    return g_strTitleVolSub;
    if (hash >= HASH_VAL_VOL_BASE && hash <= HASH_VAL_VOL_BASE + 20u) {
        return g_strVolLabels[hash - HASH_VAL_VOL_BASE];
    }
    if (hash >= HASH_VAL_MODEL_BASE && hash < HASH_VAL_MODEL_BASE + (uint32_t)kVoiceModelCount) {
        return g_strModelLabels[hash - HASH_VAL_MODEL_BASE];
    }
    if (hash >= HASH_VAL_COMBINED_BASE && hash < HASH_VAL_COMBINED_BASE + (uint32_t)kCombinedCount) {
        return g_strCombinedLabels[hash - HASH_VAL_COMBINED_BASE];
    }
    if (hash >= HASH_VAL_RADIO_LANG_BASE && hash <= HASH_VAL_RADIO_LANG_BASE + 2u) {
        return g_strRadioLangLabels[hash - HASH_VAL_RADIO_LANG_BASE];
    }
    if (hash >= HASH_VAL_VOLSUB_BASE && hash <= HASH_VAL_VOLSUB_BASE + 41u) {
        return g_strVolSubLabels[hash - HASH_VAL_VOLSUB_BASE];
    }
    return nullptr;
}

__declspec(naked) void Hook_SearchLocalizedString() {
    __asm {
        mov eax, edx
        and eax, 0xFFFFFF00
        cmp eax, 0xA1000000
        jne fallthrough_orig
        push ecx
        push edx
        push edx
        call LookupCustomVoiceString
        pop edx
        pop ecx
        test eax, eax
        jnz done_custom

    fallthrough_orig:
        // Original 7 bytes at 0x0056BB80:
        push ebx
        mov ebx, dword ptr ds:[0x0091CF80]
        push 0x0056BB87
        ret

    done_custom:
        ret
    }
}

__declspec(naked) void Hook_AudioSettingsSetup() {
    __asm {
        pushad
        push esi
        call AddVoiceOptionsToAudioSettings
        add esp, 4
        popad

        // Original 7 bytes at 0x00529598: push 0x34; call 0x00652AD0
        push 0x34
        mov eax, 0x00652AD0
        call eax
        push 0x0052959F
        ret
    }
}

} // namespace

bool InstallAudioOptionsHooks() {
    bool ok1 = g_hookLocString.Install(0x0056BB80u, (void*)&Hook_SearchLocalizedString, 7);
    bool ok2 = g_hookAudioSetup.Install(0x00529598u, (void*)&Hook_AudioSettingsSetup, 7);
    LogMsg("AudioOptions hooks installed: SearchLocalizedString=%d AudioSettings::Setup=%d", ok1 ? 1 : 0, ok2 ? 1 : 0);
    return ok1 && ok2;
}

void UninstallAudioOptionsHooks() {
    g_hookAudioSetup.Uninstall();
    g_hookLocString.Uninstall();
}
