import collections
import logging
import os
import subprocess
import threading
import time
from typing import Any, Deque, Dict, List, Optional

import imageio_ffmpeg
import numpy as np
import sounddevice as sd
import yt_dlp

log = logging.getLogger("MWVoiceAI")

YT_SAMPLE_RATE = 48000
YT_CHANNELS = 2
YT_BYTES_PER_SAMPLE = 2
YT_FRAME_BYTES = YT_CHANNELS * YT_BYTES_PER_SAMPLE


class YouTubeMusicPlayer:
    """Streams real YouTube audio in the background using yt-dlp + ffmpeg + sounddevice."""

    def __init__(self, volume_pct: int = 60, open_stream: bool = True):
        self._volume_pct = max(0, min(100, int(volume_pct)))
        self._saved_volume_pct = self._volume_pct if self._volume_pct > 5 else 60
        self._duck_gain = 1.0
        self._target_duck_gain = 1.0
        self._paused = False
        self._playing = False

        self._lock = threading.Lock()
        self._pcm_queue: Deque[bytes] = collections.deque(maxlen=60)  # ~2.5s @ 2048 frames/chunk
        self._pending = bytearray()

        self._proc: Optional[subprocess.Popen] = None
        self._reader_thread: Optional[threading.Thread] = None
        self._reader_stop = threading.Event()
        self._generation = 0

        self._current_title = ""
        self._current_artist = ""
        self._current_url = ""
        self._queue: List[Dict[str, Any]] = []
        self._stream: Optional[sd.OutputStream] = None

        if open_stream:
            try:
                self._stream = sd.OutputStream(
                    samplerate=YT_SAMPLE_RATE,
                    channels=YT_CHANNELS,
                    dtype="int16",
                    blocksize=2048,
                    callback=self._audio_callback,
                )
                self._stream.start()
            except Exception as e:
                log.warning("YouTubeMusicPlayer audio stream init failed: %s", e)
                self._stream = None

    def _audio_callback(self, outdata, frames, time_info, status):
        needed_bytes = frames * YT_FRAME_BYTES
        with self._lock:
            # Smooth ducking transition to avoid clicks
            self._duck_gain += (self._target_duck_gain - self._duck_gain) * 0.25
            vol_scale = (self._volume_pct / 100.0) * self._duck_gain
            paused = self._paused

            if paused:
                outdata.fill(0)
                return

            while len(self._pending) < needed_bytes and self._pcm_queue:
                self._pending.extend(self._pcm_queue.popleft())

            if len(self._pending) >= needed_bytes:
                raw = bytes(self._pending[:needed_bytes])
                del self._pending[:needed_bytes]
            elif self._pending:
                raw = bytes(self._pending) + b"\x00" * (needed_bytes - len(self._pending))
                self._pending.clear()
            else:
                outdata.fill(0)
                return

        samples = np.frombuffer(raw, dtype="<i2").astype(np.float32) * vol_scale
        np.clip(samples, -32768.0, 32767.0, out=samples)
        outdata[:] = samples.astype("<i2").reshape(frames, YT_CHANNELS)

    def set_ducked(self, ducked: bool):
        self._target_duck_gain = 0.22 if ducked else 1.0

    def set_volume(self, vol_pct: int) -> Dict[str, Any]:
        v = max(0, min(100, int(vol_pct)))
        with self._lock:
            self._volume_pct = v
            if v > 5:
                self._saved_volume_pct = v
        return {"ok": True, "volume_pct": v}

    def adjust_volume(self, delta_pct: int) -> Dict[str, Any]:
        return self.set_volume(self._volume_pct + int(delta_pct))

    def mute(self) -> Dict[str, Any]:
        with self._lock:
            if self._volume_pct > 5:
                self._saved_volume_pct = self._volume_pct
            self._volume_pct = 0
        return {"ok": True, "action": "mute", "volume_pct": 0}

    def unmute(self) -> Dict[str, Any]:
        with self._lock:
            self._volume_pct = self._saved_volume_pct if self._saved_volume_pct > 5 else 60
            v = self._volume_pct
        return {"ok": True, "action": "unmute", "volume_pct": v}

    def pause(self) -> Dict[str, Any]:
        with self._lock:
            self._paused = True
        return {
            "ok": True,
            "action": "pause",
            "title": self._current_title,
            "artist": self._current_artist,
        }

    def resume(self) -> Dict[str, Any]:
        with self._lock:
            self._paused = False
        return {
            "ok": True,
            "action": "resume",
            "title": self._current_title,
            "artist": self._current_artist,
        }

    def now_playing(self) -> Dict[str, Any]:
        return {
            "ok": True,
            "playing": self._playing and not self._paused,
            "paused": self._paused,
            "title": self._current_title or "None",
            "artist": self._current_artist or "None",
            "url": self._current_url,
            "volume_pct": self._volume_pct,
            "queue_remaining": len(self._queue),
        }

    def _stop_decoder(self):
        self._generation += 1
        self._reader_stop.set()
        proc = self._proc
        self._proc = None
        if proc is not None:
            try:
                proc.terminate()
                proc.wait(timeout=0.5)
            except Exception:
                try:
                    proc.kill()
                except Exception:
                    pass
        t = self._reader_thread
        self._reader_thread = None
        if t is not None and t.is_alive() and threading.current_thread() is not t:
            t.join(timeout=0.5)
        with self._lock:
            self._pcm_queue.clear()
            self._pending.clear()
        self._playing = False

    def stop(self) -> Dict[str, Any]:
        self._stop_decoder()
        self._current_title = ""
        self._current_artist = ""
        self._current_url = ""
        self._paused = False
        return {"ok": True, "action": "stop"}

    @staticmethod
    def _extract_stream_info(url_or_query: str) -> Dict[str, Any]:
        ydl_opts = {
            "format": "bestaudio[ext=m4a]/bestaudio/best",
            "noplaylist": True,
            "quiet": True,
            "no_warnings": True,
            "default_search": "ytsearch1",
        }
        with yt_dlp.YoutubeDL(ydl_opts) as ydl:
            info = ydl.extract_info(url_or_query, download=False)
            if "entries" in info and info["entries"]:
                info = info["entries"][0]
            return info

    @staticmethod
    def _search_candidates(query: str, limit: int = 5) -> List[Dict[str, Any]]:
        ydl_opts = {
            "extract_flat": "in_playlist",
            "noplaylist": True,
            "quiet": True,
            "no_warnings": True,
        }
        with yt_dlp.YoutubeDL(ydl_opts) as ydl:
            res = ydl.extract_info(f"ytsearch{limit}:{query}", download=False)
            entries = res.get("entries") or []
            out = []
            for e in entries:
                if not e:
                    continue
                vid_url = e.get("url") or e.get("webpage_url") or ""
                if vid_url and not vid_url.startswith("http"):
                    vid_url = f"https://www.youtube.com/watch?v={vid_url}"
                out.append({
                    "title": e.get("title") or "Unknown Track",
                    "artist": e.get("uploader") or e.get("channel") or "YouTube",
                    "url": vid_url,
                })
            return out

    def _start_stream_from_info(self, info: Dict[str, Any]) -> Dict[str, Any]:
        stream_url = info.get("url")
        if not stream_url:
            raise RuntimeError("No playable audio stream URL returned by yt-dlp")

        title = str(info.get("title") or "Unknown Track")
        artist = str(info.get("artist") or info.get("uploader") or info.get("channel") or "YouTube")
        web_url = str(info.get("webpage_url") or "")
        http_headers = info.get("http_headers") or {}

        ffmpeg_exe = imageio_ffmpeg.get_ffmpeg_exe()
        cmd = [
            ffmpeg_exe,
            "-hide_banner",
            "-loglevel", "error",
            "-reconnect", "1",
            "-reconnect_streamed", "1",
            "-reconnect_delay_max", "3",
        ]
        if http_headers:
            hdr_lines = "".join(f"{k}: {v}\r\n" for k, v in http_headers.items())
            cmd.extend(["-headers", hdr_lines])
        cmd.extend([
            "-i", stream_url,
            "-vn",
            "-f", "s16le",
            "-acodec", "pcm_s16le",
            "-ar", str(YT_SAMPLE_RATE),
            "-ac", str(YT_CHANNELS),
            "pipe:1",
        ])

        self._stop_decoder()
        self._reader_stop.clear()
        gen = self._generation

        flags = getattr(subprocess, "CREATE_NO_WINDOW", 0)
        proc = subprocess.Popen(
            cmd,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            stdin=subprocess.DEVNULL,
            creationflags=flags,
        )
        self._proc = proc
        self._current_title = title
        self._current_artist = artist
        self._current_url = web_url
        self._paused = False
        self._playing = True

        def reader():
            chunk_sz = 2048 * YT_FRAME_BYTES
            try:
                assert proc.stdout is not None
                while not self._reader_stop.is_set() and gen == self._generation:
                    data = proc.stdout.read(chunk_sz)
                    if not data:
                        break
                    while len(self._pcm_queue) >= 50 and not self._reader_stop.is_set() and gen == self._generation:
                        time.sleep(0.02)
                    if self._reader_stop.is_set() or gen != self._generation:
                        break
                    with self._lock:
                        self._pcm_queue.append(data)
            except Exception as e:
                log.debug("YouTubeMusicPlayer reader stopped: %s", e)

        t = threading.Thread(target=reader, daemon=True, name="yt-music-reader")
        self._reader_thread = t
        t.start()

        # Prebuffer up to 600ms so playback begins smoothly
        deadline = time.monotonic() + 1.5
        while time.monotonic() < deadline:
            with self._lock:
                if len(self._pcm_queue) >= 4:
                    break
            if proc.poll() is not None:
                break
            time.sleep(0.03)

        log.info("YouTube Music playing: %s - %s (%s)", title, artist, web_url)
        return {
            "ok": True,
            "action": "play",
            "title": title,
            "artist": artist,
            "url": web_url,
            "volume_pct": self._volume_pct,
            "queue_remaining": len(self._queue),
        }

    def play_query(self, query: str) -> Dict[str, Any]:
        q = (query or "").strip()
        if not q:
            return {"ok": False, "error": "empty_query"}
        try:
            if q.startswith(("http://", "https://")):
                info = self._extract_stream_info(q)
                return self._start_stream_from_info(info)

            candidates = self._search_candidates(q, limit=5)
            if not candidates:
                return {"ok": False, "error": "no_youtube_results", "query": q}

            first = candidates[0]
            self._queue = candidates[1:]
            info = self._extract_stream_info(first["url"])
            return self._start_stream_from_info(info)
        except Exception as e:
            log.error("YouTube play_query(%r) failed: %s", q, e)
            return {"ok": False, "error": str(e)[:160], "query": q}

    def next_track(self) -> Dict[str, Any]:
        while self._queue:
            nxt = self._queue.pop(0)
            url = nxt.get("url", "")
            if not url:
                continue
            try:
                info = self._extract_stream_info(url)
                res = self._start_stream_from_info(info)
                res["action"] = "next"
                return res
            except Exception as e:
                log.warning("Skipping unplayable YouTube queue entry (%s): %s", url, e)
        return {"ok": False, "error": "queue_empty", "message": "No more songs in YouTube queue."}

    def close(self):
        self.stop()
        if self._stream is not None:
            try:
                self._stream.stop()
                self._stream.close()
            except Exception:
                pass
            self._stream = None
