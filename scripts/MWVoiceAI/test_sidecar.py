import ctypes
import mmap
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from shm_client import (
    EXPECTED_SHM_SIZE,
    MW_CMD_CALL_FRIEND_RAM,
    MW_CMD_HACK_VEHICLE,
    MW_CMD_OVERCLOCK_NITRO,
    MW_CMD_SET_SUBTITLES,
    MW_CMD_SET_VOICE_VOL,
    MW_LANG_ENGLISH,
    MW_LANG_INDONESIA,
    MW_MUSIC_CMD_MUTE,
    MW_MUSIC_CMD_NEXT,
    MW_MUSIC_CMD_PLAY_HASH,
    MW_NOS_RECHARGING,
    MW_VOICE_MAGIC,
    MW_VOICE_VERSION,
    MWCopEntry,
    MWRacerEntry,
    MWTrackEntry,
    MWVoiceSharedMemory,
    RacerSnap,
    SHMClient,
    TelemetrySnapshot,
    TrackSnap,
    CopSnap,
    RoadblockSnap,
)
from audio_io import (
    RadioAudioIO,
    synthesize_ambush_hit_sfx,
    synthesize_hack_sfx,
    synthesize_overclock_sfx,
    synthesize_phone_call_sfx,
    synthesize_radio_squelch,
    synthesize_radio_squelch_tail,
    synthesize_slipstream_sfx,
)
from music_player import YouTubeMusicPlayer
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
from gemini_sidecar import (
    GeminiVoiceSidecar,
    build_live_config,
    build_system_instruction,
    build_tools,
    resolve_client_options,
    sanitize_subtitle,
)


def make_sample_snapshot(lang=MW_LANG_INDONESIA) -> TelemetrySnapshot:
    return TelemetrySnapshot(
        telemetry_seq=10,
        game_pid=1234,
        last_tick_ms=5000,
        voice_enabled=True,
        language_id=lang,
        ptt_key_vk=0x42,
        ptt_held=False,
        game_focused=True,
        in_game=True,
        is_paused=False,
        cop_speech_playing=False,
        pos=(-1900.0, 18.0, 500.0),
        fwd=(0.0, 0.0, 1.0),
        speed_kmh=215.4,
        gear=5,
        has_nos=True,
        nos_capacity=0.45,
        nos_active=False,
        nos_state=MW_NOS_RECHARGING,
        nos_recharge_rate=0.055,
        nos_eta_full_sec=10.0,
        bounty=125000,
        cash=48500,
        district_name="",
        in_race=True,
        player_rank=2,
        racers=[
            RacerSnap(
                rank=1, is_player=False, pos=(-1900.0, 18.0, 585.0),
                speed_kmh=205.0, dist_3d=85.0, signed_ahead_m=85.0, name="Razor",
                car_model="bmwm3gtre46", rim_name="BBS RK",
                upgrades={"tires": 4, "brakes": 3, "chassis": 3, "transmission": 3, "engine": 4, "induction": 3, "nos": 3},
                junkman_mask=0x01, tire_damage=(0, 0, 2, 0), blown_tires=1,
            ),
            RacerSnap(
                rank=2, is_player=True, pos=(-1900.0, 18.0, 500.0),
                speed_kmh=215.4, dist_3d=0.0, signed_ahead_m=0.0, name="Player",
                car_model="gallardo", rim_name="OZ Superleggera",
                upgrades={"tires": 3, "brakes": 2, "chassis": 2, "transmission": 3, "engine": 3, "induction": 3, "nos": 3},
                junkman_mask=0, tire_damage=(0, 0, 0, 0), blown_tires=0,
            ),
            RacerSnap(
                rank=3, is_player=False, pos=(-1900.0, 18.0, 440.0),
                speed_kmh=210.0, dist_3d=60.0, signed_ahead_m=-60.0, name="Bull",
                car_model="slr", rim_name="Stock",
                upgrades={"tires": 3, "brakes": 3, "chassis": 3, "transmission": 3, "engine": 3, "induction": 3, "nos": 3},
                junkman_mask=0, tire_damage=(0, 0, 0, 0), blown_tires=0,
            ),
        ],
        in_pursuit=True,
        heat_level=3.4,
        is_evading=False,
        cooldown_progress=0.0,
        busted_progress=0.0,
        cop_count=2,
        heli_present=False,
        cops=[
            CopSnap(pos=(-1905.0, 18.0, 465.0), dist_m=35.4, is_heli=False),
            CopSnap(pos=(-1880.0, 18.0, 430.0), dist_m=72.8, is_heli=False),
        ],
        roadblocks=[
            RoadblockSnap(pos=(-1900.0, 18.0, 720.0), dir=(1.0, 0.0, 0.0), dist_m=220.0),
        ],
        player_car_model="gallardo",
        player_rim_name="OZ Superleggera",
        player_upgrades={"tires": 3, "brakes": 2, "chassis": 2, "transmission": 3, "engine": 3, "induction": 3, "nos": 3},
        player_junkman_mask=0,
        player_tire_damage=(0, 0, 0, 0),
        player_blown_tires=0,
        music_ready=True,
        music_volume_pct=80,
        current_track_title="Decadence",
        current_track_artist="Disturbed",
        tracks=[
            TrackSnap(hash=0x11111111, title="Decadence", artist="Disturbed"),
            TrackSnap(hash=0x22222222, title="Nine Thou", artist="Styles of Beyond"),
            TrackSnap(hash=0x33333333, title="Blinded in Chains", artist="Avenged Sevenfold"),
        ],
    )


class TestSidecar(unittest.TestCase):
    def test_shm_abi_sizes(self):
        self.assertEqual(EXPECTED_SHM_SIZE, 5964)
        self.assertEqual(ctypes.sizeof(MWVoiceSharedMemory), 5964)
        self.assertEqual(ctypes.sizeof(MWRacerEntry), 144)
        self.assertEqual(ctypes.sizeof(MWTrackEntry), 84)
        self.assertEqual(ctypes.sizeof(MWCopEntry), 20)

    def test_shm_roundtrip_and_commands(self):
        shm_name = "Local\\NFSMW_Test_SHM_Unit"
        mm = mmap.mmap(-1, EXPECTED_SHM_SIZE, tagname=shm_name)
        try:
            addr = ctypes.addressof(ctypes.c_char.from_buffer(mm))
            raw = MWVoiceSharedMemory.from_address(addr)
            raw.magic = MW_VOICE_MAGIC
            raw.version = MW_VOICE_VERSION
            raw.in_game = 1
            raw.in_race = 1
            raw.player_rank = 2
            raw.racer_count = 3
            raw.racers[0].rank = 1
            raw.racers[0].is_player = 0
            raw.racers[0].name = b"Razor"
            raw.racers[0].car_model = b"bmwm3gtre46"
            raw.racers[0].dist_3d = 85.0
            raw.racers[0].signed_ahead_m = 85.0
            raw.racers[1].rank = 2
            raw.racers[1].is_player = 1
            raw.racers[1].name = b"Player"
            raw.racers[2].rank = 3
            raw.racers[2].is_player = 0
            raw.racers[2].name = b"Bull"
            raw.racers[2].car_model = b"slr"
            raw.racers[2].dist_3d = 60.0
            raw.racers[2].signed_ahead_m = -60.0
            raw.telemetry_seq = 2
            raw.voice_enabled = 1
            raw.language_id = MW_LANG_INDONESIA
            raw.speed_kmh = 188.5
            raw.nos_capacity = 0.72
            raw.cash = 67890
            raw.gps_active = 1
            raw.gps_label = b"Water Tower"
            raw.voice_volume_pct = 180
            raw.voice_model_idx = 1
            raw.voice_model_name = b"Orus"
            raw.preview_seq = 3

            cli = SHMClient(name=shm_name)
            snap = cli.read_snapshot()
            self.assertIsNotNone(snap)
            self.assertEqual(snap.language_id, MW_LANG_INDONESIA)
            self.assertAlmostEqual(snap.speed_kmh, 188.5, places=1)
            self.assertAlmostEqual(snap.nos_capacity, 0.72, places=2)
            self.assertEqual(snap.cash, 67890)
            self.assertTrue(snap.gps_active)
            self.assertEqual(snap.gps_label, "Water Tower")
            self.assertEqual(snap.voice_volume_pct, 180)
            self.assertEqual(snap.voice_model_idx, 1)
            self.assertEqual(snap.voice_model_name, "Orus")
            self.assertEqual(snap.preview_seq, 3)

            self.assertTrue(cli.update_sidecar_status(2, True, "READY"))
            snap2 = cli.read_snapshot()
            self.assertEqual(snap2.sidecar_connected, 2)
            self.assertTrue(snap2.ai_speaking)
            self.assertEqual(snap2.sidecar_status_text, "READY")
            self.assertGreater(raw.sidecar_heartbeat_ms, 0)

            self.assertTrue(cli.send_set_gps(-1920.0, 18.0, 620.0, label="Water Tower"))
            self.assertEqual(raw.cmd_seq, 1)
            self.assertEqual(raw.cmd_type, 1)
            self.assertAlmostEqual(raw.gps_target[0], -1920.0, places=1)
            self.assertEqual(raw.hud_msg, b"Water Tower")
            self.assertTrue(cli.send_show_hud("AI RADIO TEST"))
            self.assertEqual(raw.cmd_seq, 2)
            self.assertEqual(raw.hud_msg, b"AI RADIO TEST")

            # Music commands & Track catalog roundtrip
            raw.music_ready = 1
            raw.music_volume_pct = 85
            raw.current_track_title = b"Decadence"
            raw.current_track_artist = b"Disturbed"
            raw.track_count = 1
            raw.tracks[0].hash = 0xAABBCCDD
            raw.tracks[0].title = b"Decadence"
            raw.tracks[0].artist = b"Disturbed"
            raw.player_car_model = b"bmwm3gtre46"
            raw.player_rim_name = b"BBS RK"
            raw.player_upg[0] = 4
            raw.player_blown_tires = 1

            snap3 = cli.read_snapshot()
            self.assertTrue(snap3.music_ready)
            self.assertEqual(snap3.current_track_title, "Decadence")
            self.assertEqual(snap3.tracks[0].hash, 0xAABBCCDD)
            self.assertEqual(snap3.player_car_model, "bmwm3gtre46")
            self.assertEqual(snap3.player_upgrades["tires"], 4)
            self.assertEqual(snap3.player_blown_tires, 1)

            self.assertTrue(cli.send_music_next())
            self.assertEqual(raw.music_cmd_seq, 1)
            self.assertEqual(raw.music_cmd_type, MW_MUSIC_CMD_NEXT)
            self.assertTrue(cli.send_music_play_hash(0xAABBCCDD))
            self.assertEqual(raw.music_cmd_seq, 2)
            self.assertEqual(raw.music_cmd_type, MW_MUSIC_CMD_PLAY_HASH)
            self.assertEqual(raw.music_cmd_hash, 0xAABBCCDD)
            self.assertTrue(cli.send_music_mute())
            self.assertEqual(raw.music_cmd_type, MW_MUSIC_CMD_MUTE)

            # Subtitle & Voice Volume commands roundtrip
            raw.subtitles_enabled = 1
            self.assertTrue(cli.update_subtitle("Siap, jarak Razor 85 meter.", active=True))
            self.assertTrue(cli.show_music_banner("Linkin Park - In The End"))
            snap4 = cli.read_snapshot()
            self.assertTrue(snap4.subtitles_enabled)
            self.assertTrue(snap4.subtitle_active)
            self.assertEqual(snap4.subtitle_seq, 1)
            self.assertEqual(snap4.subtitle_text, "Siap, jarak Razor 85 meter.")
            self.assertEqual(snap4.music_banner_text, "Linkin Park - In The End")
            self.assertEqual(snap4.music_banner_seq, 1)

            self.assertTrue(cli.send_set_voice_volume(94))
            self.assertEqual(raw.voice_volume_pct, 90)
            self.assertEqual(raw.cmd_type, MW_CMD_SET_VOICE_VOL)
            self.assertEqual(raw.lang_target, 90)

            self.assertTrue(cli.send_set_subtitles(False))
            self.assertEqual(raw.subtitles_enabled, 0)
            self.assertEqual(raw.cmd_type, MW_CMD_SET_SUBTITLES)
            self.assertEqual(raw.lang_target, 0)
            cli.close()
        finally:
            mm.close()

    def test_race_analysis(self):
        res = analyze_race(make_sample_snapshot())
        self.assertEqual(res["player_rank"], 2)
        self.assertEqual(res["leader_p1"]["name"], "Razor")
        self.assertEqual(res["leader_p1"]["rank"], 1)
        self.assertEqual(len(res["standings"]), 3)
        self.assertEqual(res["rival_ahead"]["name"], "Razor")
        self.assertEqual(res["rival_ahead"]["distance_m"], 85.0)
        self.assertGreater(res["rival_ahead"]["player_closing_kmh"], 0.0)
        self.assertEqual(res["rival_behind"]["name"], "Bull")
        self.assertEqual(res["rival_behind"]["distance_m"], 60.0)

    def test_audio_queue_preserved_on_ptt_release(self):
        aio = RadioAudioIO(radio_filter=False)
        aio.set_capturing(True)
        aio._on_mic_audio(b"\x01\x02" * 512, 512, None, None)
        aio.set_capturing(False, clear_queue=False)
        self.assertIsNotNone(aio.pop_mic_chunk())
        aio.set_capturing(True)
        aio._on_mic_audio(b"\x03\x04" * 512, 512, None, None)
        aio.clear_input()
        self.assertIsNone(aio.pop_mic_chunk())

    def test_nitro_analysis(self):
        res = analyze_nitro(make_sample_snapshot())
        self.assertTrue(res["has_nos"])
        self.assertEqual(res["nos_percent"], 45.0)
        self.assertEqual(res["nos_state"], "recharging")
        self.assertEqual(res["estimated_seconds_to_full"], 10.0)

    def test_pursuit_escape_analysis(self):
        res = analyze_pursuit_and_escape(make_sample_snapshot())
        self.assertTrue(res["in_pursuit"])
        self.assertEqual(res["current_district"], "Rosewood")
        self.assertEqual(res["tactical_mode"], "pursuit_breaker")
        self.assertEqual(res["closest_cop"]["distance_m"], 35.4)
        self.assertTrue(res["roadblocks"][0]["in_front_cone"])
        self.assertGreaterEqual(len(res["recommended_spots"]), 1)
        self.assertIn("pos", res["dynamic_safe_vector"])
        self.assertIn("best_gps_target", res)
        self.assertIn("turn_id", res["best_gps_target"])

    def test_finances_and_escape_best_target(self):
        fin = analyze_player_finances(make_sample_snapshot())
        self.assertEqual(fin["cash"], 48500)
        self.assertEqual(fin["cash_formatted"], "$48,500")
        self.assertEqual(fin["bounty"], 125000)
        self.assertEqual(fin["bounty_formatted"], "125,000")

    def test_bilingual_configs(self):
        en_instr = build_system_instruction(MW_LANG_ENGLISH)
        id_instr = build_system_instruction(MW_LANG_INDONESIA)
        self.assertIn("English", en_instr)
        self.assertIn("Bahasa Indonesia", id_instr)
        cfg_en = build_live_config(MW_LANG_ENGLISH, "Charon", "Charon")
        cfg_id = build_live_config(MW_LANG_INDONESIA, "Charon", "Charon")
        self.assertEqual(cfg_en.speech_config.voice_config.prebuilt_voice_config.voice_name, "Charon")
        self.assertEqual(cfg_id.speech_config.voice_config.prebuilt_voice_config.voice_name, "Charon")
        self.assertTrue(cfg_en.realtime_input_config.automatic_activity_detection.disabled)
        self.assertTrue(cfg_id.realtime_input_config.automatic_activity_detection.disabled)

    def test_resolve_client_options(self):
        fake_env = {
            "GEMINI_API_KEY": "sk-local-proxy-token",
            "GOOGLE_GEMINI_BASE_URL": "http://localhost:20128",
        }
        # 1. INI AIza key overrides env sk-... and forces official Google endpoint over localhost env
        k1, b1, src1 = resolve_client_options({"api_key": "AIzaTestKey123", "base_url": ""}, fake_env)
        self.assertEqual(k1, "AIzaTestKey123")
        self.assertEqual(b1, "https://generativelanguage.googleapis.com")
        self.assertEqual(src1, "MWVoiceAI.ini")

        # 1b. INI AQ. key also overrides env sk-... and forces official Google endpoint over localhost env
        k1b, b1b, src1b = resolve_client_options({"api_key": "AQ.TestKey456", "base_url": ""}, fake_env)
        self.assertEqual(k1b, "AQ.TestKey456")
        self.assertEqual(b1b, "https://generativelanguage.googleapis.com")
        self.assertEqual(src1b, "MWVoiceAI.ini")

        # 2. Explicit INI BaseUrl wins over everything
        k2, b2, src2 = resolve_client_options({"api_key": "sk-custom", "base_url": "http://127.0.0.1:9999"}, fake_env)
        self.assertEqual(k2, "sk-custom")
        self.assertEqual(b2, "http://127.0.0.1:9999")
        self.assertEqual(src2, "MWVoiceAI.ini")

        # 3. Without INI overrides, inherits env key cleanly
        k3, b3, src3 = resolve_client_options({"api_key": "", "base_url": ""}, fake_env)
        self.assertEqual(k3, "sk-local-proxy-token")
        self.assertIsNone(b3)
        self.assertEqual(src3, "GEMINI_API_KEY")

    def test_audio_volume_and_radio_eq_loudness(self):
        import math
        import numpy as np

        sr = 24000
        t = np.arange(2400, dtype=np.float32) / sr
        sine_250hz = (np.sin(2.0 * math.pi * 250.0 * t) * 8000.0).astype("<i2").tobytes()
        in_rms = float(np.sqrt(np.mean(np.frombuffer(sine_250hz, dtype="<i2").astype(np.float32) ** 2)))

        aio = RadioAudioIO(radio_filter=True, volume=1.0)
        out_1x = aio._process_playback_pcm(sine_250hz, apply_volume=True)
        rms_1x = float(np.sqrt(np.mean(np.frombuffer(out_1x, dtype="<i2").astype(np.float32) ** 2)))
        self.assertGreaterEqual(rms_1x / in_rms, 0.75)

        aio.set_volume(0.5)
        out_low = aio._process_playback_pcm(sine_250hz, apply_volume=True)
        rms_low = float(np.sqrt(np.mean(np.frombuffer(out_low, dtype="<i2").astype(np.float32) ** 2)))

        aio.set_volume(1.8)
        out_high = aio._process_playback_pcm(sine_250hz, apply_volume=True)
        rms_high = float(np.sqrt(np.mean(np.frombuffer(out_high, dtype="<i2").astype(np.float32) ** 2)))
        self.assertGreater(rms_high, rms_low * 2.0)

        aio.set_volume(0.0)
        out_mute = aio._process_playback_pcm(sine_250hz, apply_volume=True)
        self.assertEqual(out_mute, b"\x00" * len(sine_250hz))

    def test_vehicles_and_tires_analysis(self):
        snap = make_sample_snapshot()
        res = analyze_vehicles_and_tires(snap, target_name="Razor")
        self.assertEqual(res["status"], "ok")
        self.assertEqual(res["player_vehicle"]["car_model"], "Lamborghini Gallardo")
        self.assertEqual(res["player_vehicle"]["tire_tier"], "Super Pro")
        self.assertEqual(res["player_vehicle"]["rim_name"], "OZ Superleggera")
        self.assertIsNotNone(res["matched_vehicle"])
        self.assertEqual(res["matched_vehicle"]["car_model"], "BMW M3 GTR")
        self.assertEqual(res["matched_vehicle"]["tire_tier"], "Ultimate + Junkman")
        self.assertEqual(res["matched_vehicle"]["blown_tires"], 1)
        self.assertEqual(res["matched_vehicle"]["wheel_conditions"]["Rear-Left"], "Blown")

    def test_music_matching_and_tools_declared(self):
        snap = make_sample_snapshot()
        t1 = match_music_track(snap.tracks, "blinded")
        self.assertIsNotNone(t1)
        self.assertEqual(t1.title, "Blinded in Chains")
        t2 = match_music_track(snap.tracks, "Styles of Beyond")
        self.assertIsNotNone(t2)
        self.assertEqual(t2.title, "Nine Thou")
        self.assertIsNone(match_music_track(snap.tracks, "Nonexistent Song"))

        tool_names = [d.name for d in build_tools()[0].function_declarations]
        self.assertIn("inspect_vehicles_and_tires", tool_names)
        self.assertIn("control_music", tool_names)
        self.assertIn("configure_ai_radio", tool_names)

        # Verify all 16 voices configured in C++ config.h match AudioOptions combined table bounds
        cfg_path = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "src", "MWVoiceBridge", "config.h"))
        with open(cfg_path, "r", encoding="utf-8") as f:
            cfg_src = f.read()
        self.assertIn("kVoiceModelCount = 16", cfg_src)
        for v in ("Sadaltager", "Iapetus", "Rasalgethi", "Algenib", "Schedar", "Gacrux", "Sulafat", "Leda"):
            self.assertIn(f'"{v}"', cfg_src)

    def test_youtube_player_controls_and_subtitles(self):
        yt = YouTubeMusicPlayer(volume_pct=65, open_stream=False)
        self.assertEqual(yt.now_playing()["volume_pct"], 65)
        yt.set_ducked(True)
        self.assertAlmostEqual(yt._target_duck_gain, 0.22, places=2)
        yt.set_ducked(False)
        self.assertAlmostEqual(yt._target_duck_gain, 1.0, places=2)
        yt.adjust_volume(-25)
        self.assertEqual(yt.now_playing()["volume_pct"], 40)
        yt.mute()
        self.assertEqual(yt.now_playing()["volume_pct"], 0)
        yt.unmute()
        self.assertEqual(yt.now_playing()["volume_pct"], 40)
        yt.pause()
        self.assertTrue(yt.now_playing()["paused"])
        yt.resume()
        self.assertFalse(yt.now_playing()["paused"])
        yt.close()

        self.assertEqual(
            sanitize_subtitle("  “Siap,”   jarak\u2014Razor 85m…  "),
            '"Siap," jarak-Razor 85m...',
        )

    def test_radio_squelch_cue(self):
        import numpy as np

        pcm = synthesize_radio_squelch()
        self.assertEqual(len(pcm), int(24000 * 0.190) * 2)
        samples = np.frombuffer(pcm, dtype="<i2").astype(np.float32)
        burst_samples = samples[:3840]
        gap_samples = samples[3840:]
        rms = float(np.sqrt(np.mean(burst_samples * burst_samples)))
        self.assertGreaterEqual(rms, 1200.0)
        self.assertLessEqual(rms, 4800.0)
        self.assertEqual(int(np.max(np.abs(gap_samples))), 0)

        tail_pcm = synthesize_radio_squelch_tail()
        self.assertEqual(len(tail_pcm), int(24000 * 0.075) * 2)
        tail_samples = np.frombuffer(tail_pcm, dtype="<i2").astype(np.float32)
        self.assertGreaterEqual(float(np.sqrt(np.mean(tail_samples[:1300] ** 2))), 600.0)

        io_on = RadioAudioIO(radio_filter=True, volume=1.0)
        io_on.play_radio_squelch()
        self.assertTrue(io_on.is_playing())
        self.assertGreater(len(io_on._out_buf), 0)
        io_on.clear_playback()
        io_on.play_radio_squelch_end()
        self.assertTrue(io_on.is_playing())

        io_muted = RadioAudioIO(radio_filter=True, volume=0.0)
        io_muted.play_radio_squelch()
        io_muted.play_radio_squelch_end()
        self.assertFalse(io_muted.is_playing())

        io_nofilter = RadioAudioIO(radio_filter=False, volume=1.0)
        io_nofilter.play_radio_squelch()
        io_nofilter.play_radio_squelch_end()
        self.assertFalse(io_nofilter.is_playing())

    def test_vehicle_hack_targeting_and_cooldown(self):
        import mmap
        import numpy as np

        snap = make_sample_snapshot()

        # 1. Target resolution checks (name, rank, direction, police)
        r_name = resolve_hack_target(snap, "Razor")
        self.assertTrue(r_name["ok"])
        self.assertEqual(r_name["target_kind"], 0)
        self.assertEqual(r_name["target_name"], "Razor")

        r_p1 = resolve_hack_target(snap, "P1")
        self.assertTrue(r_p1["ok"])
        self.assertEqual(r_p1["target_kind"], 1)
        self.assertEqual(r_p1["target_name"], "Razor")

        r_behind = resolve_hack_target(snap, "kendaraan belakang")
        self.assertTrue(r_behind["ok"])
        self.assertEqual(r_behind["target_name"], "Bull")

        r_cop = resolve_hack_target(snap, "polisi terdekat")
        self.assertTrue(r_cop["ok"])
        self.assertTrue(r_cop["is_cop"])
        self.assertEqual(r_cop["target_kind"], -2)

        # 2. EMP SFX synthesis
        emp_pcm = synthesize_hack_sfx()
        self.assertEqual(len(emp_pcm), int(24000 * 0.190) * 2)
        self.assertGreater(int(np.max(np.abs(np.frombuffer(emp_pcm, dtype="<i2")))), 100)

        # 3. Sidecar tool declaration + 10s cooldown + SHM round-trip
        tool_names = [d.name for d in build_tools()[0].function_declarations]
        self.assertIn("hack_enemy_vehicle", tool_names)

        shm_name = "Local\\NFSMW_Test_Hack_Unit"
        mm = mmap.mmap(-1, EXPECTED_SHM_SIZE, tagname=shm_name)
        try:
            addr = ctypes.addressof(ctypes.c_char.from_buffer(mm))
            raw = MWVoiceSharedMemory.from_address(addr)
            raw.magic = MW_VOICE_MAGIC
            raw.version = MW_VOICE_VERSION
            raw.in_game = 1
            raw.in_race = 1
            raw.player_rank = 2
            raw.racer_count = 3
            raw.racers[0].rank = 1
            raw.racers[0].is_player = 0
            raw.racers[0].name = b"Razor"
            raw.racers[0].car_model = b"bmwm3gtre46"
            raw.racers[0].dist_3d = 85.0
            raw.racers[0].signed_ahead_m = 85.0
            raw.racers[1].rank = 2
            raw.racers[1].is_player = 1
            raw.racers[1].name = b"Player"
            raw.racers[2].rank = 3
            raw.racers[2].is_player = 0
            raw.racers[2].name = b"Bull"
            raw.racers[2].car_model = b"slr"
            raw.racers[2].dist_3d = 60.0
            raw.racers[2].signed_ahead_m = -60.0

            sc = object.__new__(GeminiVoiceSidecar)
            sc.shm = SHMClient(name=shm_name)
            sc.audio = RadioAudioIO(radio_filter=True, volume=1.0)
            sc._last_snap = snap
            sc._hack_cooldown_until = 0.0
            sc._overclock_cooldown_until = 0.0
            sc._current_lang = MW_LANG_INDONESIA
            sc._subtitles_enabled = True
            sc._subtitle_parts = []

            # First execution succeeds and sends MW_CMD_HACK_VEHICLE
            res1 = sc._execute_tool("hack_enemy_vehicle", {"target": "Razor"})
            self.assertTrue(res1["ok"])
            self.assertEqual(res1["target_name"], "Razor")
            self.assertEqual(res1["duration_sec"], 3)
            self.assertEqual(res1["cooldown_sec"], 20)
            self.assertIn("RAZOR", res1["popup_text"])
            self.assertEqual(raw.cmd_type, MW_CMD_HACK_VEHICLE)
            self.assertEqual(raw.hud_msg, b"Razor")
            self.assertAlmostEqual(raw.gps_target[0], 3.0, places=1)
            self.assertTrue(sc.audio.is_playing())

            # Immediate second attempt is blocked by 20s cooldown
            res2 = sc._execute_tool("hack_enemy_vehicle", {"target": "Bull"})
            self.assertFalse(res2["ok"])
            self.assertTrue(res2.get("on_cooldown"))
            self.assertGreater(res2.get("cooldown_remaining_sec", 0.0), 18.0)

            # Once cooldown expires, hack succeeds again
            sc._hack_cooldown_until = 0.0
            res3 = sc._execute_tool("hack_enemy_vehicle", {"target": "Bull"})
            self.assertTrue(res3["ok"])
            self.assertEqual(res3["target_name"], "Bull")
            self.assertEqual(raw.hud_msg, b"Bull")

            sc.shm.close()
        finally:
            mm.close()

    def test_overclock_nitro_and_slipstream(self):
        import numpy as np

        tool_names = [d.name for d in build_tools()[0].function_declarations]
        self.assertIn("overclock_nitro", tool_names)

        # SFX verification
        oc_pcm = synthesize_overclock_sfx()
        self.assertEqual(len(oc_pcm), int(24000 * 0.240) * 2)
        self.assertGreater(int(np.max(np.abs(np.frombuffer(oc_pcm, dtype="<i2")))), 100)

        slip_pcm = synthesize_slipstream_sfx()
        self.assertEqual(len(slip_pcm), int(24000 * 0.180) * 2)
        self.assertGreater(int(np.max(np.abs(np.frombuffer(slip_pcm, dtype="<i2")))), 100)

        # Slipstream telemetry in analyze_race
        snap = make_sample_snapshot()
        snap.slipstream_active = 1
        snap.slipstream_charge = 0.72
        snap.slipstream_dist_m = 18.4
        snap.slipstream_target = "Razor"
        race_info = analyze_race(snap)
        self.assertTrue(race_info["slipstream"]["active"])
        self.assertEqual(race_info["slipstream"]["mode"], "drafting")
        self.assertEqual(race_info["slipstream"]["target"], "Razor")
        self.assertEqual(race_info["slipstream"]["charge_pct"], 72)

        shm_name = "Local\\NFSMW_Test_Overclock_Unit"
        mm = mmap.mmap(-1, EXPECTED_SHM_SIZE, tagname=shm_name)
        try:
            addr = ctypes.addressof(ctypes.c_char.from_buffer(mm))
            raw = MWVoiceSharedMemory.from_address(addr)
            raw.magic = MW_VOICE_MAGIC
            raw.version = MW_VOICE_VERSION
            raw.in_game = 1
            raw.has_nos = 1
            raw.speed_kmh = 40.0

            sc = object.__new__(GeminiVoiceSidecar)
            sc.shm = SHMClient(name=shm_name)
            sc.audio = RadioAudioIO(radio_filter=True, volume=1.0)
            sc._last_snap = None
            sc._hack_cooldown_until = 0.0
            sc._overclock_cooldown_until = 0.0
            sc._current_lang = MW_LANG_INDONESIA
            sc._subtitles_enabled = True
            sc._subtitle_parts = []

            # Speed < 60 km/h should be rejected for balance
            too_slow = sc._execute_tool("overclock_nitro", {})
            self.assertFalse(too_slow["ok"])
            self.assertIn("60", too_slow["error"])

            # Valid speed + NOS triggers +40% NOS & 2.5s turbo boost with 30s cooldown
            raw.speed_kmh = 165.0
            ok_res = sc._execute_tool("overclock_nitro", {})
            self.assertTrue(ok_res["ok"])
            self.assertEqual(ok_res["nos_added_pct"], 40)
            self.assertAlmostEqual(ok_res["duration_sec"], 2.5, places=1)
            self.assertEqual(ok_res["cooldown_sec"], 30)
            self.assertEqual(raw.cmd_type, MW_CMD_OVERCLOCK_NITRO)
            self.assertAlmostEqual(raw.gps_target[0], 0.40, places=2)
            self.assertAlmostEqual(raw.gps_target[1], 2.5, places=1)
            self.assertTrue(sc.audio.is_playing())

            # Immediate retry blocked by 30s cooldown
            cd_res = sc._execute_tool("overclock_nitro", {})
            self.assertFalse(cd_res["ok"])
            self.assertTrue(cd_res.get("on_cooldown"))
            self.assertGreater(cd_res.get("cooldown_remaining_sec", 0.0), 28.0)

            sc.shm.close()
        finally:
            mm.close()

    def test_proactive_copilot_alerts(self):
        mon = ProactiveAlertMonitor(global_cooldown_sec=8.0)

        # Clean baseline frame (player P1, no roadblocks < 200m ahead, intact tires, no heli)
        base = make_sample_snapshot()
        base.player_rank = 1
        base.racers[0].rank = 2
        base.racers[1].rank = 1
        base.roadblocks = [
            RoadblockSnap(pos=(-1900.0, 18.0, 410.0), dir=(1.0, 0.0, 0.0), dist_m=90.0),  # behind player
        ]
        # First call sets baseline silently without false alert
        self.assertIsNone(mon.check(base, 100.0, MW_LANG_INDONESIA))
        # Roadblock behind player should NOT trigger
        self.assertIsNone(mon.check(base, 101.0, MW_LANG_INDONESIA))

        # Roadblock < 200m ahead triggers roadblock_ahead
        s_rb = make_sample_snapshot()
        s_rb.player_rank = 1
        s_rb.racers[0].rank = 2
        s_rb.racers[1].rank = 1
        s_rb.roadblocks = [
            RoadblockSnap(pos=(-1900.0, 18.0, 645.0), dir=(1.0, 0.0, 0.0), dist_m=145.0),
        ]
        a_rb = mon.check(s_rb, 102.0, MW_LANG_INDONESIA)
        self.assertIsNotNone(a_rb)
        self.assertEqual(a_rb["event"], "roadblock_ahead")
        self.assertIn("145M", a_rb["hud_banner"])

        # Immediate repeat suppressed by cooldown
        self.assertIsNone(mon.check(s_rb, 104.0, MW_LANG_INDONESIA))

        # Blown tire triggers priority alert after 3s global spacing
        s_tire = make_sample_snapshot()
        s_tire.player_rank = 1
        s_tire.racers[0].rank = 2
        s_tire.racers[1].rank = 1
        s_tire.player_tire_damage = (0, 2, 0, 0)
        s_tire.player_blown_tires = 1
        a_tire = mon.check(s_tire, 106.0, MW_LANG_INDONESIA)
        self.assertIsNotNone(a_tire)
        self.assertEqual(a_tire["event"], "tire_damaged")
        self.assertIn("FRONT-RIGHT", a_tire["hud_banner"])

        # Paused game suppresses alerts
        s_paused = make_sample_snapshot()
        s_paused.is_paused = True
        s_paused.heli_present = True
        self.assertIsNone(mon.check(s_paused, 120.0, MW_LANG_INDONESIA))

        # Helicopter arrival during pursuit fires heli_arrived
        s_heli = make_sample_snapshot()
        s_heli.player_rank = 1
        s_heli.racers[0].rank = 2
        s_heli.racers[1].rank = 1
        s_heli.player_tire_damage = (0, 2, 0, 0)
        s_heli.player_blown_tires = 1
        s_heli.heli_present = True
        a_heli = mon.check(s_heli, 120.0, MW_LANG_INDONESIA)
        self.assertIsNotNone(a_heli)
        self.assertEqual(a_heli["event"], "heli_arrived")

        # Rival overtakes player from P1 -> P2 triggers rival_overtake_p1_p2 naming Razor
        s_ot = make_sample_snapshot()
        s_ot.player_rank = 2
        s_ot.racers[0].rank = 1  # Razor took P1
        s_ot.racers[1].rank = 2  # Player dropped to P2
        s_ot.player_tire_damage = (0, 2, 0, 0)
        s_ot.player_blown_tires = 1
        s_ot.heli_present = True
        a_ot = mon.check(s_ot, 130.0, MW_LANG_INDONESIA)
        self.assertIsNotNone(a_ot)
        self.assertEqual(a_ot["event"], "rival_overtake_p1_p2")
        self.assertEqual(a_ot["rival_name"], "Razor")
        self.assertIn("RAZOR", a_ot["hud_banner"])

    def test_call_friend_ram_ambush_and_cooldown(self):
        import numpy as np

        tool_names = [d.name for d in build_tools()[0].function_declarations]
        self.assertIn("call_friend_ram", tool_names)

        phone_pcm = synthesize_phone_call_sfx()
        self.assertEqual(len(phone_pcm), int(24000 * 0.340) * 2)
        self.assertGreater(int(np.max(np.abs(np.frombuffer(phone_pcm, dtype="<i2")))), 100)

        hit_pcm = synthesize_ambush_hit_sfx()
        self.assertEqual(len(hit_pcm), int(24000 * 0.210) * 2)
        self.assertGreater(int(np.max(np.abs(np.frombuffer(hit_pcm, dtype="<i2")))), 100)

        shm_name = "Local\\NFSMW_Test_Ambush_Unit"
        mm = mmap.mmap(-1, EXPECTED_SHM_SIZE, tagname=shm_name)
        try:
            addr = ctypes.addressof(ctypes.c_char.from_buffer(mm))
            raw = MWVoiceSharedMemory.from_address(addr)
            raw.magic = MW_VOICE_MAGIC
            raw.version = MW_VOICE_VERSION
            raw.in_game = 1
            raw.in_race = 1
            raw.player_rank = 2
            raw.racer_count = 3
            raw.racers[0].rank = 1
            raw.racers[0].is_player = 0
            raw.racers[0].name = b"Razor"
            raw.racers[0].car_model = b"bmwm3gtre46"
            raw.racers[0].dist_3d = 85.0
            raw.racers[0].signed_ahead_m = 85.0
            raw.racers[1].rank = 2
            raw.racers[1].is_player = 1
            raw.racers[1].name = b"Player"
            raw.racers[2].rank = 3
            raw.racers[2].is_player = 0
            raw.racers[2].name = b"Bull"
            raw.in_pursuit = 1
            raw.cop_count = 1
            raw.cops[0].dist_m = 45.0
            raw.cops[0].is_heli = 0

            sc = object.__new__(GeminiVoiceSidecar)
            sc.shm = SHMClient(name=shm_name)
            sc.audio = RadioAudioIO(radio_filter=True, volume=1.0)
            sc._last_snap = None
            sc._hack_cooldown_until = 0.0
            sc._overclock_cooldown_until = 0.0
            sc._ambush_cooldown_until = 0.0
            sc._current_lang = MW_LANG_INDONESIA
            sc._subtitles_enabled = True
            sc._subtitle_parts = []

            res1 = sc._execute_tool("call_friend_ram", {"target": "Razor"})
            self.assertTrue(res1["ok"])
            self.assertEqual(res1["target_name"], "Razor")
            self.assertEqual(res1["duration_sec"], 10)
            self.assertEqual(res1["cooldown_sec"], 30)
            self.assertEqual(raw.cmd_type, MW_CMD_CALL_FRIEND_RAM)
            self.assertEqual(raw.hud_msg, b"Razor")
            self.assertAlmostEqual(raw.gps_target[0], 10.0, places=1)
            self.assertTrue(sc.audio.is_playing())

            # Immediate retry blocked by 30s cooldown
            res2 = sc._execute_tool("call_friend_ram", {"target": "Bull"})
            self.assertFalse(res2["ok"])
            self.assertTrue(res2.get("on_cooldown"))
            self.assertGreater(res2.get("cooldown_remaining_sec", 0.0), 28.0)

            # Once cooldown resets, targeting police works cleanly too
            sc._ambush_cooldown_until = 0.0
            res3 = sc._execute_tool("call_friend_ram", {"target": "polisi"})
            self.assertTrue(res3["ok"])
            self.assertTrue(res3["is_cop"])
            self.assertEqual(raw.lang_target, -2)

            sc.shm.close()
        finally:
            mm.close()


if __name__ == "__main__":
    unittest.main(verbosity=2)
