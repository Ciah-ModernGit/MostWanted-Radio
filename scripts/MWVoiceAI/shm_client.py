import ctypes
import time
from dataclasses import dataclass, field
from typing import Dict, List, Optional

MW_VOICE_SHM_NAME = "Local\\NFSMW_GeminiVoice_SHM_v1"
MW_VOICE_MAGIC = 0x4D575631
MW_VOICE_VERSION = 1

MW_MAX_RACERS = 8
MW_MAX_COPS = 16
MW_MAX_ROADBLOCKS = 8
MW_MAX_TRACKS = 32

MW_LANG_ENGLISH = 0
MW_LANG_INDONESIA = 1

MW_NOS_NONE = 0
MW_NOS_FULL = 1
MW_NOS_ACTIVE = 2
MW_NOS_RECHARGING = 3
MW_NOS_COOLDOWN_DELAY = 4

MW_CMD_NONE = 0
MW_CMD_SET_GPS = 1
MW_CMD_CLEAR_GPS = 2
MW_CMD_SHOW_HUD = 3
MW_CMD_SET_LANG = 4
MW_CMD_SET_VOICE_VOL = 5
MW_CMD_SET_SUBTITLES = 6
MW_CMD_HACK_VEHICLE = 7
MW_CMD_OVERCLOCK_NITRO = 8
MW_CMD_CALL_FRIEND_RAM = 9

MW_MUSIC_CMD_NONE = 0
MW_MUSIC_CMD_NEXT = 1
MW_MUSIC_CMD_PLAY_HASH = 2
MW_MUSIC_CMD_SET_VOL = 3
MW_MUSIC_CMD_MUTE = 4
MW_MUSIC_CMD_UNMUTE = 5


class MWRacerEntry(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        ("rank", ctypes.c_int32),
        ("is_player", ctypes.c_int32),
        ("pos", ctypes.c_float * 3),
        ("speed_kmh", ctypes.c_float),
        ("dist_3d", ctypes.c_float),
        ("signed_ahead_m", ctypes.c_float),
        ("name", ctypes.c_char * 32),
        ("car_model", ctypes.c_char * 32),
        ("rim_name", ctypes.c_char * 32),
        ("upg_tires", ctypes.c_int8),
        ("upg_brakes", ctypes.c_int8),
        ("upg_chassis", ctypes.c_int8),
        ("upg_transmission", ctypes.c_int8),
        ("upg_engine", ctypes.c_int8),
        ("upg_induction", ctypes.c_int8),
        ("upg_nos", ctypes.c_int8),
        ("junkman_mask", ctypes.c_uint8),
        ("tire_damage", ctypes.c_uint8 * 4),
        ("blown_tires", ctypes.c_int32),
    ]


class MWTrackEntry(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        ("hash", ctypes.c_uint32),
        ("title", ctypes.c_char * 40),
        ("artist", ctypes.c_char * 40),
    ]


class MWCopEntry(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        ("pos", ctypes.c_float * 3),
        ("dist_m", ctypes.c_float),
        ("is_heli", ctypes.c_int32),
    ]


class MWRoadblockEntry(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        ("pos", ctypes.c_float * 3),
        ("dir", ctypes.c_float * 3),
        ("dist_m", ctypes.c_float),
    ]


class MWVoiceSharedMemory(ctypes.Structure):
    _pack_ = 4
    _fields_ = [
        # Header (20 bytes)
        ("magic", ctypes.c_uint32),
        ("version", ctypes.c_uint32),
        ("telemetry_seq", ctypes.c_uint32),
        ("game_pid", ctypes.c_uint32),
        ("last_tick_ms", ctypes.c_uint32),
        # Settings & Live State (32 bytes)
        ("voice_enabled", ctypes.c_int32),
        ("language_id", ctypes.c_int32),
        ("ptt_key_vk", ctypes.c_int32),
        ("ptt_held", ctypes.c_int32),
        ("game_focused", ctypes.c_int32),
        ("in_game", ctypes.c_int32),
        ("is_paused", ctypes.c_int32),
        ("cop_speech_playing", ctypes.c_int32),
        # Player Telemetry (108 bytes)
        ("pos", ctypes.c_float * 3),
        ("fwd", ctypes.c_float * 3),
        ("speed_kmh", ctypes.c_float),
        ("gear", ctypes.c_int32),
        ("has_nos", ctypes.c_int32),
        ("nos_capacity", ctypes.c_float),
        ("nos_active", ctypes.c_int32),
        ("nos_state", ctypes.c_int32),
        ("nos_recharge_rate", ctypes.c_float),
        ("nos_eta_full_sec", ctypes.c_float),
        ("bounty", ctypes.c_int32),
        ("district_name", ctypes.c_char * 48),
        # Race Telemetry (524 bytes)
        ("in_race", ctypes.c_int32),
        ("player_rank", ctypes.c_int32),
        ("racer_count", ctypes.c_int32),
        ("racers", MWRacerEntry * MW_MAX_RACERS),
        # Pursuit Telemetry (576 bytes)
        ("in_pursuit", ctypes.c_int32),
        ("heat_level", ctypes.c_float),
        ("is_evading", ctypes.c_int32),
        ("cooldown_progress", ctypes.c_float),
        ("busted_progress", ctypes.c_float),
        ("cop_count", ctypes.c_int32),
        ("heli_present", ctypes.c_int32),
        ("cops", MWCopEntry * MW_MAX_COPS),
        ("roadblock_count", ctypes.c_int32),
        ("roadblocks", MWRoadblockEntry * MW_MAX_ROADBLOCKS),
        # Command Mailbox (156 bytes)
        ("cmd_seq", ctypes.c_uint32),
        ("cmd_ack_seq", ctypes.c_uint32),
        ("cmd_type", ctypes.c_int32),
        ("gps_target", ctypes.c_float * 3),
        ("hud_msg", ctypes.c_char * 128),
        ("lang_target", ctypes.c_int32),
        # Sidecar UI Status (76 bytes)
        ("sidecar_connected", ctypes.c_int32),
        ("ai_speaking", ctypes.c_int32),
        ("sidecar_heartbeat_ms", ctypes.c_uint32),
        ("sidecar_status_text", ctypes.c_char * 64),
        # Extended Player & Active GPS Overlay State (72 bytes)
        ("cash", ctypes.c_int32),
        ("gps_active", ctypes.c_int32),
        ("gps_label", ctypes.c_char * 64),
        # Independent AI Voice Output Volume (4 bytes)
        ("voice_volume_pct", ctypes.c_int32),
        # Voice Model & Live Audio Preview Trigger (40 bytes)
        ("voice_model_idx", ctypes.c_int32),
        ("voice_model_name", ctypes.c_char * 32),
        ("preview_seq", ctypes.c_uint32),
        # Player Vehicle Specs & Tire Damage (80 bytes)
        ("player_car_model", ctypes.c_char * 32),
        ("player_rim_name", ctypes.c_char * 32),
        ("player_upg", ctypes.c_int8 * 7),
        ("player_junkman_mask", ctypes.c_uint8),
        ("player_tire_damage", ctypes.c_uint8 * 4),
        ("player_blown_tires", ctypes.c_int32),
        # Dedicated Music Mailbox & EA Trax State (2848 bytes)
        ("music_cmd_seq", ctypes.c_uint32),
        ("music_cmd_ack_seq", ctypes.c_uint32),
        ("music_cmd_type", ctypes.c_int32),
        ("music_cmd_hash", ctypes.c_uint32),
        ("music_cmd_vol_pct", ctypes.c_int32),
        ("music_ready", ctypes.c_int32),
        ("music_volume_pct", ctypes.c_int32),
        ("current_track_title", ctypes.c_char * 64),
        ("current_track_artist", ctypes.c_char * 64),
        ("track_count", ctypes.c_int32),
        ("tracks", MWTrackEntry * MW_MAX_TRACKS),
        # Live AI Subtitles & Music Toast Banner (496 bytes)
        ("subtitles_enabled", ctypes.c_int32),
        ("subtitle_active", ctypes.c_int32),
        ("subtitle_seq", ctypes.c_uint32),
        ("subtitle_text", ctypes.c_char * 384),
        ("music_banner_seq", ctypes.c_uint32),
        ("music_banner_text", ctypes.c_char * 96),
        # Vehicle ECU Hack Pop-Up & Live Countdown State (80 bytes)
        ("hack_active", ctypes.c_int32),
        ("hack_seq", ctypes.c_uint32),
        ("hack_remaining_sec", ctypes.c_float),
        ("hack_cooldown_sec", ctypes.c_float),
        ("hack_popup_text", ctypes.c_char * 64),
        # Overclock Nitro & Slipstream Draft Assist State (128 bytes, total 5880)
        ("overclock_active", ctypes.c_int32),
        ("overclock_seq", ctypes.c_uint32),
        ("overclock_remaining_sec", ctypes.c_float),
        ("overclock_cooldown_sec", ctypes.c_float),
        ("overclock_popup_text", ctypes.c_char * 64),
        ("slipstream_active", ctypes.c_int32),
        ("slipstream_slingshot_seq", ctypes.c_uint32),
        ("slipstream_charge", ctypes.c_float),
        ("slipstream_dist_m", ctypes.c_float),
        ("slipstream_target", ctypes.c_char * 32),
        # Crew Ambush ("Call a Friend to Ram Target") State (84 bytes, total 5964)
        ("ambush_active", ctypes.c_int32),
        ("ambush_seq", ctypes.c_uint32),
        ("ambush_hit_seq", ctypes.c_uint32),
        ("ambush_remaining_sec", ctypes.c_float),
        ("ambush_cooldown_sec", ctypes.c_float),
        ("ambush_popup_text", ctypes.c_char * 64),
    ]


EXPECTED_SHM_SIZE = 5964
assert ctypes.sizeof(MWRacerEntry) == 144
assert ctypes.sizeof(MWTrackEntry) == 84
assert ctypes.sizeof(MWCopEntry) == 20
assert ctypes.sizeof(MWRoadblockEntry) == 28
assert ctypes.sizeof(MWVoiceSharedMemory) == EXPECTED_SHM_SIZE


@dataclass
class TrackSnap:
    hash: int
    title: str
    artist: str


@dataclass
class RacerSnap:
    rank: int
    is_player: bool
    pos: tuple
    speed_kmh: float
    dist_3d: float
    signed_ahead_m: float
    name: str
    car_model: str = ""
    rim_name: str = ""
    upgrades: Optional[dict] = None
    junkman_mask: int = 0
    tire_damage: tuple = (0, 0, 0, 0)
    blown_tires: int = 0


@dataclass
class CopSnap:
    pos: tuple
    dist_m: float
    is_heli: bool


@dataclass
class RoadblockSnap:
    pos: tuple
    dir: tuple
    dist_m: float


@dataclass
class TelemetrySnapshot:
    telemetry_seq: int
    game_pid: int
    last_tick_ms: int
    voice_enabled: bool
    language_id: int
    ptt_key_vk: int
    ptt_held: bool
    game_focused: bool
    in_game: bool
    is_paused: bool
    cop_speech_playing: bool
    pos: tuple
    fwd: tuple
    speed_kmh: float
    gear: int
    has_nos: bool
    nos_capacity: float
    nos_active: bool
    nos_state: int
    nos_recharge_rate: float
    nos_eta_full_sec: float
    bounty: int
    district_name: str
    in_race: bool
    player_rank: int
    racers: List[RacerSnap]
    in_pursuit: bool
    heat_level: float
    is_evading: bool
    cooldown_progress: float
    busted_progress: float
    cop_count: int
    heli_present: bool
    cops: List[CopSnap]
    roadblocks: List[RoadblockSnap]
    sidecar_connected: int = 0
    ai_speaking: bool = False
    sidecar_status_text: str = ""
    cash: int = 0
    gps_active: bool = False
    gps_label: str = ""
    voice_volume_pct: int = 150
    voice_model_idx: int = 0
    voice_model_name: str = "Charon"
    preview_seq: int = 0
    player_car_model: str = ""
    player_rim_name: str = ""
    player_upgrades: Dict[str, int] = field(default_factory=dict)
    player_junkman_mask: int = 0
    player_tire_damage: tuple = (0, 0, 0, 0)
    player_blown_tires: int = 0
    music_ready: bool = False
    music_volume_pct: int = 75
    current_track_title: str = ""
    current_track_artist: str = ""
    tracks: List[TrackSnap] = field(default_factory=list)
    subtitles_enabled: bool = True
    subtitle_active: bool = False
    subtitle_seq: int = 0
    subtitle_text: str = ""
    music_banner_seq: int = 0
    music_banner_text: str = ""
    hack_active: bool = False
    hack_seq: int = 0
    hack_remaining_sec: float = 0.0
    hack_cooldown_sec: float = 0.0
    hack_popup_text: str = ""
    overclock_active: bool = False
    overclock_seq: int = 0
    overclock_remaining_sec: float = 0.0
    overclock_cooldown_sec: float = 0.0
    overclock_popup_text: str = ""
    slipstream_active: int = 0
    slipstream_slingshot_seq: int = 0
    slipstream_charge: float = 0.0
    slipstream_dist_m: float = 0.0
    slipstream_target: str = ""
    ambush_active: bool = False
    ambush_seq: int = 0
    ambush_hit_seq: int = 0
    ambush_remaining_sec: float = 0.0
    ambush_cooldown_sec: float = 0.0
    ambush_popup_text: str = ""


class SHMClient:
    FILE_MAP_ALL_ACCESS = 0x000F001F

    def __init__(self, name: str = MW_VOICE_SHM_NAME):
        self.name = name
        self._kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        self._kernel32.OpenFileMappingA.argtypes = [ctypes.c_uint32, ctypes.c_int, ctypes.c_char_p]
        self._kernel32.OpenFileMappingA.restype = ctypes.c_void_p
        self._kernel32.MapViewOfFile.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_uint32, ctypes.c_size_t]
        self._kernel32.MapViewOfFile.restype = ctypes.c_void_p
        self._kernel32.UnmapViewOfFile.argtypes = [ctypes.c_void_p]
        self._kernel32.CloseHandle.argtypes = [ctypes.c_void_p]
        self._kernel32.GetTickCount.argtypes = []
        self._kernel32.GetTickCount.restype = ctypes.c_uint32

        self._handle: Optional[int] = None
        self._view: Optional[int] = None
        self._struct: Optional[MWVoiceSharedMemory] = None

    def connect(self) -> bool:
        if self._struct is not None:
            return True
        h = self._kernel32.OpenFileMappingA(self.FILE_MAP_ALL_ACCESS, False, self.name.encode("ascii"))
        if not h:
            return False
        v = self._kernel32.MapViewOfFile(h, self.FILE_MAP_ALL_ACCESS, 0, 0, EXPECTED_SHM_SIZE)
        if not v:
            self._kernel32.CloseHandle(h)
            return False
        s = MWVoiceSharedMemory.from_address(v)
        if s.magic != MW_VOICE_MAGIC or s.version != MW_VOICE_VERSION:
            self._kernel32.UnmapViewOfFile(v)
            self._kernel32.CloseHandle(h)
            return False
        self._handle = h
        self._view = v
        self._struct = s
        return True

    def close(self):
        if self._view:
            self._kernel32.UnmapViewOfFile(self._view)
            self._view = None
        if self._handle:
            self._kernel32.CloseHandle(self._handle)
            self._handle = None
        self._struct = None

    @staticmethod
    def _decode_cstr(raw: bytes) -> str:
        return raw.split(b"\x00", 1)[0].decode("ascii", errors="replace")

    def read_snapshot(self) -> Optional[TelemetrySnapshot]:
        if not self.connect():
            return None
        assert self._struct is not None

        buf = MWVoiceSharedMemory()
        for _ in range(5):
            seq1 = self._struct.telemetry_seq
            if seq1 & 1:
                time.sleep(0.001)
                continue
            ctypes.memmove(ctypes.byref(buf), self._view, EXPECTED_SHM_SIZE)
            seq2 = self._struct.telemetry_seq
            if seq1 == seq2:
                break

        if buf.magic != MW_VOICE_MAGIC:
            return None

        racers = []
        rc = max(0, min(MW_MAX_RACERS, int(buf.racer_count)))
        for i in range(rc):
            r = buf.racers[i]
            racers.append(RacerSnap(
                rank=int(r.rank),
                is_player=bool(r.is_player),
                pos=(float(r.pos[0]), float(r.pos[1]), float(r.pos[2])),
                speed_kmh=float(r.speed_kmh),
                dist_3d=float(r.dist_3d),
                signed_ahead_m=float(r.signed_ahead_m),
                name=self._decode_cstr(bytes(r.name)),
                car_model=self._decode_cstr(bytes(r.car_model)),
                rim_name=self._decode_cstr(bytes(r.rim_name)),
                upgrades={
                    "tires": int(r.upg_tires),
                    "brakes": int(r.upg_brakes),
                    "chassis": int(r.upg_chassis),
                    "transmission": int(r.upg_transmission),
                    "engine": int(r.upg_engine),
                    "induction": int(r.upg_induction),
                    "nos": int(r.upg_nos),
                },
                junkman_mask=int(r.junkman_mask),
                tire_damage=tuple(int(r.tire_damage[w]) for w in range(4)),
                blown_tires=int(r.blown_tires),
            ))

        tracks = []
        tc = max(0, min(MW_MAX_TRACKS, int(buf.track_count)))
        for i in range(tc):
            t = buf.tracks[i]
            tracks.append(TrackSnap(
                hash=int(t.hash),
                title=self._decode_cstr(bytes(t.title)),
                artist=self._decode_cstr(bytes(t.artist)),
            ))

        upg_names = ("tires", "brakes", "chassis", "transmission", "engine", "induction", "nos")
        player_upgrades = {upg_names[idx]: int(buf.player_upg[idx]) for idx in range(7)}

        cops = []
        cc = max(0, min(MW_MAX_COPS, int(buf.cop_count)))
        for i in range(cc):
            c = buf.cops[i]
            cops.append(CopSnap(
                pos=(float(c.pos[0]), float(c.pos[1]), float(c.pos[2])),
                dist_m=float(c.dist_m),
                is_heli=bool(c.is_heli),
            ))

        rbs = []
        rbc = max(0, min(MW_MAX_ROADBLOCKS, int(buf.roadblock_count)))
        for i in range(rbc):
            rb = buf.roadblocks[i]
            rbs.append(RoadblockSnap(
                pos=(float(rb.pos[0]), float(rb.pos[1]), float(rb.pos[2])),
                dir=(float(rb.dir[0]), float(rb.dir[1]), float(rb.dir[2])),
                dist_m=float(rb.dist_m),
            ))

        return TelemetrySnapshot(
            telemetry_seq=int(buf.telemetry_seq),
            game_pid=int(buf.game_pid),
            last_tick_ms=int(buf.last_tick_ms),
            voice_enabled=bool(buf.voice_enabled),
            language_id=int(buf.language_id),
            ptt_key_vk=int(buf.ptt_key_vk),
            ptt_held=bool(buf.ptt_held),
            game_focused=bool(buf.game_focused),
            in_game=bool(buf.in_game),
            is_paused=bool(buf.is_paused),
            cop_speech_playing=bool(buf.cop_speech_playing),
            pos=(float(buf.pos[0]), float(buf.pos[1]), float(buf.pos[2])),
            fwd=(float(buf.fwd[0]), float(buf.fwd[1]), float(buf.fwd[2])),
            speed_kmh=float(buf.speed_kmh),
            gear=int(buf.gear),
            has_nos=bool(buf.has_nos),
            nos_capacity=float(buf.nos_capacity),
            nos_active=bool(buf.nos_active),
            nos_state=int(buf.nos_state),
            nos_recharge_rate=float(buf.nos_recharge_rate),
            nos_eta_full_sec=float(buf.nos_eta_full_sec),
            bounty=int(buf.bounty),
            district_name=self._decode_cstr(bytes(buf.district_name)),
            in_race=bool(buf.in_race),
            player_rank=int(buf.player_rank),
            racers=racers,
            in_pursuit=bool(buf.in_pursuit),
            heat_level=float(buf.heat_level),
            is_evading=bool(buf.is_evading),
            cooldown_progress=float(buf.cooldown_progress),
            busted_progress=float(buf.busted_progress),
            cop_count=cc,
            heli_present=bool(buf.heli_present),
            cops=cops,
            roadblocks=rbs,
            sidecar_connected=int(buf.sidecar_connected),
            ai_speaking=bool(buf.ai_speaking),
            sidecar_status_text=self._decode_cstr(bytes(buf.sidecar_status_text)),
            cash=int(buf.cash),
            gps_active=bool(buf.gps_active),
            gps_label=self._decode_cstr(bytes(buf.gps_label)),
            voice_volume_pct=max(0, min(200, int(buf.voice_volume_pct))),
            voice_model_idx=int(buf.voice_model_idx),
            voice_model_name=self._decode_cstr(bytes(buf.voice_model_name)) or "Charon",
            preview_seq=int(buf.preview_seq),
            player_car_model=self._decode_cstr(bytes(buf.player_car_model)),
            player_rim_name=self._decode_cstr(bytes(buf.player_rim_name)),
            player_upgrades=player_upgrades,
            player_junkman_mask=int(buf.player_junkman_mask),
            player_tire_damage=tuple(int(buf.player_tire_damage[w]) for w in range(4)),
            player_blown_tires=int(buf.player_blown_tires),
            music_ready=bool(buf.music_ready),
            music_volume_pct=max(0, min(100, int(buf.music_volume_pct))),
            current_track_title=self._decode_cstr(bytes(buf.current_track_title)),
            current_track_artist=self._decode_cstr(bytes(buf.current_track_artist)),
            tracks=tracks,
            subtitles_enabled=bool(buf.subtitles_enabled),
            subtitle_active=bool(buf.subtitle_active),
            subtitle_seq=int(buf.subtitle_seq),
            subtitle_text=self._decode_cstr(bytes(buf.subtitle_text)),
            music_banner_seq=int(buf.music_banner_seq),
            music_banner_text=self._decode_cstr(bytes(buf.music_banner_text)),
            hack_active=bool(buf.hack_active),
            hack_seq=int(buf.hack_seq),
            hack_remaining_sec=float(buf.hack_remaining_sec),
            hack_cooldown_sec=float(buf.hack_cooldown_sec),
            hack_popup_text=self._decode_cstr(bytes(buf.hack_popup_text)),
            overclock_active=bool(buf.overclock_active),
            overclock_seq=int(buf.overclock_seq),
            overclock_remaining_sec=float(buf.overclock_remaining_sec),
            overclock_cooldown_sec=float(buf.overclock_cooldown_sec),
            overclock_popup_text=self._decode_cstr(bytes(buf.overclock_popup_text)),
            slipstream_active=int(buf.slipstream_active),
            slipstream_slingshot_seq=int(buf.slipstream_slingshot_seq),
            slipstream_charge=float(buf.slipstream_charge),
            slipstream_dist_m=float(buf.slipstream_dist_m),
            slipstream_target=self._decode_cstr(bytes(buf.slipstream_target)),
            ambush_active=bool(buf.ambush_active),
            ambush_seq=int(buf.ambush_seq),
            ambush_hit_seq=int(buf.ambush_hit_seq),
            ambush_remaining_sec=float(buf.ambush_remaining_sec),
            ambush_cooldown_sec=float(buf.ambush_cooldown_sec),
            ambush_popup_text=self._decode_cstr(bytes(buf.ambush_popup_text)),
        )

    def update_sidecar_status(self, connected: int, ai_speaking: bool, status_text: str = "") -> bool:
        if not self.connect():
            return False
        assert self._struct is not None
        self._struct.sidecar_connected = int(connected)
        self._struct.ai_speaking = 1 if ai_speaking else 0
        self._struct.sidecar_heartbeat_ms = int(self._kernel32.GetTickCount()) & 0xFFFFFFFF
        encoded = status_text.encode("ascii", errors="replace")[:63]
        self._struct.sidecar_status_text = encoded
        return True

    def _send_cmd(self, cmd_type: int, gps=(0.0, 0.0, 0.0), hud_msg: str = "", lang_target: int = 0) -> bool:
        if not self.connect():
            return False
        assert self._struct is not None
        self._struct.cmd_type = cmd_type
        self._struct.gps_target[0] = float(gps[0])
        self._struct.gps_target[1] = float(gps[1])
        self._struct.gps_target[2] = float(gps[2])
        encoded = hud_msg.encode("ascii", errors="replace")[:127]
        self._struct.hud_msg = encoded
        self._struct.lang_target = int(lang_target)
        self._struct.cmd_seq = (int(self._struct.cmd_seq) + 1) & 0xFFFFFFFF
        return True

    def send_set_gps(self, x: float, y: float, z: float, label: str = "") -> bool:
        return self._send_cmd(MW_CMD_SET_GPS, gps=(x, y, z), hud_msg=label[:63])

    def send_clear_gps(self) -> bool:
        return self._send_cmd(MW_CMD_CLEAR_GPS)

    def send_show_hud(self, message: str) -> bool:
        return self._send_cmd(MW_CMD_SHOW_HUD, hud_msg=message)

    def send_set_language(self, language_id: int) -> bool:
        return self._send_cmd(MW_CMD_SET_LANG, lang_target=language_id)

    def send_set_voice_volume(self, vol_pct: int) -> bool:
        if not self.connect():
            return False
        assert self._struct is not None
        clamped = max(0, min(200, int(vol_pct)))
        snapped = ((clamped + 5) // 10) * 10
        self._struct.voice_volume_pct = snapped
        return self._send_cmd(MW_CMD_SET_VOICE_VOL, lang_target=snapped)

    def send_set_subtitles(self, enabled: bool) -> bool:
        if not self.connect():
            return False
        assert self._struct is not None
        val = 1 if enabled else 0
        self._struct.subtitles_enabled = val
        return self._send_cmd(MW_CMD_SET_SUBTITLES, lang_target=val)

    def send_hack_vehicle(self, target_kind: int, target_name: str, duration_sec: float = 3.0) -> bool:
        return self._send_cmd(
            MW_CMD_HACK_VEHICLE,
            gps=(float(duration_sec), 0.0, 0.0),
            hud_msg=target_name[:63],
            lang_target=int(target_kind),
        )

    def send_overclock_nitro(self, nos_delta: float = 0.40, duration_sec: float = 2.5) -> bool:
        return self._send_cmd(
            MW_CMD_OVERCLOCK_NITRO,
            gps=(float(nos_delta), float(duration_sec), 0.0),
        )

    def send_call_friend_ram(self, target_kind: int, target_name: str, duration_sec: float = 10.0) -> bool:
        return self._send_cmd(
            MW_CMD_CALL_FRIEND_RAM,
            gps=(float(duration_sec), 0.0, 0.0),
            hud_msg=target_name[:63],
            lang_target=int(target_kind),
        )

    def update_subtitle(self, text: str, active: bool) -> bool:
        if not self.connect():
            return False
        assert self._struct is not None
        encoded = text.encode("ascii", errors="replace")[:383]
        self._struct.subtitle_text = encoded
        self._struct.subtitle_active = 1 if active else 0
        self._struct.subtitle_seq = (int(self._struct.subtitle_seq) + 1) & 0xFFFFFFFF
        return True

    def show_music_banner(self, text: str) -> bool:
        if not self.connect():
            return False
        assert self._struct is not None
        encoded = text.encode("ascii", errors="replace")[:95]
        self._struct.music_banner_text = encoded
        self._struct.music_banner_seq = (int(self._struct.music_banner_seq) + 1) & 0xFFFFFFFF
        return True

    def _send_music_cmd(self, cmd_type: int, track_hash: int = 0, vol_pct: int = 0) -> bool:
        if not self.connect():
            return False
        assert self._struct is not None
        self._struct.music_cmd_type = int(cmd_type)
        self._struct.music_cmd_hash = int(track_hash) & 0xFFFFFFFF
        self._struct.music_cmd_vol_pct = int(vol_pct)
        self._struct.music_cmd_seq = (int(self._struct.music_cmd_seq) + 1) & 0xFFFFFFFF
        return True

    def send_music_next(self) -> bool:
        return self._send_music_cmd(MW_MUSIC_CMD_NEXT)

    def send_music_play_hash(self, track_hash: int) -> bool:
        return self._send_music_cmd(MW_MUSIC_CMD_PLAY_HASH, track_hash=track_hash)

    def send_music_set_volume(self, vol_pct: int) -> bool:
        clamped = max(0, min(100, int(vol_pct)))
        return self._send_music_cmd(MW_MUSIC_CMD_SET_VOL, vol_pct=clamped)

    def send_music_mute(self) -> bool:
        return self._send_music_cmd(MW_MUSIC_CMD_MUTE)

    def send_music_unmute(self) -> bool:
        return self._send_music_cmd(MW_MUSIC_CMD_UNMUTE)
