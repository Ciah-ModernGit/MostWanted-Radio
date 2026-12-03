#pragma once

#include <stdint.h>

#define MW_VOICE_SHM_NAME "Local\\NFSMW_GeminiVoice_SHM_v1"
#define MW_VOICE_MAGIC 0x4D575631u /* 'MWV1' */
#define MW_VOICE_VERSION 1u

#define MW_MAX_RACERS 8
#define MW_MAX_COPS 16
#define MW_MAX_ROADBLOCKS 8
#define MW_MAX_TRACKS 32

enum MWVoiceLanguage : int32_t {
    MW_LANG_ENGLISH = 0,
    MW_LANG_INDONESIA = 1,
};

enum MWNosState : int32_t {
    MW_NOS_NONE = 0,
    MW_NOS_FULL = 1,
    MW_NOS_ACTIVE = 2,
    MW_NOS_RECHARGING = 3,
    MW_NOS_COOLDOWN_DELAY = 4,
};

enum MWCommandType : int32_t {
    MW_CMD_NONE = 0,
    MW_CMD_SET_GPS = 1,
    MW_CMD_CLEAR_GPS = 2,
    MW_CMD_SHOW_HUD = 3,
    MW_CMD_SET_LANG = 4,
    MW_CMD_SET_VOICE_VOL = 5,
    MW_CMD_SET_SUBTITLES = 6,
    MW_CMD_HACK_VEHICLE = 7,
    MW_CMD_OVERCLOCK_NITRO = 8,
    MW_CMD_CALL_FRIEND_RAM = 9,
};

enum MWMusicCmdType : int32_t {
    MW_MUSIC_CMD_NONE = 0,
    MW_MUSIC_CMD_NEXT = 1,
    MW_MUSIC_CMD_PLAY_HASH = 2,
    MW_MUSIC_CMD_SET_VOL = 3,
    MW_MUSIC_CMD_MUTE = 4,
    MW_MUSIC_CMD_UNMUTE = 5,
};

#pragma pack(push, 4)

struct MWRacerEntry {
    int32_t rank;
    int32_t is_player;
    float pos[3];
    float speed_kmh;
    float dist_3d;
    float signed_ahead_m;
    char name[32];
    char car_model[32];       /* IVehicle::GetVehicleName() e.g. "bmwm3gtre46" */
    char rim_name[32];        /* Front wheel/rim localized name or "Stock" */
    int8_t upg_tires;         /* 0=Stock, 1=Street, 2=Pro, 3=Super Pro, 4=Ultimate */
    int8_t upg_brakes;
    int8_t upg_chassis;
    int8_t upg_transmission;
    int8_t upg_engine;
    int8_t upg_induction;
    int8_t upg_nos;
    uint8_t junkman_mask;     /* bits 0..6: Tires..NOS Junkman */
    uint8_t tire_damage[4];   /* FL, FR, RL, RR: 0=OK, 1=Punctured, 2=Blown */
    int32_t blown_tires;      /* 0..4 */
};

struct MWTrackEntry {
    uint32_t hash;
    char title[40];
    char artist[40];
};

struct MWCopEntry {
    float pos[3];
    float dist_m;
    int32_t is_heli;
};

struct MWRoadblockEntry {
    float pos[3];
    float dir[3];
    float dist_m;
};

struct MWVoiceSharedMemory {
    /* Header (20 bytes) */
    uint32_t magic;
    uint32_t version;
    uint32_t telemetry_seq;
    uint32_t game_pid;
    uint32_t last_tick_ms;

    /* Settings & Live State (32 bytes) */
    int32_t voice_enabled;
    int32_t language_id;
    int32_t ptt_key_vk;
    int32_t ptt_held;
    int32_t game_focused;
    int32_t in_game;
    int32_t is_paused;
    int32_t cop_speech_playing;

    /* Player Telemetry (108 bytes) */
    float pos[3];
    float fwd[3];
    float speed_kmh;
    int32_t gear;
    int32_t has_nos;
    float nos_capacity;
    int32_t nos_active;
    int32_t nos_state;
    float nos_recharge_rate;
    float nos_eta_full_sec;
    int32_t bounty;
    char district_name[48];

    /* Race Telemetry (524 bytes) */
    int32_t in_race;
    int32_t player_rank;
    int32_t racer_count;
    MWRacerEntry racers[MW_MAX_RACERS];

    /* Pursuit Telemetry (576 bytes) */
    int32_t in_pursuit;
    float heat_level;
    int32_t is_evading;
    float cooldown_progress;
    float busted_progress;
    int32_t cop_count;
    int32_t heli_present;
    MWCopEntry cops[MW_MAX_COPS];
    int32_t roadblock_count;
    MWRoadblockEntry roadblocks[MW_MAX_ROADBLOCKS];

    /* Command Mailbox (156 bytes) */
    uint32_t cmd_seq;
    uint32_t cmd_ack_seq;
    int32_t cmd_type;
    float gps_target[3];
    char hud_msg[128];
    int32_t lang_target;

    /* Sidecar UI Status (76 bytes, appended after 1416) */
    int32_t sidecar_connected;    /* 0=offline, 1=connecting, 2=connected, 3=error */
    int32_t ai_speaking;          /* 0/1 */
    uint32_t sidecar_heartbeat_ms;/* GetTickCount from sidecar or monotonic ms */
    char sidecar_status_text[64]; /* short ASCII status */

    /* Extended Player & Active GPS Overlay State (72 bytes, total 1564) */
    int32_t cash;
    int32_t gps_active;
    char gps_label[64];

    /* Independent AI Voice Output Volume (4 bytes, total 1568) */
    int32_t voice_volume_pct;     /* 0..200 (100 = 1.0x, 150 = 1.5x default) */

    /* Voice Model & Live Audio Preview Trigger (40 bytes, total 1608 before racer resize) */
    int32_t voice_model_idx;      /* 0..15 */
    char voice_model_name[32];    /* e.g. "Charon", "Sadaltager", "Sulafat" */
    uint32_t preview_seq;         /* incremented when user adjusts Volume or Voice Model */

    /* Player Vehicle Specs & Tire Damage (80 bytes) */
    char player_car_model[32];
    char player_rim_name[32];
    int8_t player_upg[7];
    uint8_t player_junkman_mask;
    uint8_t player_tire_damage[4];
    int32_t player_blown_tires;

    /* Dedicated Music Mailbox & EA Trax State (2848 bytes) */
    uint32_t music_cmd_seq;
    uint32_t music_cmd_ack_seq;
    int32_t music_cmd_type;
    uint32_t music_cmd_hash;
    int32_t music_cmd_vol_pct;
    int32_t music_ready;
    int32_t music_volume_pct;
    char current_track_title[64];
    char current_track_artist[64];
    int32_t track_count;
    MWTrackEntry tracks[MW_MAX_TRACKS];

    /* Live AI Subtitles & Music Toast Banner (496 bytes, total 5672) */
    int32_t subtitles_enabled;    /* 0/1 persisted in INI & Options > Audio */
    int32_t subtitle_active;      /* 0/1 */
    uint32_t subtitle_seq;        /* incremented on each subtitle update */
    char subtitle_text[384];      /* sanitized ASCII live transcript */
    uint32_t music_banner_seq;    /* incremented when YouTube song starts */
    char music_banner_text[96];   /* e.g. "Linkin Park - In The End" */

    /* Vehicle ECU Hack Pop-Up & Live Countdown State (80 bytes, total 5752) */
    int32_t  hack_active;         /* 0/1 while target vehicle is under emergency brake hack */
    uint32_t hack_seq;            /* incremented each time a hack triggers */
    float    hack_remaining_sec;  /* 3.0 -> 0.0 live countdown */
    float    hack_cooldown_sec;   /* 20.0 -> 0.0 cooldown remaining */
    char     hack_popup_text[64]; /* e.g. "KENDARAAN RAZOR DIBERHENTIKAN 3 DETIK!" */

    /* Overclock Nitro & Slipstream Draft Assist State (128 bytes, total 5880) */
    int32_t  overclock_active;         /* 0/1 during 2.5s turbo overboost */
    uint32_t overclock_seq;            /* incremented when Overclock Nitro triggers */
    float    overclock_remaining_sec;  /* 2.5 -> 0.0 */
    float    overclock_cooldown_sec;   /* 30.0 -> 0.0 */
    char     overclock_popup_text[64]; /* e.g. "+40% NITRO PURGE & TURBO OVERBOOST!" */

    int32_t  slipstream_active;        /* 0=off, 1=drafting, 2=slingshot boost */
    uint32_t slipstream_slingshot_seq; /* incremented when 100% slingshot fires */
    float    slipstream_charge;        /* 0.0 .. 1.0 */
    float    slipstream_dist_m;        /* distance to drafted rival */
    char     slipstream_target[32];    /* rival name being drafted */

    /* Crew Ambush ("Call a Friend to Ram Target") State (84 bytes, total 5964) */
    int32_t  ambush_active;        /* 0/1 while friend car is intercepting */
    uint32_t ambush_seq;           /* incremented when friend is dispatched */
    uint32_t ambush_hit_seq;       /* incremented when friend impacts target */
    float    ambush_remaining_sec; /* 10.0 -> 0.0 */
    float    ambush_cooldown_sec;  /* 30.0 -> 0.0 */
    char     ambush_popup_text[64];/* e.g. "TEMAN (SUV) MENGEJAR RAZOR!" */
};

#pragma pack(pop)

static_assert(sizeof(MWRacerEntry) == 144, "MWRacerEntry size mismatch");
static_assert(sizeof(MWTrackEntry) == 84, "MWTrackEntry size mismatch");
static_assert(sizeof(MWCopEntry) == 20, "MWCopEntry size mismatch");
static_assert(sizeof(MWRoadblockEntry) == 28, "MWRoadblockEntry size mismatch");
static_assert(sizeof(MWVoiceSharedMemory) == 5964, "MWVoiceSharedMemory size mismatch");
