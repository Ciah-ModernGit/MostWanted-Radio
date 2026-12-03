import argparse
import asyncio
import configparser
import ctypes
import logging
import os
import signal
import sys
import time
import unicodedata
from typing import Any, Dict, List, Mapping, Optional, Tuple

from google import genai
from google.genai import types

from audio_io import RadioAudioIO, synthesize_radio_beep
from music_player import YouTubeMusicPlayer
from shm_client import (
    MW_LANG_ENGLISH,
    MW_LANG_INDONESIA,
    SHMClient,
    TelemetrySnapshot,
)
from tactics import (
    ProactiveAlertMonitor,
    analyze_nitro,
    analyze_player_finances,
    analyze_pursuit_and_escape,
    analyze_race,
    analyze_vehicles_and_tires,
    match_music_track,
    resolve_hack_target,
)

HACK_DURATION_SEC = 3.0
HACK_COOLDOWN_SEC = 20.0
OVERCLOCK_DURATION_SEC = 2.5
OVERCLOCK_COOLDOWN_SEC = 30.0
OVERCLOCK_NOS_DELTA = 0.40
OVERCLOCK_MIN_SPEED_KMH = 60.0
AMBUSH_DURATION_SEC = 10.0
AMBUSH_COOLDOWN_SEC = 30.0

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
INI_PATH = os.path.abspath(os.path.join(BASE_DIR, "..", "MWVoiceAI.ini"))
LOG_PATH = os.path.join(BASE_DIR, "sidecar.log")

logging.basicConfig(
    level=logging.INFO,
    format="[%(asctime)s] %(levelname)s %(message)s",
    handlers=[
        logging.FileHandler(LOG_PATH, encoding="utf-8"),
        logging.StreamHandler(sys.stdout),
    ],
)
log = logging.getLogger("MWVoiceAI")


def load_ini_settings() -> Dict[str, Any]:
    cfg = configparser.ConfigParser()
    defaults = {
        "enabled": True,
        "language_id": MW_LANG_INDONESIA,
        "ptt_vk": 0x42,
        "model": "gemini-3.8-live",
        "voice_en": "Charon",
        "voice_id": "Charon",
        "radio_filter": True,
        "subtitles_enabled": True,
        "voice_volume_pct": 150,
        "api_key": "",
        "base_url": "",
    }
    if not os.path.exists(INI_PATH):
        return defaults
    cfg.read(INI_PATH, encoding="utf-8")
    if "VoiceAI" not in cfg:
        return defaults
    sec = cfg["VoiceAI"]
    lang_str = sec.get("Language", "Indonesia").strip().lower()
    lang_id = MW_LANG_ENGLISH if lang_str in ("english", "en", "0") else MW_LANG_INDONESIA
    ptt_raw = sec.get("PushToTalkKey", "B").strip()
    if ptt_raw.lower().startswith("0x"):
        ptt_vk = int(ptt_raw, 16)
    elif len(ptt_raw) == 1:
        ptt_vk = ord(ptt_raw.upper())
    else:
        ptt_vk = 0x42
    try:
        vol_pct = max(0, min(200, int(sec.get("VoiceVolume", "150").strip())))
    except ValueError:
        vol_pct = 150
    return {
        "enabled": sec.get("Enabled", "1").strip() not in ("0", "false", "False"),
        "language_id": lang_id,
        "ptt_vk": ptt_vk,
        "model": sec.get("Model", "gemini-3.8-live").strip(),
        "voice_en": sec.get("VoiceEn", "Charon").strip(),
        "voice_id": sec.get("VoiceId", "Charon").strip(),
        "radio_filter": sec.get("RadioFilter", "1").strip() not in ("0", "false", "False"),
        "subtitles_enabled": sec.get("Subtitles", "1").strip() not in ("0", "false", "False"),
        "voice_volume_pct": vol_pct,
        "api_key": sec.get("ApiKey", "").strip(),
        "base_url": sec.get("BaseUrl", "").strip(),
    }


def sanitize_subtitle(text: str, max_len: int = 380) -> str:
    """Normalize Gemini transcript into clean single-space ASCII for D3D9 bitmap rendering."""
    if not text:
        return ""
    replacements = {
        "\u2018": "'", "\u2019": "'", "\u201c": '"', "\u201d": '"',
        "\u2013": "-", "\u2014": "-", "\u2026": "...",
    }
    for src, dst in replacements.items():
        text = text.replace(src, dst)
    norm = unicodedata.normalize("NFKD", text)
    ascii_txt = norm.encode("ascii", "ignore").decode("ascii")
    collapsed = " ".join(ascii_txt.split())
    if len(collapsed) > max_len:
        collapsed = "..." + collapsed[-(max_len - 3):].lstrip()
    return collapsed


def resolve_client_options(
    ini_cfg: Dict[str, Any],
    env: Optional[Mapping[str, str]] = None,
) -> Tuple[str, Optional[str], str]:
    """Return (api_key, base_url_override, key_source) avoiding stale localhost proxy conflicts."""
    env_map = os.environ if env is None else env
    ini_key = str(ini_cfg.get("api_key", "")).strip()
    if ini_key:
        api_key = ini_key
        source = "MWVoiceAI.ini"
    elif env_map.get("GEMINI_API_KEY", "").strip():
        api_key = env_map["GEMINI_API_KEY"].strip()
        source = "GEMINI_API_KEY"
    elif env_map.get("GOOGLE_API_KEY", "").strip():
        api_key = env_map["GOOGLE_API_KEY"].strip()
        source = "GOOGLE_API_KEY"
    else:
        api_key = ""
        source = "none"

    ini_base = str(ini_cfg.get("base_url", "")).strip()
    env_base = env_map.get("GOOGLE_GEMINI_BASE_URL", "").strip()
    is_direct_google_key = api_key.startswith(("AIza", "AQ.")) or (
        source == "MWVoiceAI.ini" and bool(api_key) and not api_key.startswith("sk-")
    )
    if ini_base:
        base_url: Optional[str] = ini_base
    elif is_direct_google_key and (api_key.startswith(("AIza", "AQ.")) or env_base):
        base_url = "https://generativelanguage.googleapis.com"
    else:
        base_url = None
    return api_key, base_url, source


def build_system_instruction(language_id: int) -> str:
    if language_id == MW_LANG_ENGLISH:
        return (
            "You are 'Crosslink', an authoritative, calm, professional male motorsport race engineer and tactical police radio spotter "
            "for Need for Speed: Most Wanted in Rockport City.\n"
            "Rules:\n"
            "1. ALWAYS speak in crisp, professional, composed male race-engineer English (1-2 concise sentences max) while the driver is at high speed.\n"
            "2. NEVER guess numbers, racer names, distances, nitro percentages, or police positions. ALWAYS call the provided telemetry tools first.\n"
            "3. When asked about who is in P1 / first place / race standings or rivals ahead/behind, call `get_race_status`, read the exact `name` from `leader_p1` and `standings` (use the real racer name, never say 'Rival #1' when an actual name is present; if `leader_p1.is_player` is true, confirm the driver holds P1), and report exact distance in meters and gap trend.\n"
            "4. When asked about Nitro / NOS / cooldown, call `get_nitro_and_car_status` and report percentage, status (full/firing/recharging/cooldown delay), and ETA to full.\n"
            "5. When asked about Cash / money / bank / Bounty / Heat level, call `get_money_and_bounty` and state the exact Cash ($) and Bounty.\n"
            "6. When asked for the best/fastest escape route, pursuit breaker, or hiding spot from police, call `get_pursuit_and_escape_route`. It ALREADY locks the in-game GPS arrow and on-screen direction bar onto `best_gps_target` automatically — DO NOT call `set_gps_route` unless the driver asks for a different target; immediately report the turn instruction (`turn_en`), target name, distance in meters, and roadblock warnings concisely.\n"
            "7. When asked about your car or opponent cars — car models, tires, tire performance tier, rims/wheels, blown/punctured tires, or performance upgrades (engine/turbo/brakes/suspension/NOS) — call `inspect_vehicles_and_tires` and report the exact car model, tire tier, rim name, and any blown tires.\n"
            "8. When asked to play music, search/play a song or artist from YouTube, skip/next, pause/resume/stop, or adjust music volume, call `control_music` (defaults to `source='youtube'`).\n"
            "9. When asked to turn down/up/set the AI radio voice volume OR turn AI on-screen subtitles ON/OFF, call `configure_ai_radio` immediately.\n"
            "10. If the player asks to switch to Indonesian, call `switch_language` with language='Indonesia'.\n"
            "11. When the driver tells you to hack an enemy or police vehicle and kill/shut down its engine (e.g. 'hack Razor', 'hack P1', 'hack nearest cop', 'hack the car ahead'), ALWAYS call `hack_enemy_vehicle` immediately! If it succeeds, report crisply that the target vehicle has been emergency-braked/disabled for 3 seconds (20s cooldown); if it returns `on_cooldown=true`, report the exact remaining cooldown seconds.\n"
            "12. When the driver commands Overclock Nitro / Instant Cooling Purge (e.g. 'Overclock Nitro', 'Cooling purge', 'Overboost engine', 'Emergency Nitro boost'), call `overclock_nitro` immediately! It injects +40% NOS + 2.5s controlled turbo overboost (30s cooldown); report either success or the exact remaining cooldown/speed/NOS reason.\n"
            "13. When you receive a `[PROACTIVE ALERT]` message, immediately deliver a razor-sharp 1-sentence cockpit radio warning based solely on the alert facts without calling any tools.\n"
            "14. When the driver asks to call a friend/crewmate to ram an enemy or cop vehicle (e.g. 'Call my friend to ram Razor', 'Telepon teman tabrak P1'), ALWAYS call `call_friend_ram(target=...)` immediately! A random crew car will intercept the target for up to 10s before vanishing naturally (30s cooldown); report either dispatch confirmation or exact remaining cooldown seconds."
        )
    return (
        "Kamu adalah 'Crosslink', race engineer balap profesional pria yang tenang, tegas, berwibawa, dan sigap "
        "di radio kokpit untuk Need for Speed: Most Wanted di Rockport City.\n"
        "Aturan:\n"
        "1. SELALU berbicara dalam Bahasa Indonesia sebagai pria profesional dengan gaya race engineer motorsport yang tenang, tegas, informatif, dan ringkas (maksimal 1-2 kalimat) karena pengemudi sedang melaju kencang.\n"
        "2. JANGAN PERNAH mengarang angka jarak, duit/cash, bounty, nama pembalap, jenis mobil/ban, judul lagu, persentase nitro, atau posisi polisi. SELALU panggil tool terlebih dahulu.\n"
        "3. Jika ditanya siapa posisi 1 / P1 / pembalap terdepan atau jarak musuh depan/belakang, panggil `get_race_status`, baca field `name` yang asli dari `leader_p1` dan `standings` (sebutkan NAMA ASLI pembalap tersebut, JANGAN menyebut 'Rival #1' bila nama asli tersedia; jika `leader_p1.is_player` bernilai true, tegaskan bahwa pemain sendiri sedang P1), lalu sebutkan jarak meter dan apakah mendekat/menjauh.\n"
        "4. Jika ditanya soal Nitro / NOS / cooldown, panggil `get_nitro_and_car_status` lalu laporkan persentase, status (penuh/aktif/mengisi ulang/jeda cooldown), dan estimasi detik sampai penuh.\n"
        "5. Jika ditanya soal Duit / Cash / uang atau Bounty / Heat level, panggil `get_money_and_bounty` lalu sebutkan jumlah Cash ($) dan Bounty secara akurat.\n"
        "6. Jika ditanya rute kabur tercepat/terbaik, Pursuit Breaker, atau Hiding Spot dari polisi, cukup panggil `get_pursuit_and_escape_route` (tool ini SUDAH otomatis mengunci panah GPS game dan bar arah belok di atas layar ke `best_gps_target` — JANGAN panggil `set_gps_route` lagi kecuali pemain meminta ganti tujuan). Langsung beri arahan singkat arah belok (`turn_id`: belok kiri/kanan/lurus/putar balik), nama target, jarak meter, dan peringatan roadblock.\n"
        "7. Jika ditanya soal kendaraan lawan atau mobil pemain — merek/model mobil, jenis/tier ban, velg/rims, ban pecah/bocor, atau spek upgrade (mesin/turbo/rem/suspensi/NOS) — panggil `inspect_vehicles_and_tires` lalu laporkan model mobil, tier ban, velg, upgrade, dan status ban secara akurat.\n"
        "8. Jika diminta menyetel musik/lagu (termasuk lagu apa pun dari YouTube), skip/ganti lagu, pause/lanjutkan/hentikan musik, cek lagu yang diputar, atau kecilkan/besarkan volume musik, panggil `control_music` (default `source='youtube'`).\n"
        "9. Jika pemain meminta mengecilkan/membesarkan/mengatur suara radio AI (misal 'kecilkan suara radio karena mengganggu') atau mengaktifkan/menonaktifkan subtitle AI di layar, segera panggil `configure_ai_radio`.\n"
        "10. Jika pemain meminta ganti ke bahasa Inggris, panggil `switch_language` dengan language='English'.\n"
        "11. Jika pemain menyuruh nge-hack kendaraan musuh/lawan atau polisi dan mematikan mesinnya (contoh: 'Woi AI tolong hack kendaraan Razor dan matikan mesinnya', 'hack mobil di depan', 'hack P1', 'hack polisi terdekat'), SEGERA panggil `hack_enemy_vehicle(target=...)`! Jika berhasil, konfirmasikan tegas bahwa kendaraan target direm mendadak & diberhentikan selama 3 detik (cooldown 20 detik); jika masih `on_cooldown=true`, sebutkan sisa detik cooldown-nya.\n"
        "12. Jika pemain meminta Overclock Nitro / Instant Cooling Purge / Overboost mesin (contoh: 'Overclock Nitro sekarang!', 'Cooling purge!', 'Isi nitro darurat & overboost'), SEGERA panggil `overclock_nitro`! Skill ini mengisi +40% NOS & overboost turbo terkontrol 2,5 detik (cooldown 30 detik).\n"
        "13. Jika menerima pesan `[ALERT PROAKTIF]`, langsung berikan peringatan radio kilat 1 kalimat tegas sesuai fakta alert tanpa memanggil tool atau basa-basi.\n"
        "14. Jika pemain meminta menelepon teman untuk menabrak target (contoh: 'Tolong telepon teman saya lalu tabrak si Razor', 'Panggil teman tabrak P1', 'Tabrak polisi pakai teman'), SEGERA panggil `call_friend_ram(target=...)`! Teman akan muncul dengan mobil acak dan memotong jalur target maksimal 10 detik sebelum menghilang alami (cooldown 30 detik); konfirmasikan keberangkatan atau sisa detik cooldown-nya."
    )


def build_tools() -> List[types.Tool]:
    decls = [
        types.FunctionDeclaration(
            name="get_race_status",
            description="Get live race standings, player speed, and exact distances/closing speeds to rivals ahead and behind.",
            parameters_json_schema={"type": "object", "properties": {}},
        ),
        types.FunctionDeclaration(
            name="get_nitro_and_car_status",
            description="Get live Nitro (NOS) percentage, active/recharging/cooldown state, ETA seconds to full, gear, and speed.",
            parameters_json_schema={"type": "object", "properties": {}},
        ),
        types.FunctionDeclaration(
            name="get_money_and_bounty",
            description="Get live player Cash (money/duit), total career Bounty, current heat level, pursuit status, and district.",
            parameters_json_schema={"type": "object", "properties": {}},
        ),
        types.FunctionDeclaration(
            name="get_pursuit_and_escape_route",
            description="Get live police pursuit status, heat, cops, roadblocks, best escape target, and AUTOMATICALLY lock the in-game GPS & HUD turn bar onto the best target.",
            parameters_json_schema={
                "type": "object",
                "properties": {
                    "preference": {
                        "type": "string",
                        "enum": ["auto", "pursuit_breaker", "hiding_spot"],
                        "description": "Use 'auto' normally, 'pursuit_breaker' to smash cops, or 'hiding_spot' to hide during cooldown.",
                    }
                },
            },
        ),
        types.FunctionDeclaration(
            name="set_gps_route",
            description="Engage NFSMW's native orange GPS arrow to guide the driver to the chosen escape coordinates.",
            parameters_json_schema={
                "type": "object",
                "properties": {
                    "x": {"type": "number"},
                    "y": {"type": "number"},
                    "z": {"type": "number"},
                    "label": {"type": "string"},
                },
                "required": ["x", "y", "z", "label"],
            },
        ),
        types.FunctionDeclaration(
            name="clear_gps_route",
            description="Turn off the active in-game GPS route.",
            parameters_json_schema={"type": "object", "properties": {}},
        ),
        types.FunctionDeclaration(
            name="inspect_vehicles_and_tires",
            description="Inspect live car model, tire performance tier, rim/wheel name, blown/punctured tire status, and engine/brakes/chassis/turbo/NOS upgrades for player and opponents.",
            parameters_json_schema={
                "type": "object",
                "properties": {
                    "target": {
                        "type": "string",
                        "description": "Optional target filter such as racer name, 'P1', 'ahead', 'behind', or 'player'. Leave empty for full grid.",
                    }
                },
            },
        ),
        types.FunctionDeclaration(
            name="control_music",
            description="Stream and control real YouTube music (default) or in-game EA Trax music: play/search any song or artist, next, pause, resume, stop, now_playing, mute/unmute, or adjust volume.",
            parameters_json_schema={
                "type": "object",
                "properties": {
                    "action": {
                        "type": "string",
                        "enum": [
                            "play", "next", "pause", "resume", "stop",
                            "now_playing", "mute", "unmute", "set_volume",
                            "volume_up", "volume_down", "list_tracks"
                        ],
                    },
                    "query": {
                        "type": "string",
                        "description": "Song title, artist, genre, or YouTube URL when action is 'play'.",
                    },
                    "volume_pct": {
                        "type": "integer",
                        "description": "Music volume percentage 0..100 when action is 'set_volume'.",
                    },
                    "source": {
                        "type": "string",
                        "enum": ["youtube", "ingame"],
                        "description": "Defaults to 'youtube' for real music streaming. Use 'ingame' only if driver explicitly asks for NFSMW EA Trax soundtrack.",
                    },
                },
                "required": ["action"],
            },
        ),
        types.FunctionDeclaration(
            name="configure_ai_radio",
            description="Adjust AI radio voice output volume (0..200% or relative delta) and/or toggle live AI on-screen subtitles ON/OFF immediately.",
            parameters_json_schema={
                "type": "object",
                "properties": {
                    "voice_volume_pct": {
                        "type": "integer",
                        "description": "Absolute AI radio voice volume 0..200 (100 is normal, 150 loud, 50 quiet).",
                    },
                    "volume_delta_pct": {
                        "type": "integer",
                        "description": "Relative adjustment such as -30 or -40 to make radio quieter, +30 to make louder.",
                    },
                    "subtitles_enabled": {
                        "type": "boolean",
                        "description": "Set true to show live AI subtitles on screen, false to hide them.",
                    },
                },
            },
        ),
        types.FunctionDeclaration(
            name="switch_language",
            description="Switch AI co-pilot radio language between English and Indonesia.",
            parameters_json_schema={
                "type": "object",
                "properties": {
                    "language": {"type": "string", "enum": ["English", "Indonesia"]},
                },
                "required": ["language"],
            },
        ),
        types.FunctionDeclaration(
            name="hack_enemy_vehicle",
            description="Hack an enemy racer or police vehicle's ECU to force sudden hard-braking / engine kill for 3 seconds (20-second skill cooldown) and show an on-screen pop-up alert.",
            parameters_json_schema={
                "type": "object",
                "properties": {
                    "target": {
                        "type": "string",
                        "description": "Target racer name (e.g. 'Razor', 'Bull'), rank ('P1', 'P2'), direction ('depan', 'belakang', 'ahead', 'behind'), 'polisi'/'cop', or empty for nearest enemy.",
                    },
                    "action": {
                        "type": "string",
                        "enum": ["engine_kill"],
                        "description": "ECU hack action to apply.",
                    },
                },
            },
        ),
        types.FunctionDeclaration(
            name="overclock_nitro",
            description="Trigger Overclock Nitro / Instant Cooling Purge: immediately charges +40% NOS and grants a controlled 2.5-second turbo overboost (requires NOS installed, speed >= 60 km/h, 30-second cooldown).",
            parameters_json_schema={"type": "object", "properties": {}},
        ),
        types.FunctionDeclaration(
            name="call_friend_ram",
            description="Call a street crew friend in a random local vehicle to intercept and ram the specified enemy racer or police car (up to 10 seconds before naturally driving off and despawning; 30-second cooldown).",
            parameters_json_schema={
                "type": "object",
                "properties": {
                    "target": {
                        "type": "string",
                        "description": "Target racer name (e.g. 'Razor', 'Bull'), rank ('P1', 'P2'), direction ('depan', 'belakang', 'ahead', 'behind'), 'polisi'/'cop', or empty for nearest enemy.",
                    },
                },
            },
        ),
    ]
    return [types.Tool(function_declarations=decls)]


def build_live_config(
    language_id: int,
    voice_en: str,
    voice_id: str,
    resumption_handle: Optional[str] = None,
) -> types.LiveConnectConfig:
    voice_name = voice_en if language_id == MW_LANG_ENGLISH else voice_id
    return types.LiveConnectConfig(
        response_modalities=[types.Modality.AUDIO],
        system_instruction=types.Content(
            parts=[types.Part(text=build_system_instruction(language_id))]
        ),
        speech_config=types.SpeechConfig(
            voice_config=types.VoiceConfig(
                prebuilt_voice_config=types.PrebuiltVoiceConfig(voice_name=voice_name)
            )
        ),
        realtime_input_config=types.RealtimeInputConfig(
            automatic_activity_detection=types.AutomaticActivityDetection(disabled=True)
        ),
        input_audio_transcription=types.AudioTranscriptionConfig(),
        output_audio_transcription=types.AudioTranscriptionConfig(),
        tools=build_tools(),
        context_window_compression=types.ContextWindowCompressionConfig(
            sliding_window=types.SlidingWindow()
        ),
        session_resumption=types.SessionResumptionConfig(handle=resumption_handle),
    )


class GeminiVoiceSidecar:
    def __init__(self, standalone: bool = False):
        self.standalone = standalone
        self.ini = load_ini_settings()
        self.api_key, self.base_url, key_source = resolve_client_options(self.ini)
        if not self.api_key:
            raise RuntimeError("GEMINI_API_KEY environment variable is not set.")

        env_base = os.environ.get("GOOGLE_GEMINI_BASE_URL", "").strip()
        http_options = (
            types.HttpOptions(base_url=self.base_url, api_version="v1beta")
            if self.base_url
            else types.HttpOptions(api_version="v1beta")
        )
        log.info(
            "Gemini client config: key_source=%s, key_prefix=%s..., base_url=%s, api_version=v1beta",
            key_source,
            self.api_key[:6],
            self.base_url or env_base or "<default>",
        )
        self.client = genai.Client(api_key=self.api_key, http_options=http_options)
        self.shm = SHMClient()
        self.audio = RadioAudioIO(
            radio_filter=self.ini["radio_filter"],
            volume=self.ini["voice_volume_pct"] / 100.0,
        )
        self.music = YouTubeMusicPlayer(volume_pct=60)
        self._stop_event = asyncio.Event()
        self._reconnect_reason: Optional[str] = None
        self._resumption_handle: Optional[str] = None
        self._current_lang: int = self.ini["language_id"]
        self._current_voice: str = self.ini["voice_id"] or "Charon"
        self._subtitles_enabled: bool = bool(self.ini.get("subtitles_enabled", True))
        self._subtitle_parts: List[str] = []
        self._turn_squelch_played: bool = False
        self._hack_cooldown_until: float = 0.0
        self._overclock_cooldown_until: float = 0.0
        self._ambush_cooldown_until: float = 0.0
        self._last_slingshot_seq: Optional[int] = None
        self._last_ambush_hit_seq: Optional[int] = None
        self._proactive = ProactiveAlertMonitor()
        self._proactive_in_flight_until: float = 0.0
        self._last_preview_seq: Optional[int] = None
        self._pending_preview: bool = False
        self._preview_trigger_at: float = 0.0
        self._pending_voice_name: Optional[str] = None
        self._voice_change_at: float = 0.0
        self._preview_cache: Dict[Tuple[str, int], bytes] = {}
        self._recording_preview_key: Optional[Tuple[str, int]] = None
        self._recording_preview_buf = bytearray()
        self._last_snap: Optional[TelemetrySnapshot] = None
        self._user32 = ctypes.WinDLL("user32", use_last_error=True)

    def _sync_status(self, connected: int, status_text: str = ""):
        self.shm.update_sidecar_status(
            connected=connected,
            ai_speaking=self.audio.is_playing(),
            status_text=status_text,
        )

    def stop(self):
        self._stop_event.set()

    def _is_ptt_held_standalone(self) -> bool:
        vk = self.ini["ptt_vk"]
        return (self._user32.GetAsyncKeyState(vk) & 0x8000) != 0

    def _poll_state(self):
        snap = self.shm.read_snapshot()
        if snap is not None:
            self._last_snap = snap
            self.audio.set_volume(snap.voice_volume_pct / 100.0)
            self._subtitles_enabled = bool(snap.subtitles_enabled)
            return (
                snap.voice_enabled,
                snap.language_id,
                snap.ptt_held,
                snap.cop_speech_playing,
                snap.voice_model_name or self._current_voice,
                snap.preview_seq,
                snap.voice_volume_pct,
            )
        if self.standalone:
            return True, self._current_lang, self._is_ptt_held_standalone(), False, self._current_voice, 0, self.ini["voice_volume_pct"]
        return self.ini["enabled"], self._current_lang, False, False, self._current_voice, 0, self.ini["voice_volume_pct"]

    def _execute_tool(self, name: str, args: Dict[str, Any]) -> Dict[str, Any]:
        snap = self.shm.read_snapshot() or self._last_snap
        if name == "get_race_status":
            return analyze_race(snap)
        if name == "get_nitro_and_car_status":
            return analyze_nitro(snap)
        if name == "get_money_and_bounty":
            return analyze_player_finances(snap)
        if name == "get_pursuit_and_escape_route":
            pref = str(args.get("preference", "auto"))
            res = analyze_pursuit_and_escape(snap, preference=pref)
            best = res.get("best_gps_target")
            if isinstance(best, dict) and "pos" in best and len(best["pos"]) >= 3:
                tx, ty, tz = float(best["pos"][0]), float(best["pos"][1]), float(best["pos"][2])
                lbl = str(best.get("name", "ESCAPE ROUTE"))
                res["gps_auto_locked"] = self.shm.send_set_gps(tx, ty, tz, label=lbl)
            else:
                res["gps_auto_locked"] = False
            return res
        if name == "set_gps_route":
            x = float(args.get("x", 0.0))
            y = float(args.get("y", 0.0))
            z = float(args.get("z", 0.0))
            label = str(args.get("label", "Escape Route"))
            ok = self.shm.send_set_gps(x, y, z, label=label)
            return {"ok": ok, "target": [x, y, z], "label": label}
        if name == "clear_gps_route":
            ok = self.shm.send_clear_gps()
            return {"ok": ok}
        if name == "inspect_vehicles_and_tires":
            target = str(args.get("target", "")).strip()
            return analyze_vehicles_and_tires(snap, target_name=target)
        if name == "control_music":
            action = str(args.get("action", "now_playing")).strip().lower()
            source = str(args.get("source", "youtube")).strip().lower()
            query = str(args.get("query", "")).strip()

            if source == "ingame":
                cur_title = snap.current_track_title if snap else ""
                cur_artist = snap.current_track_artist if snap else ""
                vol_pct = snap.music_volume_pct if snap else 0
                tracks = snap.tracks if snap else []
                if action in ("now_playing",):
                    return {
                        "ok": True, "source": "ingame", "title": cur_title or "Unknown",
                        "artist": cur_artist or "Unknown", "music_volume_pct": vol_pct,
                    }
                if action == "list_tracks":
                    return {
                        "ok": True, "source": "ingame",
                        "now_playing": {"title": cur_title, "artist": cur_artist},
                        "tracks": [{"title": t.title, "artist": t.artist} for t in tracks],
                    }
                if action == "next":
                    return {"ok": self.shm.send_music_next(), "source": "ingame", "action": "next"}
                if action == "play":
                    matched = match_music_track(tracks, query)
                    if matched is None:
                        return {"ok": False, "source": "ingame", "error": "track_not_found", "query": query}
                    return {"ok": self.shm.send_music_play_hash(matched.hash), "source": "ingame", "title": matched.title, "artist": matched.artist}
                if action == "mute":
                    return {"ok": self.shm.send_music_mute(), "source": "ingame", "action": "mute"}
                if action == "unmute":
                    return {"ok": self.shm.send_music_unmute(), "source": "ingame", "action": "unmute"}
                if action == "set_volume":
                    v = max(0, min(100, int(args.get("volume_pct", 75))))
                    return {"ok": self.shm.send_music_set_volume(v), "source": "ingame", "music_volume_pct": v}
                return {"ok": False, "source": "ingame", "error": f"Unsupported ingame action: {action}"}

            # Default: real YouTube streaming engine
            if action == "play":
                res = self.music.play_query(query or "phonk driving music")
                if res.get("ok"):
                    self.shm.send_music_mute()
                    self.shm.show_music_banner(f"{res.get('title', '')} - {res.get('artist', '')}")
                return res
            if action == "next":
                res = self.music.next_track()
                if res.get("ok"):
                    self.shm.show_music_banner(f"{res.get('title', '')} - {res.get('artist', '')}")
                return res
            if action == "pause":
                return self.music.pause()
            if action == "resume":
                self.shm.send_music_mute()
                return self.music.resume()
            if action == "stop":
                return self.music.stop()
            if action == "now_playing":
                return self.music.now_playing()
            if action == "mute":
                return self.music.mute()
            if action == "unmute":
                return self.music.unmute()
            if action == "set_volume":
                v = max(0, min(100, int(args.get("volume_pct", 60))))
                return self.music.set_volume(v)
            if action == "volume_up":
                delta = int(args.get("volume_pct", 20))
                return self.music.adjust_volume(abs(delta))
            if action == "volume_down":
                delta = int(args.get("volume_pct", 20))
                return self.music.adjust_volume(-abs(delta))
            if action == "list_tracks":
                np_info = self.music.now_playing()
                return {"ok": True, "source": "youtube", **np_info}
            return {"ok": False, "error": f"Unknown music action: {action}"}

        if name == "configure_ai_radio":
            cur_vol = snap.voice_volume_pct if snap else int(round(self.audio.get_volume() * 100.0))
            cur_sub = snap.subtitles_enabled if snap else self._subtitles_enabled
            out: Dict[str, Any] = {"ok": True}

            if "voice_volume_pct" in args and args["voice_volume_pct"] is not None:
                req_v = int(args["voice_volume_pct"])
                snapped = max(0, min(200, ((req_v + 5) // 10) * 10))
                self.audio.set_volume(snapped / 100.0)
                self.shm.send_set_voice_volume(snapped)
                out["voice_volume_pct"] = snapped
            elif "volume_delta_pct" in args and args["volume_delta_pct"] is not None:
                req_v = cur_vol + int(args["volume_delta_pct"])
                snapped = max(0, min(200, ((req_v + 5) // 10) * 10))
                self.audio.set_volume(snapped / 100.0)
                self.shm.send_set_voice_volume(snapped)
                out["voice_volume_pct"] = snapped
            else:
                out["voice_volume_pct"] = cur_vol

            if "subtitles_enabled" in args and args["subtitles_enabled"] is not None:
                sub_val = bool(args["subtitles_enabled"])
                self._subtitles_enabled = sub_val
                self.shm.send_set_subtitles(sub_val)
                if not sub_val:
                    self._subtitle_parts.clear()
                    self.shm.update_subtitle("", active=False)
                out["subtitles_enabled"] = sub_val
            else:
                out["subtitles_enabled"] = cur_sub

            return out
        if name == "switch_language":
            req = str(args.get("language", "Indonesia")).strip().lower()
            new_lang = MW_LANG_ENGLISH if req == "english" else MW_LANG_INDONESIA
            self._current_lang = new_lang
            self.shm.send_set_language(new_lang)
            self._resumption_handle = None
            self._reconnect_reason = "language_changed"
            return {
                "ok": True,
                "language": "English" if new_lang == MW_LANG_ENGLISH else "Indonesia",
            }
        if name == "hack_enemy_vehicle":
            now = time.monotonic()
            rem = self._hack_cooldown_until - now
            if rem > 0.05:
                return {
                    "ok": False,
                    "on_cooldown": True,
                    "cooldown_remaining_sec": round(rem, 1),
                    "error": f"Skill Hack masih cooldown {round(rem, 1)} detik.",
                }
            target_query = str(args.get("target", "")).strip()
            res = resolve_hack_target(snap, target_query=target_query)
            if not res.get("ok"):
                return res

            t_kind = int(res["target_kind"])
            t_name = str(res["target_name"])
            sent = self.shm.send_hack_vehicle(t_kind, t_name, duration_sec=HACK_DURATION_SEC)
            self.audio.play_hack_sfx()
            self._hack_cooldown_until = now + HACK_COOLDOWN_SEC

            if self._current_lang == MW_LANG_ENGLISH:
                popup_text = f"{t_name.upper()} VEHICLE DISABLED FOR {int(HACK_DURATION_SEC)} SECONDS!"
            else:
                popup_text = f"KENDARAAN {t_name.upper()} DIBERHENTIKAN {int(HACK_DURATION_SEC)} DETIK!"

            return {
                "ok": sent,
                "target_name": t_name,
                "rank": res.get("rank", 0),
                "car_model": res.get("car_model", ""),
                "dist_m": res.get("dist_m", 0.0),
                "is_cop": bool(res.get("is_cop", False)),
                "duration_sec": int(HACK_DURATION_SEC),
                "cooldown_sec": int(HACK_COOLDOWN_SEC),
                "popup_text": popup_text,
            }
        if name == "overclock_nitro":
            now = time.monotonic()
            rem = self._overclock_cooldown_until - now
            if rem > 0.05:
                return {
                    "ok": False,
                    "on_cooldown": True,
                    "cooldown_remaining_sec": round(rem, 1),
                    "error": f"Overclock Nitro masih cooldown {round(rem, 1)} detik.",
                }
            if snap is None or not snap.in_game:
                return {"ok": False, "error": "not_in_game"}
            if not snap.has_nos:
                return {"ok": False, "error": "Mobil tidak terpasang Nitro (NOS)."}
            if snap.speed_kmh < OVERCLOCK_MIN_SPEED_KMH:
                return {
                    "ok": False,
                    "error": f"Kecepatan terlalu rendah ({round(snap.speed_kmh, 1)} km/h), butuh minimal 60 km/h untuk Overclock Nitro.",
                }

            sent = self.shm.send_overclock_nitro(OVERCLOCK_NOS_DELTA, OVERCLOCK_DURATION_SEC)
            self.audio.play_overclock_sfx()
            self._overclock_cooldown_until = now + OVERCLOCK_COOLDOWN_SEC
            return {
                "ok": sent,
                "nos_added_pct": int(round(OVERCLOCK_NOS_DELTA * 100)),
                "duration_sec": OVERCLOCK_DURATION_SEC,
                "cooldown_sec": int(OVERCLOCK_COOLDOWN_SEC),
                "popup_text": (
                    "+40% NITRO PURGE & TURBO OVERBOOST!"
                    if self._current_lang == MW_LANG_ENGLISH
                    else "PURGE NITRO +40% & OVERBOOST TURBO!"
                ),
            }
        if name == "call_friend_ram":
            now = time.monotonic()
            rem = self._ambush_cooldown_until - now
            if rem > 0.05:
                return {
                    "ok": False,
                    "on_cooldown": True,
                    "cooldown_remaining_sec": round(rem, 1),
                    "error": f"Panggilan teman masih cooldown {round(rem, 1)} detik.",
                }
            target_query = str(args.get("target", "")).strip()
            res = resolve_hack_target(snap, target_query=target_query)
            if not res.get("ok"):
                return res

            t_kind = int(res["target_kind"])
            t_name = str(res["target_name"])
            sent = self.shm.send_call_friend_ram(t_kind, t_name, duration_sec=AMBUSH_DURATION_SEC)
            self.audio.play_phone_call_sfx()
            self._ambush_cooldown_until = now + AMBUSH_COOLDOWN_SEC

            return {
                "ok": sent,
                "target_name": t_name,
                "rank": res.get("rank", 0),
                "car_model": res.get("car_model", ""),
                "dist_m": res.get("dist_m", 0.0),
                "is_cop": bool(res.get("is_cop", False)),
                "duration_sec": int(AMBUSH_DURATION_SEC),
                "cooldown_sec": int(AMBUSH_COOLDOWN_SEC),
            }
        return {"error": f"Unknown tool: {name}"}

    async def _run_live_session(self, model_name: str, language_id: int, voice_name: str):
        active_voice = voice_name or "Charon"
        cfg = build_live_config(
            language_id=language_id,
            voice_en=active_voice,
            voice_id=active_voice,
            resumption_handle=self._resumption_handle,
        )
        log.info(
            "Connecting Gemini Live session (model=%s, lang=%s, voice=%s)",
            model_name,
            "English" if language_id == MW_LANG_ENGLISH else "Indonesia",
            active_voice,
        )
        self._sync_status(1, "CONNECTING")

        self._reconnect_reason = None
        self._recording_preview_key = None
        self._recording_preview_buf = bytearray()
        self._turn_squelch_played = False
        self._proactive.reset()
        self._proactive_in_flight_until = 0.0
        async with self.client.aio.live.connect(model=model_name, config=cfg) as session:
            log.info("Gemini Live session connected (voice=%s).", active_voice)
            self._sync_status(2, "READY")
            self.shm.send_show_hud(
                "AI RADIO READY [EN] (HOLD B)"
                if language_id == MW_LANG_ENGLISH
                else "AI RADIO AKTIF [ID] (TAHAN B)"
            )

            async def sender_loop():
                prev_ptt = False
                while not self._stop_event.is_set() and self._reconnect_reason is None:
                    enabled, lang, ptt_held, _, shm_voice, preview_seq, vol_pct = self._poll_state()
                    if self._last_snap is not None:
                        s_seq = int(self._last_snap.slipstream_slingshot_seq)
                        if self._last_slingshot_seq is None:
                            self._last_slingshot_seq = s_seq
                        elif s_seq > self._last_slingshot_seq:
                            self._last_slingshot_seq = s_seq
                            self.audio.play_slipstream_sfx()

                        ah_seq = int(self._last_snap.ambush_hit_seq)
                        if self._last_ambush_hit_seq is None:
                            self._last_ambush_hit_seq = ah_seq
                        elif ah_seq > self._last_ambush_hit_seq:
                            self._last_ambush_hit_seq = ah_seq
                            self.audio.play_ambush_hit_sfx()
                    self.music.set_ducked(bool(ptt_held or self.audio.is_playing()))
                    self._sync_status(
                        2,
                        "MIC" if ptt_held else ("AI" if self.audio.is_playing() else "READY"),
                    )
                    if not enabled:
                        self._reconnect_reason = "disabled"
                        break
                    if lang != language_id:
                        self._current_lang = lang
                        self._resumption_handle = None
                        self._reconnect_reason = "language_changed"
                        break

                    if self._last_preview_seq is None:
                        self._last_preview_seq = preview_seq
                    elif preview_seq != self._last_preview_seq:
                        self._last_preview_seq = preview_seq
                        self._pending_preview = True
                        self._preview_trigger_at = time.monotonic() + 0.18

                    if shm_voice and shm_voice != active_voice:
                        if self._pending_voice_name != shm_voice:
                            self._pending_voice_name = shm_voice
                            self._voice_change_at = time.monotonic() + 0.30
                    elif shm_voice == active_voice:
                        self._pending_voice_name = None

                    if self._pending_voice_name and time.monotonic() >= self._voice_change_at:
                        self._current_voice = self._pending_voice_name
                        self._pending_voice_name = None
                        self._resumption_handle = None
                        self._last_preview_seq = preview_seq
                        self._pending_preview = True
                        self._preview_trigger_at = 0.0
                        self._reconnect_reason = "voice_changed"
                        log.info("Switching AI voice model -> %s", self._current_voice)
                        break

                    if ptt_held and not prev_ptt:
                        self._pending_preview = False
                        self._recording_preview_key = None
                        self._turn_squelch_played = False
                        self._proactive_in_flight_until = 0.0
                        self._subtitle_parts.clear()
                        self.shm.update_subtitle("", active=False)
                        self.audio.clear_playback()
                        self.audio.clear_input()
                        self.audio.set_capturing(True)
                        self.audio.play_ptt_on_cue()
                        log.debug("PTT pressed (B) -> activity_start")
                        await session.send_realtime_input(activity_start=types.ActivityStart())
                    elif not ptt_held and prev_ptt:
                        # Capture 65ms tail while still active so final syllables aren't clipped
                        await asyncio.sleep(0.065)
                        self.audio.set_capturing(False, clear_queue=False)
                        flushed = 0
                        while True:
                            tail = self.audio.pop_mic_chunk()
                            if tail is None:
                                break
                            await session.send_realtime_input(
                                audio=types.Blob(data=tail, mime_type="audio/pcm;rate=16000")
                            )
                            flushed += 1
                        self.audio.play_ptt_off_cue()
                        log.debug("PTT released -> flushed=%d chunks -> activity_end", flushed)
                        await session.send_realtime_input(activity_end=types.ActivityEnd())

                    prev_ptt = ptt_held

                    if ptt_held:
                        sent = 0
                        while sent < 8:
                            chunk = self.audio.pop_mic_chunk()
                            if chunk is None:
                                break
                            await session.send_realtime_input(
                                audio=types.Blob(data=chunk, mime_type="audio/pcm;rate=16000")
                            )
                            sent += 1
                    elif self._pending_preview and not self._pending_voice_name and time.monotonic() >= self._preview_trigger_at:
                        self._pending_preview = False
                        if vol_pct <= 0:
                            self.audio.clear_playback()
                        else:
                            cache_key = (active_voice, language_id)
                            cached_pcm = self._preview_cache.get(cache_key)
                            self.audio.clear_playback()
                            if cached_pcm:
                                self.audio.push_playback_pcm(cached_pcm)
                                log.info("Playing cached voice preview (voice=%s, vol=%d%%)", active_voice, vol_pct)
                            else:
                                self._recording_preview_key = cache_key
                                self._recording_preview_buf = bytearray()
                                prompt_txt = (
                                    "Ucapkan tepat kalimat ini saja tanpa tambahan apa pun: Saya siap membantu."
                                    if language_id == MW_LANG_INDONESIA
                                    else "Say only this exact phrase and nothing else: Ready to assist."
                                )
                                log.info("Requesting live voice preview (voice=%s, vol=%d%%)", active_voice, vol_pct)
                                await session.send_client_content(
                                    turns=types.Content(
                                        role="user",
                                        parts=[types.Part(text=prompt_txt)],
                                    ),
                                    turn_complete=True,
                                )
                    elif (
                        not self._pending_preview
                        and not self._pending_voice_name
                        and self._recording_preview_key is None
                        and not self.audio.is_playing()
                        and time.monotonic() >= self._proactive_in_flight_until
                        and self._last_snap is not None
                    ):
                        alert = self._proactive.check(self._last_snap, time.monotonic(), language_id)
                        if alert:
                            self._turn_squelch_played = False
                            self._proactive_in_flight_until = time.monotonic() + 5.0
                            self.shm.send_show_hud(alert["hud_banner"])
                            log.info("Proactive alert [%s]: %s", alert["event"], alert["hud_banner"])
                            await session.send_client_content(
                                turns=types.Content(
                                    role="user",
                                    parts=[types.Part(text=alert["prompt"])],
                                ),
                                turn_complete=True,
                            )

                    await asyncio.sleep(0.010)

                if prev_ptt:
                    self.audio.set_capturing(False, clear_queue=True)

            async def receiver_loop():
                while not self._stop_event.is_set() and self._reconnect_reason is None:
                    received_any = False
                    async for response in session.receive():
                        received_any = True
                        if self._stop_event.is_set() or self._reconnect_reason is not None:
                            break

                        if getattr(response, "session_resumption_update", None):
                            sru = response.session_resumption_update
                            if getattr(sru, "resumable", False) and getattr(sru, "new_handle", None):
                                self._resumption_handle = sru.new_handle

                        if getattr(response, "go_away", None):
                            log.info("Received GoAway signal; scheduling clean session resume.")
                            self._reconnect_reason = "go_away"
                            break

                        content = getattr(response, "server_content", None)
                        if content:
                            if getattr(content, "interrupted", False):
                                self.audio.clear_playback()
                                self._recording_preview_key = None
                                self._recording_preview_buf = bytearray()
                                self._turn_squelch_played = False
                                self._proactive_in_flight_until = 0.0
                                self._subtitle_parts.clear()
                                self.shm.update_subtitle("", active=False)
                            if getattr(content, "model_turn", None) and content.model_turn.parts:
                                for part in content.model_turn.parts:
                                    inline = getattr(part, "inline_data", None)
                                    if inline and getattr(inline, "data", None):
                                        if self._recording_preview_key is not None:
                                            self._recording_preview_buf.extend(inline.data)
                                        elif not self._turn_squelch_played:
                                            self._turn_squelch_played = True
                                            self.audio.play_radio_squelch()
                                        self.audio.push_playback_pcm(inline.data)
                            if getattr(content, "input_transcription", None):
                                txt = getattr(content.input_transcription, "text", "")
                                if txt:
                                    log.info("Player: %s", txt)
                            if getattr(content, "output_transcription", None):
                                txt = getattr(content.output_transcription, "text", "")
                                if txt:
                                    log.info("Crosslink: %s", txt)
                                    if self._recording_preview_key is None and self._subtitles_enabled:
                                        self._subtitle_parts.append(txt)
                                        clean_sub = sanitize_subtitle("".join(self._subtitle_parts))
                                        if clean_sub:
                                            self.shm.update_subtitle(clean_sub, active=True)
                            if getattr(content, "turn_complete", False):
                                log.debug("Crosslink turn_complete=True")
                                was_squelched = self._turn_squelch_played
                                self._turn_squelch_played = False
                                self._proactive_in_flight_until = 0.0
                                if self._recording_preview_key is not None:
                                    if len(self._recording_preview_buf) >= 4800:
                                        self._preview_cache[self._recording_preview_key] = bytes(self._recording_preview_buf)
                                    self._recording_preview_key = None
                                    self._recording_preview_buf = bytearray()
                                else:
                                    if was_squelched:
                                        self.audio.play_radio_squelch_end()
                                    if self._subtitles_enabled and self._subtitle_parts:
                                        clean_sub = sanitize_subtitle("".join(self._subtitle_parts))
                                        if clean_sub:
                                            self.shm.update_subtitle(clean_sub, active=False)
                                    self._subtitle_parts.clear()

                        tool_call = getattr(response, "tool_call", None)
                        if tool_call and getattr(tool_call, "function_calls", None):
                            fn_responses = []
                            for fc in tool_call.function_calls:
                                args = dict(fc.args) if fc.args else {}
                                log.info("Tool call: %s(%s)", fc.name, args)
                                result = await asyncio.to_thread(self._execute_tool, fc.name, args)
                                fn_responses.append(
                                    types.FunctionResponse(
                                        id=fc.id,
                                        name=fc.name,
                                        response={"result": result},
                                    )
                                )
                            await session.send_tool_response(function_responses=fn_responses)

                    if not received_any:
                        log.info("Live receive stream ended cleanly.")
                        break

            send_task = asyncio.create_task(sender_loop())
            recv_task = asyncio.create_task(receiver_loop())
            done, pending = await asyncio.wait(
                [send_task, recv_task],
                return_when=asyncio.FIRST_COMPLETED,
            )
            for p in pending:
                p.cancel()
                try:
                    await p
                except asyncio.CancelledError:
                    pass
            for d in done:
                exc = d.exception()
                if exc is not None:
                    raise exc

    async def run(self):
        self.audio.start()
        candidate_models = [
            self.ini["model"],
            "gemini-2.5-flash-native-audio-preview-12-2025",
            "gemini-2.5-flash-native-audio-preview-09-2025",
        ]
        # Deduplicate while preserving order
        models = list(dict.fromkeys([m for m in candidate_models if m]))
        model_idx = 0
        last_status_code = 0
        last_status_msg = ""
        prev_offline_ptt = False

        try:
            while not self._stop_event.is_set():
                enabled, lang, ptt_held, _, shm_voice, preview_seq, _ = self._poll_state()
                self._current_lang = lang
                if shm_voice:
                    self._current_voice = shm_voice
                if self._last_preview_seq is None:
                    self._last_preview_seq = preview_seq
                elif preview_seq != self._last_preview_seq:
                    self._last_preview_seq = preview_seq
                    self._pending_preview = True
                    self._preview_trigger_at = 0.0
                if not enabled:
                    self._sync_status(0, "DISABLED")
                    prev_offline_ptt = ptt_held
                    await asyncio.sleep(0.1)
                    continue

                if ptt_held and not prev_offline_ptt and last_status_code == 3:
                    self.audio.push_playback_pcm(synthesize_radio_beep(420.0, 90, 0.14))
                prev_offline_ptt = ptt_held

                model_name = models[min(model_idx, len(models) - 1)]
                try:
                    last_status_code = 1
                    last_status_msg = "CONNECTING"
                    self._sync_status(1, "CONNECTING")
                    await self._run_live_session(model_name, self._current_lang, self._current_voice)
                except Exception as e:
                    err_str = str(e)
                    log.error("Live session error (%s): %s", model_name, err_str)
                    low = err_str.lower()
                    if "1225" in low or "refused" in low or "localhost" in low:
                        short_err = "PROXY/NET ERR (1225)"
                    elif "api key" in low or "401" in low or "403" in low or "unauthorized" in low or "permission" in low:
                        short_err = "INVALID API KEY"
                    else:
                        short_err = f"ERR: {err_str[:46]}"
                    last_status_code = 3
                    last_status_msg = short_err
                    self._sync_status(3, short_err)
                    if ("not found" in low or "not supported" in low) and model_idx + 1 < len(models):
                        model_idx += 1
                        self._resumption_handle = None
                        log.warning("Falling back to model: %s", models[model_idx])
                        continue
                    for _ in range(40):
                        if self._stop_event.is_set():
                            break
                        en2, _, ptt2, _, _, _, _ = self._poll_state()
                        if en2 and ptt2 and not prev_offline_ptt:
                            self.audio.push_playback_pcm(synthesize_radio_beep(420.0, 90, 0.14))
                        prev_offline_ptt = ptt2
                        self._sync_status(3 if en2 else 0, last_status_msg if en2 else "DISABLED")
                        await asyncio.sleep(0.05)
        finally:
            self._sync_status(0, "STOPPED")
            self.music.close()
            self.audio.stop()
            self.shm.close()


def main():
    parser = argparse.ArgumentParser(description="NFSMW Gemini Live Voice Sidecar")
    parser.add_argument("--standalone", action="store_true", help="Run without speed.exe SHM (test mic/Gemini directly)")
    args = parser.parse_args()

    sidecar = GeminiVoiceSidecar(standalone=args.standalone)
    for sig in (signal.SIGINT, signal.SIGTERM):
        try:
            signal.signal(sig, lambda *_: sidecar.stop())
        except Exception:
            pass

    asyncio.run(sidecar.run())


if __name__ == "__main__":
    main()
