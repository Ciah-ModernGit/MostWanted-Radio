import collections
import math
import threading
from typing import Deque, Optional

import numpy as np
import sounddevice as sd

INPUT_SAMPLE_RATE = 16000
OUTPUT_SAMPLE_RATE = 24000
INPUT_CHUNK_SAMPLES = 512  # 32 ms @ 16 kHz


def synthesize_radio_beep(freq_hz: float, duration_ms: int, volume: float = 0.14) -> bytes:
    n = int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0))
    t = np.arange(n, dtype=np.float32) / OUTPUT_SAMPLE_RATE
    env = np.minimum(1.0, np.minimum(t / 0.008, (n / OUTPUT_SAMPLE_RATE - t) / 0.012))
    wave = np.sin(2.0 * math.pi * freq_hz * t) * env * volume
    pcm = np.clip(wave * 32767.0, -32768, 32767).astype("<i2")
    return pcm.tobytes()


def synthesize_radio_squelch(duration_ms: int = 160, tail_silence_ms: int = 30, volume: float = 0.22) -> bytes:
    """Synthesize a smooth, non-startling VHF/cockpit 'krekkk...' radio squelch burst + short gap."""
    n_burst = max(1, int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0)))
    n_gap = max(0, int(OUTPUT_SAMPLE_RATE * (tail_silence_ms / 1000.0)))
    rng = np.random.default_rng(1337)

    # Soft band-limited VHF static + 72 Hz granular crackle rattle
    noise = rng.standard_normal(n_burst).astype(np.float32)
    hp = noise - 0.78 * np.concatenate(([0.0], noise[:-1]))
    bp = 0.5 * (hp + np.concatenate(([0.0], hp[:-1])))
    t = np.arange(n_burst, dtype=np.float32) / OUTPUT_SAMPLE_RATE
    dur_s = n_burst / float(OUTPUT_SAMPLE_RATE)

    flutter = 0.65 + 0.35 * np.sin(2.0 * math.pi * 72.0 * t)
    crackle_mask = rng.random(n_burst) < 0.04
    crackle = np.where(crackle_mask, np.sign(rng.standard_normal(n_burst)).astype(np.float32) * 1.1, 0.0)
    burst = bp * flutter * 1.15 + crackle

    # Soft mechanical mic-key transient at start (no harsh pop)
    n_click = min(n_burst, int(OUTPUT_SAMPLE_RATE * 0.015))
    if n_click > 0:
        t_click = np.arange(n_click, dtype=np.float32) / OUTPUT_SAMPLE_RATE
        click = 0.45 * np.sin(2.0 * math.pi * 1650.0 * t_click) + 0.28 * np.sin(2.0 * math.pi * 2800.0 * t_click)
        burst[:n_click] += click * np.exp(-t_click / 0.004)

    burst = np.tanh(burst * 1.6).astype(np.float32)

    attack = np.minimum(1.0, t / 0.008)
    decay = 1.0 - 0.32 * (t / max(dur_s, 1e-4))
    tail = np.minimum(1.0, (dur_s - t) / 0.016)
    burst = burst * attack * decay * tail

    peak = float(np.max(np.abs(burst)))
    if peak > 1e-6:
        burst = burst / peak
    burst = burst * float(volume)

    if n_gap > 0:
        full = np.concatenate((burst, np.zeros(n_gap, dtype=np.float32)))
    else:
        full = burst
    pcm = np.clip(full * 32767.0, -32768, 32767).astype("<i2")
    return pcm.tobytes()


def synthesize_radio_squelch_tail(duration_ms: int = 75, volume: float = 0.15) -> bytes:
    """Synthesize a soft closing 'kshht!' squelch tail at the end of a radio turn."""
    total_samples = max(1, int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0)))
    n_burst = max(1, int(total_samples * 0.76))
    n_gap = max(0, total_samples - n_burst)
    rng = np.random.default_rng(2026)

    noise = rng.standard_normal(n_burst).astype(np.float32)
    hp = noise - 0.82 * np.concatenate(([0.0], noise[:-1]))
    bp = 0.5 * (hp + np.concatenate(([0.0], hp[:-1])))
    t = np.arange(n_burst, dtype=np.float32) / OUTPUT_SAMPLE_RATE
    dur_s = n_burst / float(OUTPUT_SAMPLE_RATE)

    snap_tone = 0.30 * np.sin(2.0 * math.pi * 1120.0 * t) * np.exp(-t / 0.012)
    burst = np.tanh((bp * 1.2 + snap_tone) * 1.5).astype(np.float32)
    env = np.minimum(1.0, t / 0.006) * (1.0 - 0.50 * (t / max(dur_s, 1e-4))) * np.minimum(1.0, (dur_s - t) / 0.012)
    burst = burst * env

    peak = float(np.max(np.abs(burst)))
    if peak > 1e-6:
        burst = burst / peak
    burst = burst * float(volume)
    full = np.concatenate((burst, np.zeros(n_gap, dtype=np.float32))) if n_gap > 0 else burst
    return np.clip(full * 32767.0, -32768, 32767).astype("<i2").tobytes()


def synthesize_hack_sfx(duration_ms: int = 190, volume: float = 0.24) -> bytes:
    """Synthesize a crisp downward EMP power-down sweep + cyber crackle cue."""
    n = max(1, int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0)))
    t = np.arange(n, dtype=np.float32) / OUTPUT_SAMPLE_RATE
    dur_s = n / float(OUTPUT_SAMPLE_RATE)

    # Logarithmic/exponential frequency sweep: 1450 Hz -> 220 Hz
    f_start = 1450.0
    f_end = 220.0
    ratio = f_end / f_start
    phase = 2.0 * math.pi * f_start * dur_s * (np.power(ratio, t / max(dur_s, 1e-4)) - 1.0) / math.log(ratio)
    sweep = np.sin(phase) + 0.35 * np.sin(2.0 * phase)

    rng = np.random.default_rng(404)
    glitch = rng.standard_normal(n).astype(np.float32) * np.exp(-t / 0.035) * 0.45

    attack = np.minimum(1.0, t / 0.006)
    decay = np.minimum(1.0, (dur_s - t) / 0.025)
    sig = (sweep * 0.8 + glitch) * attack * decay

    peak = float(np.max(np.abs(sig)))
    if peak > 1e-6:
        sig = sig / peak
    sig = sig * float(volume)
    pcm = np.clip(sig * 32767.0, -32768, 32767).astype("<i2")
    return pcm.tobytes()


def synthesize_overclock_sfx(duration_ms: int = 240, volume: float = 0.24) -> bytes:
    """Synthesize a pressurized NOS purge hiss layered with a rising turbo spool-up sweep."""
    n = max(1, int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0)))
    t = np.arange(n, dtype=np.float32) / OUTPUT_SAMPLE_RATE
    dur_s = n / float(OUTPUT_SAMPLE_RATE)

    rng = np.random.default_rng(777)
    noise = rng.standard_normal(n).astype(np.float32)
    hiss = (noise - 0.85 * np.concatenate(([0.0], noise[:-1]))) * np.exp(-t / 0.065)

    f_start = 320.0
    f_end = 1680.0
    ratio = f_end / f_start
    phase = 2.0 * math.pi * f_start * dur_s * (np.power(ratio, t / max(dur_s, 1e-4)) - 1.0) / math.log(ratio)
    spool = (np.sin(phase) + 0.30 * np.sin(2.0 * phase)) * np.minimum(1.0, t / 0.04)

    env = np.minimum(1.0, t / 0.008) * np.minimum(1.0, (dur_s - t) / 0.030)
    sig = (hiss * 0.70 + spool * 0.65) * env

    peak = float(np.max(np.abs(sig)))
    if peak > 1e-6:
        sig = sig / peak
    sig = sig * float(volume)
    pcm = np.clip(sig * 32767.0, -32768, 32767).astype("<i2")
    return pcm.tobytes()


def synthesize_slipstream_sfx(duration_ms: int = 180, volume: float = 0.20) -> bytes:
    """Synthesize an aerodynamic wind-whoosh + bright dual-tone slingshot chime."""
    n = max(1, int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0)))
    t = np.arange(n, dtype=np.float32) / OUTPUT_SAMPLE_RATE
    dur_s = n / float(OUTPUT_SAMPLE_RATE)

    rng = np.random.default_rng(888)
    noise = rng.standard_normal(n).astype(np.float32)
    whoosh_lp = 0.5 * (noise + np.concatenate(([0.0], noise[:-1])))
    whoosh_env = np.sin(math.pi * t / max(dur_s, 1e-4))
    chime = (0.65 * np.sin(2.0 * math.pi * 880.0 * t) + 0.55 * np.sin(2.0 * math.pi * 1320.0 * t)) * np.exp(-t / 0.075)

    env = np.minimum(1.0, t / 0.010) * np.minimum(1.0, (dur_s - t) / 0.025)
    sig = (whoosh_lp * 0.45 * whoosh_env + chime * 0.85) * env

    peak = float(np.max(np.abs(sig)))
    if peak > 1e-6:
        sig = sig / peak
    sig = sig * float(volume)
    pcm = np.clip(sig * 32767.0, -32768, 32767).astype("<i2")
    return pcm.tobytes()


def synthesize_phone_call_sfx(duration_ms: int = 340, volume: float = 0.22) -> bytes:
    """Synthesize a crisp double-chirp dual-tone phone ring + pickup click for Crew Ambush."""
    n = max(1, int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0)))
    t = np.arange(n, dtype=np.float32) / OUTPUT_SAMPLE_RATE

    # Two brief 95 ms ring pulses at [0..95 ms] and [145..240 ms], followed by a pickup click at 285 ms
    gate1 = ((t >= 0.005) & (t <= 0.100)).astype(np.float32)
    gate2 = ((t >= 0.150) & (t <= 0.245)).astype(np.float32)
    ring_env = np.maximum(gate1, gate2)
    ring = (0.55 * np.sin(2.0 * math.pi * 440.0 * t) + 0.55 * np.sin(2.0 * math.pi * 480.0 * t)) * ring_env

    click_mask = t >= 0.285
    tc = np.maximum(0.0, t - 0.285)
    pickup = np.where(click_mask, 0.70 * np.sin(2.0 * math.pi * 1500.0 * tc) * np.exp(-tc / 0.004), 0.0)

    sig = ring * 0.75 + pickup
    peak = float(np.max(np.abs(sig)))
    if peak > 1e-6:
        sig = sig / peak
    sig = sig * float(volume)
    return np.clip(sig * 32767.0, -32768, 32767).astype("<i2").tobytes()


def synthesize_ambush_hit_sfx(duration_ms: int = 210, volume: float = 0.24) -> bytes:
    """Synthesize a punchy low-end collision thump + confirmation ping when Crew Ambush hits."""
    n = max(1, int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0)))
    t = np.arange(n, dtype=np.float32) / OUTPUT_SAMPLE_RATE
    dur_s = n / float(OUTPUT_SAMPLE_RATE)

    rng = np.random.default_rng(911)
    noise = rng.standard_normal(n).astype(np.float32)
    thump = (0.85 * np.sin(2.0 * math.pi * 115.0 * np.exp(-t / 0.06) * t) + 0.45 * noise * np.exp(-t / 0.045))
    ping = 0.55 * np.sin(2.0 * math.pi * 1046.5 * t) * np.exp(-t / 0.065)

    env = np.minimum(1.0, t / 0.004) * np.minimum(1.0, (dur_s - t) / 0.025)
    sig = (thump + ping * 0.65) * env
    peak = float(np.max(np.abs(sig)))
    if peak > 1e-6:
        sig = sig / peak
    sig = sig * float(volume)
    return np.clip(sig * 32767.0, -32768, 32767).astype("<i2").tobytes()


class RadioAudioIO:
    """Full-duplex 16 kHz mic capture + 24 kHz playback queue with instant interruption clear."""

    def __init__(self, radio_filter: bool = True, volume: float = 1.5):
        self.radio_filter = radio_filter
        self._volume = max(0.0, min(2.0, float(volume)))
        self._in_queue: Deque[bytes] = collections.deque(maxlen=250)
        self._out_buf = bytearray()
        self._out_lock = threading.Lock()
        self._in_lock = threading.Lock()
        self._capturing = False
        self._in_stream: Optional[sd.RawInputStream] = None
        self._out_stream: Optional[sd.RawOutputStream] = None
        self._filter_prev_in = 0.0
        self._filter_prev_out = 0.0

    def set_volume(self, volume: float):
        with self._out_lock:
            self._volume = max(0.0, min(2.0, float(volume)))

    def get_volume(self) -> float:
        with self._out_lock:
            return self._volume

    def start(self):
        if self._in_stream is None:
            self._in_stream = sd.RawInputStream(
                samplerate=INPUT_SAMPLE_RATE,
                blocksize=INPUT_CHUNK_SAMPLES,
                channels=1,
                dtype="int16",
                callback=self._on_mic_audio,
            )
            self._in_stream.start()
        if self._out_stream is None:
            self._out_stream = sd.RawOutputStream(
                samplerate=OUTPUT_SAMPLE_RATE,
                blocksize=960,
                channels=1,
                dtype="int16",
                callback=self._on_speaker_audio,
            )
            self._out_stream.start()

    def stop(self):
        for stream_attr in ("_in_stream", "_out_stream"):
            st = getattr(self, stream_attr)
            if st is not None:
                try:
                    st.stop()
                    st.close()
                except Exception:
                    pass
                setattr(self, stream_attr, None)
        self.clear_playback()
        self.clear_input()

    def set_capturing(self, active: bool, clear_queue: bool = False):
        with self._in_lock:
            self._capturing = active
            if not active and clear_queue:
                self._in_queue.clear()

    def clear_input(self):
        with self._in_lock:
            self._in_queue.clear()

    def pop_mic_chunk(self) -> Optional[bytes]:
        with self._in_lock:
            if not self._in_queue:
                return None
            return self._in_queue.popleft()

    def push_playback_pcm(self, pcm_bytes: bytes, apply_volume: bool = True, bypass_filter: bool = False):
        if not pcm_bytes:
            return
        if not bypass_filter and (self.radio_filter or apply_volume):
            pcm_bytes = self._process_playback_pcm(pcm_bytes, apply_volume=apply_volume)
        elif apply_volume:
            pcm_bytes = self._process_playback_pcm(pcm_bytes, apply_volume=True)
        with self._out_lock:
            self._out_buf.extend(pcm_bytes)

    def play_ptt_on_cue(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        cue_amp = 0.14 * min(1.2, max(0.35, vol * 0.75))
        self.push_playback_pcm(synthesize_radio_beep(1180.0, 45, cue_amp), apply_volume=False, bypass_filter=True)

    def play_ptt_off_cue(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        cue_amp = 0.11 * min(1.2, max(0.35, vol * 0.75))
        self.push_playback_pcm(synthesize_radio_beep(760.0, 35, cue_amp), apply_volume=False, bypass_filter=True)

    def play_radio_squelch(self):
        if not self.radio_filter:
            return
        vol = self.get_volume()
        if vol <= 0.001:
            return
        squelch_amp = min(0.26, max(0.11, vol * 0.18))
        self.push_playback_pcm(
            synthesize_radio_squelch(volume=squelch_amp),
            apply_volume=False,
            bypass_filter=True,
        )

    def play_radio_squelch_end(self):
        if not self.radio_filter:
            return
        vol = self.get_volume()
        if vol <= 0.001:
            return
        tail_amp = min(0.18, max(0.08, vol * 0.12))
        self.push_playback_pcm(
            synthesize_radio_squelch_tail(volume=tail_amp),
            apply_volume=False,
            bypass_filter=True,
        )

    def play_hack_sfx(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        hack_amp = 0.24 * min(1.35, max(0.30, vol * 0.90))
        self.push_playback_pcm(synthesize_hack_sfx(volume=hack_amp), apply_volume=False)

    def play_overclock_sfx(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        oc_amp = 0.24 * min(1.35, max(0.30, vol * 0.90))
        self.push_playback_pcm(synthesize_overclock_sfx(volume=oc_amp), apply_volume=False)

    def play_slipstream_sfx(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        slip_amp = 0.20 * min(1.35, max(0.30, vol * 0.85))
        self.push_playback_pcm(synthesize_slipstream_sfx(volume=slip_amp), apply_volume=False)

    def play_phone_call_sfx(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        amp = min(0.28, max(0.12, vol * 0.18))
        self.push_playback_pcm(synthesize_phone_call_sfx(volume=amp), apply_volume=False, bypass_filter=True)

    def play_ambush_hit_sfx(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        amp = min(0.30, max(0.14, vol * 0.20))
        self.push_playback_pcm(synthesize_ambush_hit_sfx(volume=amp), apply_volume=False, bypass_filter=True)

    def clear_playback(self):
        with self._out_lock:
            self._out_buf.clear()

    def is_playing(self) -> bool:
        with self._out_lock:
            return len(self._out_buf) > 0

    def _process_playback_pcm(self, pcm_bytes: bytes, apply_volume: bool = True) -> bytes:
        gain = self.get_volume() if apply_volume else 1.0
        if gain <= 0.001:
            return b"\x00" * (len(pcm_bytes) - (len(pcm_bytes) % 2))
        samples = np.frombuffer(pcm_bytes, dtype="<i2").astype(np.float32)
        if len(samples) == 0:
            return pcm_bytes
        if self.radio_filter:
            shifted = np.empty_like(samples)
            shifted[0] = self._filter_prev_in
            shifted[1:] = samples[:-1]
            self._filter_prev_in = float(samples[-1])
            hp = samples - 0.85 * shifted
            out = (0.88 * samples + 0.45 * hp) * gain
        else:
            out = samples * gain
        out = np.tanh(out / 29000.0) * 31500.0
        return np.clip(out, -32768, 32767).astype("<i2").tobytes()

    def _apply_radio_eq(self, pcm_bytes: bytes) -> bytes:
        return self._process_playback_pcm(pcm_bytes, apply_volume=True)

    def _on_mic_audio(self, indata, frames, time_info, status):
        with self._in_lock:
            if self._capturing:
                self._in_queue.append(bytes(indata))

    def _on_speaker_audio(self, outdata, frames, time_info, status):
        need = frames * 2  # mono int16 = 2 bytes/sample
        with self._out_lock:
            avail = len(self._out_buf)
            if avail >= need:
                outdata[:] = self._out_buf[:need]
                del self._out_buf[:need]
            elif avail > 0:
                outdata[:avail] = self._out_buf[:]
                outdata[avail:] = b"\x00" * (need - avail)
                self._out_buf.clear()
            else:
                outdata[:] = b"\x00" * need
