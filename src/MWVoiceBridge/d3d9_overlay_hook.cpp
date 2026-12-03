#include <windows.h>
#include <d3d9.h>
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "detour.h"
#include "bridge.h"

extern MWVoiceSharedMemory* g_shm;

namespace {

static InlineHook g_hookEndScene;
static const uintptr_t kEndSceneHookAddr   = 0x006E75B6u; // 50 FF 92 A8 00 00 00 (push eax; call [edx+0xA8])
static const uintptr_t kEndSceneReturnAddr = 0x006E75BDu;

static DWORD g_lastVisibleTriggerMs = 0;
static int   g_lastTriggerState = 0; // 1=ptt, 2=disabled hint
static DWORD g_lastSubMs = 0;
static uint32_t g_lastSubSeq = 0;
static DWORD g_lastMusicBannerMs = 0;
static uint32_t g_lastMusicBannerSeq = 0;
static DWORD g_lastHackPopupMs = 0;
static uint32_t g_lastHackSeq = 0;
static DWORD g_lastOverclockPopupMs = 0;
static uint32_t g_lastOverclockSeq = 0;
static DWORD g_lastAmbushPopupMs = 0;
static uint32_t g_lastAmbushSeq = 0;
static uint32_t g_lastAmbushHitSeq = 0;
static float g_prevHackCd = 0.0f;
static DWORD g_hackReadyFlashMs = 0;
static float g_prevOverclockCd = 0.0f;
static DWORD g_overclockReadyFlashMs = 0;
static float g_prevAmbushCd = 0.0f;
static DWORD g_ambushReadyFlashMs = 0;
static bool  g_loggedFirstOverlay = false;

struct OverlayVertex {
    float x, y, z, rhw;
    DWORD color;
};

static const DWORD kOverlayFVF = D3DFVF_XYZRHW | D3DFVF_DIFFUSE;

// Simple 5x7 column-major bitmap font (LSB = top row, 7 bits per column, 5 columns per char)
struct Glyph5x7 {
    char ch;
    uint8_t cols[5];
};

static const Glyph5x7 kFont5x7[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00}},
    {'!', {0x00,0x00,0x5F,0x00,0x00}},
    {'"', {0x00,0x07,0x00,0x07,0x00}},
    {'#', {0x14,0x7F,0x14,0x7F,0x14}},
    {'$', {0x24,0x2A,0x7F,0x2A,0x12}},
    {'%', {0x23,0x13,0x08,0x64,0x62}},
    {'&', {0x36,0x49,0x55,0x22,0x50}},
    {'\'', {0x00,0x05,0x03,0x00,0x00}},
    {'(', {0x00,0x1C,0x22,0x41,0x00}},
    {')', {0x00,0x41,0x22,0x1C,0x00}},
    {'*', {0x14,0x08,0x3E,0x08,0x14}},
    {'+', {0x08,0x08,0x3E,0x08,0x08}},
    {',', {0x00,0x50,0x30,0x00,0x00}},
    {'-', {0x08,0x08,0x08,0x08,0x08}},
    {'.', {0x00,0x60,0x60,0x00,0x00}},
    {'/', {0x20,0x10,0x08,0x04,0x02}},
    {':', {0x00,0x36,0x36,0x00,0x00}},
    {';', {0x00,0x56,0x36,0x00,0x00}},
    {'<', {0x08,0x14,0x22,0x41,0x00}},
    {'=', {0x14,0x14,0x14,0x14,0x14}},
    {'>', {0x41,0x22,0x14,0x08,0x00}},
    {'?', {0x02,0x01,0x51,0x09,0x06}},
    {'[', {0x00,0x7F,0x41,0x41,0x00}},
    {']', {0x00,0x41,0x41,0x7F,0x00}},
    {'_', {0x40,0x40,0x40,0x40,0x40}},
    {'|', {0x00,0x00,0x7F,0x00,0x00}},
    {'~', {0x08,0x04,0x08,0x10,0x08}},
    {'0', {0x3E,0x51,0x49,0x45,0x3E}},
    {'1', {0x00,0x42,0x7F,0x40,0x00}},
    {'2', {0x42,0x61,0x51,0x49,0x46}},
    {'3', {0x21,0x41,0x45,0x4B,0x31}},
    {'4', {0x18,0x14,0x12,0x7F,0x10}},
    {'5', {0x27,0x45,0x45,0x45,0x39}},
    {'6', {0x3C,0x4A,0x49,0x49,0x30}},
    {'7', {0x01,0x71,0x09,0x05,0x03}},
    {'8', {0x36,0x49,0x49,0x49,0x36}},
    {'9', {0x06,0x49,0x49,0x29,0x1E}},
    {'A', {0x7E,0x11,0x11,0x11,0x7E}},
    {'B', {0x7F,0x49,0x49,0x49,0x36}},
    {'C', {0x3E,0x41,0x41,0x41,0x22}},
    {'D', {0x7F,0x41,0x41,0x22,0x1C}},
    {'E', {0x7F,0x49,0x49,0x49,0x41}},
    {'F', {0x7F,0x09,0x09,0x09,0x01}},
    {'G', {0x3E,0x41,0x49,0x49,0x7A}},
    {'H', {0x7F,0x08,0x08,0x08,0x7F}},
    {'I', {0x00,0x41,0x7F,0x41,0x00}},
    {'J', {0x20,0x40,0x41,0x3F,0x01}},
    {'K', {0x7F,0x08,0x14,0x22,0x41}},
    {'L', {0x7F,0x40,0x40,0x40,0x40}},
    {'M', {0x7F,0x02,0x0C,0x02,0x7F}},
    {'N', {0x7F,0x04,0x08,0x10,0x7F}},
    {'O', {0x3E,0x41,0x41,0x41,0x3E}},
    {'P', {0x7F,0x09,0x09,0x09,0x06}},
    {'Q', {0x3E,0x41,0x51,0x21,0x5E}},
    {'R', {0x7F,0x09,0x19,0x29,0x46}},
    {'S', {0x46,0x49,0x49,0x49,0x31}},
    {'T', {0x01,0x01,0x7F,0x01,0x01}},
    {'U', {0x3F,0x40,0x40,0x40,0x3F}},
    {'V', {0x1F,0x20,0x40,0x20,0x1F}},
    {'W', {0x3F,0x40,0x38,0x40,0x3F}},
    {'X', {0x63,0x14,0x08,0x14,0x63}},
    {'Y', {0x07,0x08,0x70,0x08,0x07}},
    {'Z', {0x61,0x51,0x49,0x45,0x43}},
};

static const uint8_t* FindGlyphCols(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    for (size_t i = 0; i < sizeof(kFont5x7) / sizeof(kFont5x7[0]); ++i) {
        if (kFont5x7[i].ch == ch) return kFont5x7[i].cols;
    }
    return kFont5x7[0].cols; // space fallback
}

struct VertexBatch {
    OverlayVertex verts[20480];
    int count = 0;

    void PushQuad(float x, float y, float w, float h, DWORD color) {
        if (count + 6 > (int)(sizeof(verts) / sizeof(verts[0]))) return;
        float x0 = x - 0.5f;
        float y0 = y - 0.5f;
        float x1 = x0 + w;
        float y1 = y0 + h;
        verts[count++] = { x0, y0, 0.0f, 1.0f, color };
        verts[count++] = { x1, y0, 0.0f, 1.0f, color };
        verts[count++] = { x0, y1, 0.0f, 1.0f, color };
        verts[count++] = { x1, y0, 0.0f, 1.0f, color };
        verts[count++] = { x1, y1, 0.0f, 1.0f, color };
        verts[count++] = { x0, y1, 0.0f, 1.0f, color };
    }

    void PushText(float x, float y, float scale, DWORD color, const char* text) {
        if (!text) return;
        float cursorX = x;
        for (const char* p = text; *p; ++p) {
            const uint8_t* cols = FindGlyphCols(*p);
            for (int c = 0; c < 5; ++c) {
                uint8_t colBits = cols[c];
                if (colBits == 0) continue;
                for (int r = 0; r < 7; ++r) {
                    if (colBits & (1u << r)) {
                        PushQuad(cursorX + c * scale, y + r * scale, scale, scale, color);
                    }
                }
            }
            cursorX += 6.0f * scale;
        }
    }
};

static int MeasureTextWidth(const char* text, float scale) {
    if (!text || !*text) return 0;
    int len = (int)strlen(text);
    return (int)((len * 6 - 1) * scale);
}

static void DrawOverlayInternal(IDirect3DDevice9* dev) {
    if (!dev || !g_shm || g_shm->magic != MW_VOICE_MAGIC) return;

    DWORD now = GetTickCount();
    int voiceOn = g_shm->voice_enabled;
    int pttHeld = g_shm->ptt_held;
    int langId = g_shm->language_id;

    // Also detect raw PTT key press when voice_enabled == 0 so user sees why B isn't transmitting
    bool rawPttDown = false;
    int vk = g_shm->ptt_key_vk ? g_shm->ptt_key_vk : g_cfg.ptt_key_vk;
    if (vk > 0 && (GetAsyncKeyState(vk) & 0x8000) != 0) {
        HWND fg = GetForegroundWindow();
        DWORD fgPid = 0;
        if (fg) GetWindowThreadProcessId(fg, &fgPid);
        if (fgPid == GetCurrentProcessId()) {
            rawPttDown = true;
        }
    }

    // Check sidecar freshness (5s heartbeat window)
    int sidecarConn = g_shm->sidecar_connected;
    int aiSpeaking = g_shm->ai_speaking;
    if (sidecarConn != 0 && (uint32_t)(now - g_shm->sidecar_heartbeat_ms) > 5000u) {
        sidecarConn = 0;
        aiSpeaking = 0;
    }

    if (voiceOn && pttHeld) {
        g_lastVisibleTriggerMs = now;
        g_lastTriggerState = 1;
    } else if (!voiceOn && rawPttDown) {
        g_lastVisibleTriggerMs = now;
        g_lastTriggerState = 2;
    }

    bool showRecentHint = (g_lastVisibleTriggerMs != 0 && (now - g_lastVisibleTriggerMs) < 900u);
    bool visible = (voiceOn && (pttHeld || aiSpeaking)) || (!voiceOn && (rawPttDown || (showRecentHint && g_lastTriggerState == 2)));
    bool gpsVisible = (g_shm->in_game != 0 && g_shm->gps_active != 0);

    bool subVisible = false;
    char subSafe[384] = {};
    if (voiceOn && g_shm->subtitles_enabled != 0 && g_shm->subtitle_text[0] != '\0') {
        if (aiSpeaking || g_shm->subtitle_seq != g_lastSubSeq) {
            g_lastSubMs = now;
            g_lastSubSeq = g_shm->subtitle_seq;
        }
        if (aiSpeaking || (g_lastSubMs != 0 && (now - g_lastSubMs) < 3500u)) {
            subVisible = true;
            for (int k = 0; k < 383; ++k) {
                char c = g_shm->subtitle_text[k];
                if (!c) break;
                if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
                subSafe[k] = c;
            }
        }
    } else if (g_shm->subtitle_text[0] == '\0') {
        g_lastSubMs = 0;
    }

    bool musicBannerVisible = false;
    char musicSafe[96] = {};
    if (g_shm->music_banner_seq != g_lastMusicBannerSeq) {
        g_lastMusicBannerSeq = g_shm->music_banner_seq;
        if (g_shm->music_banner_text[0] != '\0') {
            g_lastMusicBannerMs = now;
        }
    }
    if (g_lastMusicBannerMs != 0 && (now - g_lastMusicBannerMs) < 4500u && g_shm->music_banner_text[0] != '\0') {
        musicBannerVisible = true;
        for (int k = 0; k < 95; ++k) {
            char c = g_shm->music_banner_text[k];
            if (!c) break;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            musicSafe[k] = c;
        }
    }

    bool hackVisible = false;
    char hackSafe[64] = {};
    if (g_shm->hack_seq != g_lastHackSeq) {
        g_lastHackSeq = g_shm->hack_seq;
        if (g_shm->hack_popup_text[0] != '\0') {
            g_lastHackPopupMs = now;
        }
    }
    if (g_shm->hack_active != 0 && g_shm->hack_popup_text[0] != '\0') {
        g_lastHackPopupMs = now;
    }
    if ((g_shm->hack_active != 0 || (g_lastHackPopupMs != 0 && (now - g_lastHackPopupMs) < 3600u)) && g_shm->hack_popup_text[0] != '\0') {
        hackVisible = true;
        for (int k = 0; k < 63; ++k) {
            char c = g_shm->hack_popup_text[k];
            if (!c) break;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            hackSafe[k] = c;
        }
    }

    bool overclockVisible = false;
    char overclockSafe[64] = {};
    if (g_shm->overclock_seq != g_lastOverclockSeq) {
        g_lastOverclockSeq = g_shm->overclock_seq;
        if (g_shm->overclock_popup_text[0] != '\0') {
            g_lastOverclockPopupMs = now;
        }
    }
    if (g_shm->overclock_active != 0 && g_shm->overclock_popup_text[0] != '\0') {
        g_lastOverclockPopupMs = now;
    }
    if ((g_shm->overclock_active != 0 || (g_lastOverclockPopupMs != 0 && (now - g_lastOverclockPopupMs) < 3200u)) && g_shm->overclock_popup_text[0] != '\0') {
        overclockVisible = true;
        for (int k = 0; k < 63; ++k) {
            char c = g_shm->overclock_popup_text[k];
            if (!c) break;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            overclockSafe[k] = c;
        }
    }

    float hackCd = g_shm->hack_cooldown_sec;
    if (g_prevHackCd > 0.05f && hackCd <= 0.05f) {
        g_hackReadyFlashMs = now;
    }
    g_prevHackCd = hackCd;
    bool hackReadyFlash = (g_hackReadyFlashMs != 0 && (now - g_hackReadyFlashMs) < 1800u && hackCd <= 0.05f);

    float overclockCd = g_shm->overclock_cooldown_sec;
    if (g_prevOverclockCd > 0.05f && overclockCd <= 0.05f) {
        g_overclockReadyFlashMs = now;
    }
    g_prevOverclockCd = overclockCd;
    bool overclockReadyFlash = (g_overclockReadyFlashMs != 0 && (now - g_overclockReadyFlashMs) < 1800u && overclockCd <= 0.05f);

    bool hackCdShow = (g_shm->in_game != 0) && (hackCd > 0.05f || hackReadyFlash);
    bool overclockCdShow = (g_shm->in_game != 0) && (overclockCd > 0.05f || overclockReadyFlash);

    bool ambushVisible = false;
    char ambushSafe[64] = {};
    if (g_shm->ambush_seq != g_lastAmbushSeq || g_shm->ambush_hit_seq != g_lastAmbushHitSeq) {
        g_lastAmbushSeq = g_shm->ambush_seq;
        g_lastAmbushHitSeq = g_shm->ambush_hit_seq;
        if (g_shm->ambush_popup_text[0] != '\0') {
            g_lastAmbushPopupMs = now;
        }
    }
    if (g_shm->ambush_active != 0 && g_shm->ambush_popup_text[0] != '\0') {
        g_lastAmbushPopupMs = now;
    }
    if ((g_shm->ambush_active != 0 || (g_lastAmbushPopupMs != 0 && (now - g_lastAmbushPopupMs) < 3500u)) && g_shm->ambush_popup_text[0] != '\0') {
        ambushVisible = true;
        for (int k = 0; k < 63; ++k) {
            char c = g_shm->ambush_popup_text[k];
            if (!c) break;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            ambushSafe[k] = c;
        }
    }

    float ambushCd = g_shm->ambush_cooldown_sec;
    if (g_prevAmbushCd > 0.05f && ambushCd <= 0.05f) {
        g_ambushReadyFlashMs = now;
    }
    g_prevAmbushCd = ambushCd;
    bool ambushReadyFlash = (g_ambushReadyFlashMs != 0 && (now - g_ambushReadyFlashMs) < 1800u && ambushCd <= 0.05f);
    bool ambushCdShow = (g_shm->in_game != 0) && (ambushCd > 0.05f || ambushReadyFlash);

    bool cdDockVisible = hackCdShow || overclockCdShow || ambushCdShow;

    bool slipVisible = (g_shm->in_game != 0 && g_shm->slipstream_active > 0);
    bool activeFxVisible = (g_shm->in_game != 0) && (g_shm->hack_active != 0 || g_shm->overclock_active != 0 || g_shm->slipstream_active > 0 || g_shm->ambush_active != 0);

    if (!visible && !gpsVisible && !subVisible && !musicBannerVisible && !hackVisible && !overclockVisible && !ambushVisible && !cdDockVisible && !slipVisible && !activeFxVisible) return;

    D3DVIEWPORT9 vp = {};
    if (FAILED(dev->GetViewport(&vp)) || vp.Width < 320 || vp.Height < 200) {
        return;
    }

    float scale = (vp.Width >= 1920) ? 2.5f : ((vp.Width >= 900) ? 2.0f : 1.5f);
    float padY = 10.0f * (scale * 0.5f);
    float text1H = 7.0f * scale;
    float pillY = (float)vp.Y + 20.0f;
    float pillH = 0.0f;

    static VertexBatch batch;
    batch.count = 0;

    if (visible) {
        char line1[96] = {};
        char line2[72] = {};
        DWORD accentColor = 0xFF00D2FF; // cyan default
        bool animateWave = false;

        if (!voiceOn) {
            accentColor = 0xFFFFB300; // amber
            if (langId == MW_LANG_INDONESIA) {
                strcpy_s(line1, "AI RADIO OFF - AKTIFKAN DI OPTIONS > AUDIO");
            } else {
                strcpy_s(line1, "AI RADIO OFF - ENABLE IN OPTIONS > AUDIO");
            }
        } else if (pttHeld) {
            if (sidecarConn == 2) {
                accentColor = 0xFF00E676; // bright green-cyan
                animateWave = true;
                if (langId == MW_LANG_INDONESIA) {
                    strcpy_s(line1, "MIC ON [B] - BICARA SEKARANG...");
                } else {
                    strcpy_s(line1, "MIC ON [B] - LISTENING...");
                }
            } else if (sidecarConn == 1) {
                accentColor = 0xFFFFC107; // amber
                if (langId == MW_LANG_INDONESIA) {
                    strcpy_s(line1, "MIC [B] - MENGHUBUNGKAN GEMINI AI...");
                } else {
                    strcpy_s(line1, "MIC [B] - CONNECTING GEMINI AI...");
                }
            } else {
                accentColor = 0xFFFF5252; // coral red
                if (langId == MW_LANG_INDONESIA) {
                    strcpy_s(line1, "MIC [B] - AI OFFLINE (CEK API KEY)");
                } else {
                    strcpy_s(line1, "MIC [B] - AI OFFLINE (CHECK API KEY)");
                }
                if (g_shm->sidecar_status_text[0] != '\0') {
                    size_t k = 0;
                    for (; k < sizeof(line2) - 1 && k < sizeof(g_shm->sidecar_status_text); ++k) {
                        char c = g_shm->sidecar_status_text[k];
                        if (!c) break;
                        line2[k] = c;
                    }
                    line2[k] = '\0';
                }
            }
        } else if (aiSpeaking) {
            accentColor = 0xFF00D2FF; // cyan
            animateWave = true;
            if (langId == MW_LANG_INDONESIA) {
                strcpy_s(line1, "AI RADIO [ID] - CROSSLINK MENJAWAB");
            } else {
                strcpy_s(line1, "AI RADIO [EN] - CROSSLINK SPEAKING");
            }
        }

        int text1W = MeasureTextWidth(line1, scale);
        int text2W = line2[0] ? MeasureTextWidth(line2, scale * 0.8f) : 0;
        int maxTextW = (text1W > text2W) ? text1W : text2W;

        float iconAreaW = 28.0f * (scale * 0.5f);
        float waveAreaW = animateWave ? (36.0f * (scale * 0.5f)) : 0.0f;
        float padX = 16.0f * (scale * 0.5f);

        float pillW = padX * 2.0f + iconAreaW + (float)maxTextW + (animateWave ? (waveAreaW + 10.0f) : 0.0f);
        float text2H = line2[0] ? (7.0f * scale * 0.8f + 6.0f) : 0.0f;
        pillH = padY * 2.0f + text1H + text2H;

        float pillX = (float)vp.X + ((float)vp.Width - pillW) * 0.5f;

        // Outer shadow/border & dark translucent pill body
        batch.PushQuad(pillX - 1.0f, pillY - 1.0f, pillW + 2.0f, pillH + 2.0f, 0xA0000000);
        batch.PushQuad(pillX, pillY, pillW, pillH, 0xDC0C121C);
        // Top & bottom thin accent bars
        batch.PushQuad(pillX, pillY, pillW, 2.5f, accentColor);
        batch.PushQuad(pillX, pillY + pillH - 2.0f, pillW, 2.0f, (accentColor & 0x00FFFFFF) | 0x88000000);

        // Pulsing status dot on left
        float pulse = 0.55f + 0.45f * sinf((float)now * 0.012f);
        DWORD dotAlpha = (DWORD)(140.0f + 115.0f * pulse);
        DWORD dotColor = (accentColor & 0x00FFFFFF) | (dotAlpha << 24);
        float dotSize = 6.0f * scale;
        float dotX = pillX + padX;
        float dotY = pillY + padY + (text1H - dotSize) * 0.5f;
        batch.PushQuad(dotX - 1.0f, dotY - 1.0f, dotSize + 2.0f, dotSize + 2.0f, (accentColor & 0x00FFFFFF) | 0x55000000);
        batch.PushQuad(dotX, dotY, dotSize, dotSize, dotColor);

        // Text line 1 (and optional line 2)
        float textX = dotX + iconAreaW;
        float textY = pillY + padY;
        batch.PushText(textX, textY, scale, 0xFFF4F8FF, line1);
        if (line2[0]) {
            batch.PushText(textX, textY + text1H + 6.0f, scale * 0.8f, 0xFFFFB0B0, line2);
        }

        // Animated equalizer bars when active
        if (animateWave) {
            float wx = textX + (float)maxTextW + 12.0f;
            float wyBase = textY + text1H;
            for (int b = 0; b < 5; ++b) {
                float hNorm = 0.25f + 0.75f * fabsf(sinf((float)now * 0.014f + (float)b * 1.15f));
                float bh = text1H * hNorm;
                if (bh < 2.0f) bh = 2.0f;
                batch.PushQuad(wx + b * 6.0f, wyBase - bh, 3.5f, bh, accentColor);
            }
        }
    }

    if (gpsVisible) {
        float dx = g_shm->gps_target[0] - g_shm->pos[0];
        float dz = g_shm->gps_target[2] - g_shm->pos[2];
        float dist = sqrtf(dx * dx + dz * dz);

        float fx = g_shm->fwd[0];
        float fz = g_shm->fwd[2];
        float flen = sqrtf(fx * fx + fz * fz);
        const char* dirStr = (langId == MW_LANG_INDONESIA) ? "LURUS" : "STRAIGHT";
        if (flen > 1e-4f && dist > 1.0f) {
            fx /= flen;
            fz /= flen;
            float ux = dx / dist;
            float uz = dz / dist;
            float dot = fx * ux + fz * uz;
            float cross = fx * uz - fz * ux;
            if (dot >= 0.85f) {
                dirStr = (langId == MW_LANG_INDONESIA) ? "LURUS" : "STRAIGHT";
            } else if (dot <= -0.75f) {
                dirStr = (langId == MW_LANG_INDONESIA) ? "PUTAR BALIK" : "U-TURN";
            } else if (cross >= 0.0f && dot >= 0.25f) {
                dirStr = (langId == MW_LANG_INDONESIA) ? "SERONG KANAN >" : "BEAR RIGHT >";
            } else if (cross >= 0.0f) {
                dirStr = (langId == MW_LANG_INDONESIA) ? "BELOK KANAN >>" : "TURN RIGHT >>";
            } else if (dot >= 0.25f) {
                dirStr = (langId == MW_LANG_INDONESIA) ? "< SERONG KIRI" : "< BEAR LEFT";
            } else {
                dirStr = (langId == MW_LANG_INDONESIA) ? "<< BELOK KIRI" : "<< TURN LEFT";
            }
        }

        char safeLbl[32] = {};
        for (int k = 0; k < 28; ++k) {
            char c = g_shm->gps_label[k];
            if (!c) break;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            safeLbl[k] = c;
        }
        if (!safeLbl[0]) {
            strcpy_s(safeLbl, "ESCAPE ROUTE");
        }

        char gpsText[96] = {};
        sprintf_s(gpsText, "GPS: %s | %dM | %s", safeLbl, (int)(dist + 0.5f), dirStr);

        float gpsScale = scale * 0.9f;
        int gpsTextW = MeasureTextWidth(gpsText, gpsScale);
        float gpsPadX = 14.0f * (scale * 0.5f);
        float gpsPadY = 8.0f * (scale * 0.5f);
        float gpsTextH = 7.0f * gpsScale;
        float gpsW = gpsPadX * 2.0f + (float)gpsTextW;
        float gpsH = gpsPadY * 2.0f + gpsTextH;
        float gpsX = (float)vp.X + ((float)vp.Width - gpsW) * 0.5f;
        float gpsY = visible ? (pillY + pillH + 10.0f) : ((float)vp.Y + 20.0f);

        DWORD gpsAccent = 0xFFFF9100; // NFSMW tactical orange
        batch.PushQuad(gpsX - 1.0f, gpsY - 1.0f, gpsW + 2.0f, gpsH + 2.0f, 0xA0000000);
        batch.PushQuad(gpsX, gpsY, gpsW, gpsH, 0xDC121418);
        batch.PushQuad(gpsX, gpsY, gpsW, 2.5f, gpsAccent);
        batch.PushQuad(gpsX, gpsY + gpsH - 2.0f, gpsW, 2.0f, (gpsAccent & 0x00FFFFFF) | 0x88000000);
        batch.PushText(gpsX + gpsPadX, gpsY + gpsPadY, gpsScale, 0xFFFFE0B2, gpsText);
    }

    if (musicBannerVisible) {
        char musicLine[112] = {};
        sprintf_s(musicLine, "YT MUSIC: %s", musicSafe);
        float mScale = scale * 0.85f;
        int mTextW = MeasureTextWidth(musicLine, mScale);
        float mPadX = 14.0f * (scale * 0.5f);
        float mPadY = 7.0f * (scale * 0.5f);
        float mW = mPadX * 2.0f + (float)mTextW;
        float mH = mPadY * 2.0f + 7.0f * mScale;
        float mX = (float)vp.X + ((float)vp.Width - mW) * 0.5f;
        float mY = (float)vp.Y + 20.0f;
        if (visible) mY = pillY + pillH + 10.0f;
        if (gpsVisible) mY += (scale * 0.9f * 7.0f + 16.0f * (scale * 0.5f) + 10.0f);

        DWORD mAccent = 0xFFB388FF;
        batch.PushQuad(mX - 1.0f, mY - 1.0f, mW + 2.0f, mH + 2.0f, 0xA0000000);
        batch.PushQuad(mX, mY, mW, mH, 0xDC12101C);
        batch.PushQuad(mX, mY, mW, 2.0f, mAccent);
        batch.PushText(mX + mPadX, mY + mPadY, mScale, 0xFFE8DCFF, musicLine);
    }

    if (hackVisible) {
        char hackHeader[48] = {};
        if (g_shm->hack_active != 0) {
            float rem = g_shm->hack_remaining_sec;
            if (rem < 0.0f) rem = 0.0f;
            if (langId == MW_LANG_ENGLISH) {
                sprintf_s(hackHeader, "[ECU HACK ACTIVE - %.1FS]", rem);
            } else {
                sprintf_s(hackHeader, "[ECU HACK AKTIF - %.1FS]", rem);
            }
        } else {
            if (langId == MW_LANG_ENGLISH) {
                strcpy_s(hackHeader, "[ECU HACK COMPLETE]");
            } else {
                strcpy_s(hackHeader, "[ECU HACK SELESAI]");
            }
        }

        float hHdrScale = scale * 0.72f;
        float hBodyScale = scale * 0.92f;
        int hdrW = MeasureTextWidth(hackHeader, hHdrScale);
        int bodyW = MeasureTextWidth(hackSafe, hBodyScale);
        int contentW = (hdrW > bodyW) ? hdrW : bodyW;
        float hPadX = 18.0f * (scale * 0.5f);
        float hPadY = 9.0f * (scale * 0.5f);
        float hdrH = 7.0f * hHdrScale;
        float bodyH = 7.0f * hBodyScale;
        float hW = hPadX * 2.0f + (float)contentW;
        float hH = hPadY * 2.0f + hdrH + 6.0f + bodyH + 7.0f;
        float hX = (float)vp.X + ((float)vp.Width - hW) * 0.5f;
        float hY = (float)vp.Y + 20.0f;
        if (visible) hY = pillY + pillH + 10.0f;
        if (gpsVisible) hY += (scale * 0.9f * 7.0f + 16.0f * (scale * 0.5f) + 10.0f);
        if (musicBannerVisible) hY += (scale * 0.85f * 7.0f + 14.0f * (scale * 0.5f) + 10.0f);

        DWORD hAccent = 0xFFFF2E4C;
        DWORD hGlow = 0xFFFF9100;
        batch.PushQuad(hX - 1.5f, hY - 1.5f, hW + 3.0f, hH + 3.0f, 0xB8000000);
        batch.PushQuad(hX, hY, hW, hH, 0xE61C0910);
        batch.PushQuad(hX, hY, hW, 2.5f, hAccent);
        batch.PushText(hX + (hW - (float)hdrW) * 0.5f, hY + hPadY, hHdrScale, hGlow, hackHeader);
        batch.PushText(hX + (hW - (float)bodyW) * 0.5f, hY + hPadY + hdrH + 6.0f, hBodyScale, 0xFFFFEBEE, hackSafe);

        float ratio = (g_shm->hack_active != 0) ? (g_shm->hack_remaining_sec / 3.0f) : 0.0f;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        batch.PushQuad(hX + 4.0f, hY + hH - 5.0f, hW - 8.0f, 3.0f, 0x44FFFFFF);
        if (ratio > 0.01f) {
            batch.PushQuad(hX + 4.0f, hY + hH - 5.0f, (hW - 8.0f) * ratio, 3.0f, hAccent);
        }
    }

    if (overclockVisible) {
        char ocHeader[48] = {};
        if (g_shm->overclock_active != 0) {
            float rem = g_shm->overclock_remaining_sec;
            if (rem < 0.0f) rem = 0.0f;
            sprintf_s(ocHeader, "[OVERCLOCK NITRO - %.1FS]", rem);
        } else {
            strcpy_s(ocHeader, (langId == MW_LANG_ENGLISH) ? "[OVERCLOCK COMPLETE]" : "[OVERCLOCK SELESAI]");
        }

        float oHdrScale = scale * 0.72f;
        float oBodyScale = scale * 0.90f;
        int hdrW = MeasureTextWidth(ocHeader, oHdrScale);
        int bodyW = MeasureTextWidth(overclockSafe, oBodyScale);
        int contentW = (hdrW > bodyW) ? hdrW : bodyW;
        float oPadX = 18.0f * (scale * 0.5f);
        float oPadY = 9.0f * (scale * 0.5f);
        float hdrH = 7.0f * oHdrScale;
        float bodyH = 7.0f * oBodyScale;
        float oW = oPadX * 2.0f + (float)contentW;
        float oH = oPadY * 2.0f + hdrH + 6.0f + bodyH + 7.0f;
        float oX = (float)vp.X + ((float)vp.Width - oW) * 0.5f;
        float oY = (float)vp.Y + 20.0f;
        if (visible) oY = pillY + pillH + 10.0f;
        if (gpsVisible) oY += (scale * 0.9f * 7.0f + 16.0f * (scale * 0.5f) + 10.0f);
        if (musicBannerVisible) oY += (scale * 0.85f * 7.0f + 14.0f * (scale * 0.5f) + 10.0f);
        if (hackVisible) oY += (scale * 0.72f * 7.0f + scale * 0.92f * 7.0f + 18.0f * (scale * 0.5f) + 23.0f);

        DWORD oAccent = 0xFF00E5FF;
        batch.PushQuad(oX - 1.5f, oY - 1.5f, oW + 3.0f, oH + 3.0f, 0xB8000000);
        batch.PushQuad(oX, oY, oW, oH, 0xE6071824);
        batch.PushQuad(oX, oY, oW, 2.5f, oAccent);
        batch.PushText(oX + (oW - (float)hdrW) * 0.5f, oY + oPadY, oHdrScale, 0xFF80F3FF, ocHeader);
        batch.PushText(oX + (oW - (float)bodyW) * 0.5f, oY + oPadY + hdrH + 6.0f, oBodyScale, 0xFFE6FAFF, overclockSafe);

        float ratio = (g_shm->overclock_active != 0) ? (g_shm->overclock_remaining_sec / 2.5f) : 0.0f;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        batch.PushQuad(oX + 4.0f, oY + oH - 5.0f, oW - 8.0f, 3.0f, 0x44FFFFFF);
        if (ratio > 0.01f) {
            batch.PushQuad(oX + 4.0f, oY + oH - 5.0f, (oW - 8.0f) * ratio, 3.0f, oAccent);
        }
    }

    if (ambushVisible) {
        char amHeader[48] = {};
        if (g_shm->ambush_active != 0) {
            float rem = g_shm->ambush_remaining_sec;
            if (rem < 0.0f) rem = 0.0f;
            sprintf_s(amHeader, "[CREW AMBUSH - %.1FS]", rem);
        } else {
            strcpy_s(amHeader, (langId == MW_LANG_ENGLISH) ? "[CREW AMBUSH - DIRECT HIT!]" : "[CREW AMBUSH - TARGET TERTABRAK!]");
        }

        float aHdrScale = scale * 0.72f;
        float aBodyScale = scale * 0.90f;
        int hdrW = MeasureTextWidth(amHeader, aHdrScale);
        int bodyW = MeasureTextWidth(ambushSafe, aBodyScale);
        int contentW = (hdrW > bodyW) ? hdrW : bodyW;
        float aPadX = 18.0f * (scale * 0.5f);
        float aPadY = 9.0f * (scale * 0.5f);
        float hdrH = 7.0f * aHdrScale;
        float bodyH = 7.0f * aBodyScale;
        float aW = aPadX * 2.0f + (float)contentW;
        float aH = aPadY * 2.0f + hdrH + 6.0f + bodyH + 7.0f;
        float aX = (float)vp.X + ((float)vp.Width - aW) * 0.5f;
        float aY = (float)vp.Y + 20.0f;
        if (visible) aY = pillY + pillH + 10.0f;
        if (gpsVisible) aY += (scale * 0.9f * 7.0f + 16.0f * (scale * 0.5f) + 10.0f);
        if (musicBannerVisible) aY += (scale * 0.85f * 7.0f + 14.0f * (scale * 0.5f) + 10.0f);
        if (hackVisible) aY += (scale * 0.72f * 7.0f + scale * 0.92f * 7.0f + 18.0f * (scale * 0.5f) + 23.0f);
        if (overclockVisible) aY += (scale * 0.72f * 7.0f + scale * 0.90f * 7.0f + 18.0f * (scale * 0.5f) + 23.0f);

        DWORD aAccent = 0xFFD500F9;
        DWORD aGold = 0xFFFFD740;
        batch.PushQuad(aX - 1.5f, aY - 1.5f, aW + 3.0f, aH + 3.0f, 0xB8000000);
        batch.PushQuad(aX, aY, aW, aH, 0xE6180A22);
        batch.PushQuad(aX, aY, aW, 2.5f, aAccent);
        batch.PushText(aX + (aW - (float)hdrW) * 0.5f, aY + aPadY, aHdrScale, aGold, amHeader);
        batch.PushText(aX + (aW - (float)bodyW) * 0.5f, aY + aPadY + hdrH + 6.0f, aBodyScale, 0xFFFCE8FF, ambushSafe);

        float ratio = (g_shm->ambush_active != 0) ? (g_shm->ambush_remaining_sec / 10.0f) : 0.0f;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        batch.PushQuad(aX + 4.0f, aY + aH - 5.0f, aW - 8.0f, 3.0f, 0x44FFFFFF);
        if (ratio > 0.01f) {
            batch.PushQuad(aX + 4.0f, aY + aH - 5.0f, (aW - 8.0f) * ratio, 3.0f, aGold);
        }
    }

    if (cdDockVisible) {
        float cdScale = scale * 0.72f;
        float cdPadX = 12.0f * (scale * 0.5f);
        float cdPadY = 7.0f * (scale * 0.5f);
        float cdTextH = 7.0f * cdScale;
        float cdCardH = cdPadY * 2.0f + cdTextH + 6.0f;
        float cdX = (float)vp.X + 22.0f;
        float cdY = (float)vp.Y + 22.0f;

        auto drawCdCard = [&](const char* label, float ratio, DWORD accent, DWORD textCol) {
            int tw = MeasureTextWidth(label, cdScale);
            float cw = cdPadX * 2.0f + (float)(tw > 140 ? tw : 140);
            batch.PushQuad(cdX - 1.0f, cdY - 1.0f, cw + 2.0f, cdCardH + 2.0f, 0x99000000);
            batch.PushQuad(cdX, cdY, cw, cdCardH, 0xD80C121C);
            batch.PushQuad(cdX, cdY, cw, 2.0f, accent);
            batch.PushText(cdX + cdPadX, cdY + cdPadY, cdScale, textCol, label);
            if (ratio < 0.0f) ratio = 0.0f;
            if (ratio > 1.0f) ratio = 1.0f;
            batch.PushQuad(cdX + 4.0f, cdY + cdCardH - 4.0f, cw - 8.0f, 2.5f, 0x38FFFFFF);
            batch.PushQuad(cdX + 4.0f, cdY + cdCardH - 4.0f, (cw - 8.0f) * ratio, 2.5f, accent);
            cdY += cdCardH + 8.0f;
        };

        if (hackCdShow) {
            char buf[48] = {};
            if (hackReadyFlash) {
                strcpy_s(buf, (langId == MW_LANG_ENGLISH) ? "ECU HACK READY!" : "ECU HACK SIAP!");
                drawCdCard(buf, 1.0f, 0xFF00E676, 0xFFB9F6CA);
            } else {
                sprintf_s(buf, "ECU HACK CD: %.1FS", hackCd);
                drawCdCard(buf, 1.0f - (hackCd / 20.0f), 0xFFFF2E4C, 0xFFFFCDD2);
            }
        }
        if (overclockCdShow) {
            char buf[48] = {};
            if (overclockReadyFlash) {
                strcpy_s(buf, (langId == MW_LANG_ENGLISH) ? "OVERCLOCK READY!" : "OVERCLOCK SIAP!");
                drawCdCard(buf, 1.0f, 0xFF00E676, 0xFFB9F6CA);
            } else {
                sprintf_s(buf, "OVERCLOCK CD: %.1FS", overclockCd);
                drawCdCard(buf, 1.0f - (overclockCd / 30.0f), 0xFF00E5FF, 0xFFB2EBF2);
            }
        }
        if (ambushCdShow) {
            char buf[48] = {};
            if (ambushReadyFlash) {
                strcpy_s(buf, (langId == MW_LANG_ENGLISH) ? "CREW AMBUSH READY!" : "CREW AMBUSH SIAP!");
                drawCdCard(buf, 1.0f, 0xFF00E676, 0xFFB9F6CA);
            } else {
                sprintf_s(buf, "CREW AMBUSH CD: %.1FS", ambushCd);
                drawCdCard(buf, 1.0f - (ambushCd / 30.0f), 0xFFD500F9, 0xFFF3C6FF);
            }
        }
    }

    if (slipVisible) {
        char slipTargetSafe[32] = {};
        for (int k = 0; k < 24; ++k) {
            char c = g_shm->slipstream_target[k];
            if (!c) break;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            slipTargetSafe[k] = c;
        }
        if (!slipTargetSafe[0]) strcpy_s(slipTargetSafe, "RIVAL");

        char slipText[80] = {};
        DWORD sAccent = 0xFFFFB300;
        if (g_shm->slipstream_active == 2) {
            sAccent = 0xFFFF6D00;
            strcpy_s(slipText, (langId == MW_LANG_ENGLISH)
                ? "SLINGSHOT ACTIVE! OVERTAKE NOW!"
                : "SLINGSHOT AKTIF! SALIP SEKARANG!");
        } else {
            int pct = (int)(g_shm->slipstream_charge * 100.0f + 0.5f);
            if (pct < 0) pct = 0;
            if (pct > 100) pct = 100;
            int dm = (int)(g_shm->slipstream_dist_m + 0.5f);
            sprintf_s(slipText, "SLIPSTREAM: %s (%dM) - %d%%", slipTargetSafe, dm, pct);
        }

        float sScale = scale * 0.80f;
        int stw = MeasureTextWidth(slipText, sScale);
        float sPadX = 16.0f * (scale * 0.5f);
        float sPadY = 7.0f * (scale * 0.5f);
        float sW = sPadX * 2.0f + (float)(stw > 220 ? stw : 220);
        float sH = sPadY * 2.0f + 7.0f * sScale + 7.0f;
        float sX = (float)vp.X + ((float)vp.Width - sW) * 0.5f;
        float sY = (float)vp.Y + (float)vp.Height - sH - (subVisible ? 124.0f : 26.0f);

        batch.PushQuad(sX - 1.0f, sY - 1.0f, sW + 2.0f, sH + 2.0f, 0xA0000000);
        batch.PushQuad(sX, sY, sW, sH, 0xDC161006);
        batch.PushQuad(sX, sY, sW, 2.0f, sAccent);
        batch.PushText(sX + (sW - (float)stw) * 0.5f, sY + sPadY, sScale, 0xFFFFECB3, slipText);

        float sr = (g_shm->slipstream_active == 2) ? 1.0f : g_shm->slipstream_charge;
        if (sr < 0.0f) sr = 0.0f;
        if (sr > 1.0f) sr = 1.0f;
        batch.PushQuad(sX + 6.0f, sY + sH - 5.0f, sW - 12.0f, 3.0f, 0x38FFFFFF);
        batch.PushQuad(sX + 6.0f, sY + sH - 5.0f, (sW - 12.0f) * sr, 3.0f, sAccent);
    }

    // Active full-screen edge visual effects (non-blocking)
    if (activeFxVisible) {
        float vx0 = (float)vp.X;
        float vy0 = (float)vp.Y;
        float vw = (float)vp.Width;
        float vh = (float)vp.Height;

        // 1. Overclock Nitro: electric-cyan turbo speed-streaks along left & right edges
        if (g_shm->overclock_active != 0) {
            float t = (float)now * 0.022f;
            for (int i = 0; i < 10; ++i) {
                float phase = fmodf(t + (float)i * 0.63f, 1.0f);
                float yPos = vy0 + (0.12f + 0.76f * ((float)i / 10.0f)) * vh;
                float len = 36.0f + 78.0f * (0.5f + 0.5f * sinf((float)now * 0.019f + (float)i * 1.3f));
                float thick = (i % 2 == 0) ? 3.0f : 2.0f;
                DWORD a = (DWORD)(95.0f + 95.0f * (1.0f - phase));
                DWORD col = 0x0000E5FF | (a << 24);
                batch.PushQuad(vx0 + phase * 18.0f, yPos, len, thick, col);
                batch.PushQuad(vx0 + vw - phase * 18.0f - len, yPos, len, thick, col);
            }
            // Top & bottom subtle cyan neon edge glow
            batch.PushQuad(vx0, vy0, vw, 3.0f, 0x8800E5FF);
            batch.PushQuad(vx0, vy0 + vh - 3.0f, vw, 3.0f, 0x8800E5FF);
        }

        // 2. Slipstream / Slingshot: golden-amber aerodynamic wind lines along edges
        if (g_shm->slipstream_active > 0) {
            bool isSling = (g_shm->slipstream_active == 2);
            float intensity = isSling ? 1.0f : (0.35f + 0.65f * g_shm->slipstream_charge);
            float spd = isSling ? 0.026f : 0.015f;
            for (int i = 0; i < 8; ++i) {
                float yPos = vy0 + (0.16f + 0.68f * ((float)i / 8.0f)) * vh;
                float wave = 0.5f + 0.5f * sinf((float)now * spd + (float)i * 0.95f);
                float len = (24.0f + 56.0f * wave) * intensity;
                DWORD a = (DWORD)((isSling ? 185.0f : 120.0f) * intensity);
                DWORD col = (isSling ? 0x00FF6D00u : 0x00FFB300u) | (a << 24);
                batch.PushQuad(vx0 + 4.0f, yPos, len, 2.5f, col);
                batch.PushQuad(vx0 + vw - 4.0f - len, yPos, len, 2.5f, col);
            }
        }

        // 3. ECU Hack Active: pulsing crimson cyber corner brackets
        if (g_shm->hack_active != 0) {
            float p = 0.55f + 0.45f * sinf((float)now * 0.018f);
            DWORD ha = (DWORD)(140.0f + 100.0f * p);
            DWORD hCol = 0x00FF2E4C | (ha << 24);
            float brk = 36.0f;
            float th = 3.5f;
            float m = 10.0f;
            // Top-left, Top-right, Bottom-left, Bottom-right brackets
            batch.PushQuad(vx0 + m, vy0 + m, brk, th, hCol);
            batch.PushQuad(vx0 + m, vy0 + m, th, brk, hCol);
            batch.PushQuad(vx0 + vw - m - brk, vy0 + m, brk, th, hCol);
            batch.PushQuad(vx0 + vw - m - th, vy0 + m, th, brk, hCol);
            batch.PushQuad(vx0 + m, vy0 + vh - m - th, brk, th, hCol);
            batch.PushQuad(vx0 + m, vy0 + vh - m - brk, th, brk, hCol);
            batch.PushQuad(vx0 + vw - m - brk, vy0 + vh - m - th, brk, th, hCol);
            batch.PushQuad(vx0 + vw - m - th, vy0 + vh - m - brk, th, brk, hCol);
        }

        // 4. Crew Ambush Active: pulsing violet-gold intercept bars on top/bottom edges
        if (g_shm->ambush_active != 0) {
            float ap = 0.55f + 0.45f * sinf((float)now * 0.015f);
            DWORD aa = (DWORD)(110.0f + 90.0f * ap);
            DWORD aCol = 0x00D500F9 | (aa << 24);
            batch.PushQuad(vx0, vy0 + 3.0f, vw, 2.5f, aCol);
            batch.PushQuad(vx0, vy0 + vh - 5.5f, vw, 2.5f, aCol);
        }
    }

    if (subVisible) {
        float subScale = scale * 0.9f;
        float lblScale = scale * 0.7f;
        int maxCols = (int)(((float)vp.Width * 0.78f) / (6.0f * subScale));
        if (maxCols < 36) maxCols = 36;
        if (maxCols > 72) maxCols = 72;

        char lines[3][80] = {};
        int lineCount = 0;
        const char* cur = subSafe;
        while (*cur && lineCount < 3) {
            while (*cur == ' ') ++cur;
            if (!*cur) break;
            int len = (int)strlen(cur);
            if (len <= maxCols) {
                int cpy = len < 79 ? len : 79;
                memcpy(lines[lineCount], cur, cpy);
                lines[lineCount][cpy] = '\0';
                ++lineCount;
                break;
            }
            int brk = maxCols;
            while (brk > maxCols / 2 && cur[brk] != ' ') --brk;
            if (cur[brk] != ' ') brk = maxCols;
            int cpy = brk < 79 ? brk : 79;
            memcpy(lines[lineCount], cur, cpy);
            lines[lineCount][cpy] = '\0';
            ++lineCount;
            cur += brk;
        }

        if (lineCount > 0) {
            const char* spkLbl = "CROSSLINK:";
            int maxW = MeasureTextWidth(spkLbl, lblScale);
            for (int i = 0; i < lineCount; ++i) {
                int lw = MeasureTextWidth(lines[i], subScale);
                if (lw > maxW) maxW = lw;
            }
            float subPadX = 18.0f * (scale * 0.5f);
            float subPadY = 9.0f * (scale * 0.5f);
            float lblH = 7.0f * lblScale;
            float lineH = 7.0f * subScale;
            float lineGap = 6.0f;
            float subW = subPadX * 2.0f + (float)maxW;
            float subH = subPadY * 2.0f + lblH + 5.0f + (float)lineCount * lineH + (float)(lineCount - 1) * lineGap;
            float subX = (float)vp.X + ((float)vp.Width - subW) * 0.5f;
            float subY = (float)vp.Y + (float)vp.Height - subH - 26.0f;

            DWORD subAccent = 0xFF00D2FF;
            batch.PushQuad(subX - 1.0f, subY - 1.0f, subW + 2.0f, subH + 2.0f, 0xB0000000);
            batch.PushQuad(subX, subY, subW, subH, 0xD80A101A);
            batch.PushQuad(subX, subY, subW, 2.0f, subAccent);

            batch.PushText(subX + subPadX, subY + subPadY, lblScale, 0xFF5CE1FF, spkLbl);
            float ly = subY + subPadY + lblH + 5.0f;
            for (int i = 0; i < lineCount; ++i) {
                int lw = MeasureTextWidth(lines[i], subScale);
                float lx = subX + (subW - (float)lw) * 0.5f;
                batch.PushText(lx, ly, subScale, 0xFFF6FAFF, lines[i]);
                ly += lineH + lineGap;
            }
        }
    }

    IDirect3DStateBlock9* sb = nullptr;
    if (FAILED(dev->CreateStateBlock(D3DSBT_ALL, &sb)) || !sb) {
        return;
    }
    sb->Capture();

    dev->SetVertexShader(nullptr);
    dev->SetPixelShader(nullptr);
    dev->SetTexture(0, nullptr);
    dev->SetFVF(kOverlayFVF);
    dev->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    dev->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    dev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    dev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    dev->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
    dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    dev->SetRenderState(D3DRS_LIGHTING, FALSE);
    dev->SetRenderState(D3DRS_FOGENABLE, FALSE);
    dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
    dev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    dev->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
    dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
    dev->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    dev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    dev->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);

    if (batch.count >= 3) {
        dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)(batch.count / 3), batch.verts, sizeof(OverlayVertex));
    }

    sb->Apply();
    sb->Release();

    if (!g_loggedFirstOverlay) {
        g_loggedFirstOverlay = true;
        LogMsg("D3D9 overlay rendered OK (%lux%lu)", (unsigned long)vp.Width, (unsigned long)vp.Height);
    }
}

static void DrawOverlaySafe(IDirect3DDevice9* dev) {
    __try {
        DrawOverlayInternal(dev);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

static HRESULT __stdcall DrawOverlayAndCallEndScene(IDirect3DDevice9* dev) {
    DrawOverlaySafe(dev);
    return dev->EndScene();
}

static __declspec(naked) void Hook_BeforeEndScene() {
    __asm {
        push eax
        call DrawOverlayAndCallEndScene
        jmp  kEndSceneReturnAddr
    }
}

} // namespace

bool InstallOverlayHook() {
    const uint8_t expected[7] = { 0x50, 0xFF, 0x92, 0xA8, 0x00, 0x00, 0x00 };
    if (memcmp((const void*)kEndSceneHookAddr, expected, sizeof(expected)) != 0) {
        LogMsg("Overlay hook aborted: unexpected bytes at 0x%08X", (unsigned)kEndSceneHookAddr);
        return false;
    }
    if (!g_hookEndScene.Install(kEndSceneHookAddr, (void*)&Hook_BeforeEndScene, 7)) {
        LogMsg("Failed to install D3D9 EndScene overlay hook!");
        return false;
    }
    LogMsg("D3D9 EndScene overlay hook installed at 0x%08X", (unsigned)kEndSceneHookAddr);
    return true;
}

void UninstallOverlayHook() {
    g_hookEndScene.Uninstall();
}
