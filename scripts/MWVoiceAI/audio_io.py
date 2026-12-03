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


def synthesize_radio_squelch(duration_ms: int = 115, tail_silence_ms: int = 25, volume: float = 0.24) -> bytes:
    """Synthesize a VHF/cockpit 'krekkk' radio squelch burst followed by a short silence gap."""
    n_burst = max(1, int(OUTPUT_SAMPLE_RATE * (duration_ms / 1000.0)))
    n_gap = max(0, int(OUTPUT_SAMPLE_RATE * (tail_silence_ms / 1000.0)))
    rng = np.random.default_rng(1337)

    # Band-limited static noise + micro-crackle impulses
    noise = rng.standard_normal(n_burst).astype(np.float32)
    hp = noise - 0.82 * np.concatenate(([0.0], noise[:-1]))
    bp = 0.5 * (hp + np.concatenate(([0.0], hp[:-1])))
    crackle_mask = rng.random(n_burst) < 0.025
    crackle = np.where(crackle_mask, rng.standard_normal(n_burst).astype(np.float32) * 1.8, 0.0)
    burst = bp + crackle

    # Subtle 0..8 ms mechanical mic-key transient at start
    n_click = min(n_burst, int(OUTPUT_SAMPLE_RATE * 0.008))
    if n_click > 0:
        t_click = np.arange(n_click, dtype=np.float32) / OUTPUT_SAMPLE_RATE
        burst[:n_click] += 0.65 * np.sin(2.0 * math.pi * 1900.0 * t_click) * np.exp(-t_click / 0.0025)

    # Fast 4 ms attack, smooth decay + 12 ms tail fade-out
    dur_s = n_burst / float(OUTPUT_SAMPLE_RATE)
    t = np.arange(n_burst, dtype=np.float32) / OUTPUT_SAMPLE_RATE
    attack = np.minimum(1.0, t / 0.004)
    decay = 1.0 - 0.55 * (t / max(dur_s, 1e-4))
    tail = np.minimum(1.0, (dur_s - t) / 0.012)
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

    def push_playback_pcm(self, pcm_bytes: bytes, apply_volume: bool = True):
        if not pcm_bytes:
            return
        if self.radio_filter or apply_volume:
            pcm_bytes = self._process_playback_pcm(pcm_bytes, apply_volume=apply_volume)
        with self._out_lock:
            self._out_buf.extend(pcm_bytes)

    def play_ptt_on_cue(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        cue_amp = 0.10 * min(1.0, max(0.25, vol * 0.7))
        self.push_playback_pcm(synthesize_radio_beep(1180.0, 45, cue_amp), apply_volume=False)

    def play_ptt_off_cue(self):
        vol = self.get_volume()
        if vol <= 0.001:
            return
        cue_amp = 0.08 * min(1.0, max(0.25, vol * 0.7))
        self.push_playback_pcm(synthesize_radio_beep(760.0, 35, cue_amp), apply_volume=False)

    def play_radio_squelch(self):
        if not self.radio_filter:
            return
        vol = self.get_volume()
        if vol <= 0.001:
            return
        squelch_amp = 0.22 * min(1.35, max(0.30, vol * 0.85))
        self.push_playback_pcm(synthesize_radio_squelch(volume=squelch_amp), apply_volume=False)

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
