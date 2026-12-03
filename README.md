<div align="center">

<img src="assets/snapshots/hero-banner.png" alt="MostWanted Radio — Crosslink AI Co-Pilot Banner" width="100%" />

# 🏎️ MostWanted Radio (`Crosslink` AI) 📻

**Real-Time Gemini Live AI Race Engineer, Tactical GPS Co-Pilot & Background YouTube Radio for _Need for Speed: Most Wanted (2005)_**

[![NFSMW 2005](https://img.shields.io/badge/Game-NFS%20Most%20Wanted%20(2005)-ff9900?style=for-the-badge&logo=ea&logoColor=white)](https://github.com/Ciah-ModernGit/MostWanted-Radio)
[![Gemini 3.8 Live](https://img.shields.io/badge/AI-Gemini%203.8%20Live-00d4ff?style=for-the-badge&logo=googlegemini&logoColor=white)](https://ai.google.dev/)
[![Architecture](https://img.shields.io/badge/Stack-C%2B%2B17%20x86%20ASI%20%2B%20Python%203.11%2B-1e293b?style=for-the-badge)](https://github.com/Ciah-ModernGit/MostWanted-Radio)
[![Release](https://img.shields.io/badge/Release-v1.0.0-22c55e?style=for-the-badge&logo=github)](https://github.com/Ciah-ModernGit/MostWanted-Radio/releases/tag/v1.0.0)
[![License](https://img.shields.io/badge/License-MIT-a855f7?style=for-the-badge)](LICENSE)

<br/>

🌐 **Language / Bahasa:** &nbsp; **`🇺🇸 English (Current)`** &nbsp;|&nbsp; [**`🇮🇩 Bahasa Indonesia (README.id.md)`**](README.id.md)

</div>

---

## 🔥 What is MostWanted Radio?

**MostWanted Radio** puts **Crosslink** — a calm, sharp, bilingual AI race engineer & tactical pursuit spotter — directly inside your cockpit radio in **_Need for Speed: Most Wanted (2005)_**.

Hold **Push-To-Talk (`B`)** while tearing through Rockport at 280+ km/h and talk naturally in **English** or **Bahasa Indonesia**. A native x86 C++17 `.asi` bridge (`MWVoiceBridge.asi`) reads live game memory at **60 Hz** via a **5,672-byte Shared Memory IPC**, streams it to a **Gemini 3.8 Live** Python sidecar, injects an orange **GPS escape arrow** directly onto the NFSMW minimap & HUD bar, plays real **YouTube music** with automatic voice ducking, and renders crisp **Direct3D 9 subtitles & telemetry pills** right on your screen.

---

## ✨ Key Features

- 📻 **Authentic VHF `"Krekkk"` Radio Squelch & Cockpit EQ**
  Every Crosslink response opens with a synthesized **115 ms VHF static crackle + mic-key transient** followed by a crisp bandpass radio filter so it genuinely sounds like crew radio over your engine roar.
- 🎙️ **Real-Time Low-Latency Push-To-Talk (`B`)**
  Hold `B` to speak and release to listen — instant tactile radio beeps + an on-screen `[B] CROSSLINK LIVE` HUD pill confirm every key press so you never guess whether your mic is live.
- 🏁 **Live Race Grid & Real Racer Names (`get_race_status`)**
  Ask *"Who's P1?"* or *"How close is P3?"* — Crosslink reads actual competitor names (e.g. `Razor`, `Bull`, `Ming`), exact meter gaps, and whether opponents are closing or falling back.
- 🚔 **Smart Pursuit Escape & Native GPS Auto-Lock (`get_pursuit_and_escape_route`)**
  Under Heat 1–5 pursuit? Ask for the fastest escape route, Pursuit Breaker, or Hiding Spot. Crosslink checks live cops, roadblocks, Heat level, and Rockport landmarks, **automatically locks NFSMW's orange GPS arrow and HUD turn bar** onto the best target, and calls out left/right turns and roadblock warnings.
- 🔧 **Opponent Car, Tire, Rim & Upgrade Scanner (`inspect_vehicles_and_tires`)**
  Inspect any opponent's car model, tire performance tier, custom rims, blown/punctured tires, and performance upgrades (Engine, Turbo, Brakes, Suspension, NOS).
- 💰 **Cash, Career Bounty & Nitro Cooldown Telemetry (`get_money_and_bounty`, `get_nitro_and_car_status`)**
  Check your current Cash (`$`), total Bounty, Heat level, active police units, exact Nitro (`NOS %`), recharge/cooldown ETA, speed, and gear without taking your eyes off traffic.
- 🎵 **Live YouTube Music Streaming with Auto-Ducking (`control_music`)**
  Say *"Play Linkin Park - In The End"* or *"Skip track"*. Crosslink searches & streams real YouTube audio in the background (`yt-dlp` + `ffmpeg` + `sounddevice`) and **automatically ducks music volume down to 22%** whenever you hold PTT or Crosslink speaks! *(Supports EA Trax in-game music mode too.)*
- 🎚️ **Crash-Free Native `Options > Audio` Controls + 16 Studio Voices + Live Preview**
  Built directly into NFSMW's in-game **Options > Audio** menu:
  - `AI Voice Radio` (`Off / On`)
  - `AI Voice Language` (`Indonesia / English`)
  - `AI Voice Volume` (`0%` – `200%` independent gain above engine & car SFX!)
  - `AI Voice Model` (**16 Studio Voices**: 10 Male + 6 Female)
  - `AI Subtitles` (`Off / On`)
  - Adjusting **Volume** or **Voice Model** plays an instant live sample (*"Ready to assist"* / *"Saya siap membantu"*) so you can dial in the exact volume and voice personality!
- 💬 **D3D9 HUD Overlay, Live Subtitles & Voice-Controlled Settings (`configure_ai_radio`, `switch_language`)**
  See real-time subtitles at the bottom-center of the screen, YouTube Now Playing banner at top-right, and turn-by-turn GPS bar at top-center. Tell Crosslink *"Lower your radio volume"* or *"Turn subtitles off"* hands-free anytime!

---

## 📸 Visual Snapshots

### 🖥️ In-Game D3D9 HUD Overlay, GPS Turn Bar, YouTube Banner & Live Subtitles
<img src="assets/snapshots/hud-overlay-preview.png" alt="In-Game D3D9 HUD Overlay Preview" width="100%" />

### 🎚️ Native `Options > Audio` Hook, 16 Studio Voices & Instant Voice Preview
<img src="assets/snapshots/audio-options-preview.png" alt="Native Options > Audio Preview" width="100%" />

### 🧩 System Architecture (`MWVoiceBridge.asi` ↔ `5672 B SHM` ↔ `Gemini 3.8 Live`)
<img src="assets/snapshots/architecture-diagram.png" alt="MostWanted Radio Architecture Diagram" width="100%" />

---

## 🗣️ Example Voice Commands (Hold `B`)

| Intent | 🇺🇸 English Example | 🇮🇩 Indonesian Example |
| :--- | :--- | :--- |
| **P1 & Race Gap** | *"Who is P1 right now and how far behind am I?"* | *"Siapa P1 sekarang dan jarak musuh di belakang berapa meter?"* |
| **Pursuit & GPS Lock** | *"Where's the nearest Pursuit Breaker? Lock GPS!"* | *"Cariin rute kabur tercepat atau Pursuit Breaker terdekat!"* |
| **Cars & Tires** | *"What car and tires is the leader running?"* | *"Lawan di depan pakai mobil apa dan bannya tier berapa?"* |
| **Cash, Bounty & NOS** | *"How much bounty do I have and is my Nitro ready?"* | *"Cek duit, bounty sekarang, sama Nitro udah penuh belum?"* |
| **YouTube Music** | *"Play Styles of Beyond Nine Thou from YouTube!"* | *"Putar lagu Linkin Park In The End di YouTube dong!"* |
| **Radio & Subtitles** | *"Turn AI radio volume down 30% and enable subtitles."* | *"Kecilkan suara radio karena agak mengganggu, nyalakan subtitle."* |
| **Switch Language** | *"Switch radio language to Indonesian."* | *"Ganti bahasa radio ke Bahasa Inggris."* |

---

## 🎙️ 16 Studio Voice Models

All 16 Gemini Live studio voices can be cycled directly inside **`Options > Audio > AI Voice Model`** (or configured via `VoiceEn` / `VoiceId` in `scripts/MWVoiceAI.ini`) with instant live voice preview:

| Male Voices (10) | Style | Female Voices (6) | Style |
| :--- | :--- | :--- | :--- |
| **`Charon`** _(Default)_ | Male • Pro Race Engineer | **`Kore`** | Female • Firm & Crisp |
| **`Orus`** | Male • Firm & Authoritative | **`Aoede`** | Female • Soft & Smooth |
| **`Fenrir`** | Male • Bold & Energetic | **`Zephyr`** | Female • Bright & Clear |
| **`Puck`** | Male • Casual Co-Driver | **`Gacrux`** | Female • Mature & Steady |
| **`Alnilam`** | Male • Deep Cockpit Tone | **`Sulafat`** | Female • Warm Spotter |
| **`Sadaltager`** | Male • Calm Strategist | **`Leda`** | Female • Youthful |
| **`Iapetus`** | Male • Clear Enunciation | | |
| **`Rasalgethi`** | Male • Brief & Tactical | | |
| **`Algenib`** | Male • Gravel Veteran | | |
| **`Schedar`** | Male • Steady Pacing | | |

---

## 🚀 Quick Installation (Using Release v1.0.0)

### Prerequisites
1. **Need for Speed: Most Wanted (2005)** PC (`speed.exe` v1.3 recommended).
2. **Ultimate ASI Loader** (`dinput8.dll` placed in your NFSMW root folder next to `speed.exe` — available from [ThirteenAG/Ultimate-ASI-Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases)).
3. **Python 3.11+** (x64 or x86 Windows, with *"Add Python to PATH"* enabled).
4. A **Google Gemini API Key** from [Google AI Studio](https://aistudio.google.com/apikey).

### Setup Steps
1. Download **`MostWanted-Radio-v1.0.0.zip`** from the [**Latest Release**](https://github.com/Ciah-ModernGit/MostWanted-Radio/releases/tag/v1.0.0).
2. Extract the archive into your **NFSMW root folder** (so `MWVoiceBridge.asi`, `MWVoiceAI.ini`, and `MWVoiceAI\` land inside `<NFSMW>\scripts\`).
   ```text
   NFSMW\
   ├── speed.exe
   ├── dinput8.dll               <-- Ultimate ASI Loader
   └── scripts\
       ├── MWVoiceBridge.asi
       ├── MWVoiceAI.ini
       └── MWVoiceAI\
           ├── install_deps.bat
           ├── gemini_sidecar.py
           └── ...
   ```
3. Double-click **`scripts\MWVoiceAI\install_deps.bat`** to automatically create `.venv` and install `google-genai`, `numpy`, `sounddevice`, `yt-dlp`, and `imageio-ffmpeg`.
4. Open **`scripts\MWVoiceAI.ini`** in Notepad and paste your Gemini API key:
   ```ini
   ApiKey=YOUR_GEMINI_API_KEY_HERE
   ```
   *(Or set the Windows environment variable `GEMINI_API_KEY`.)*
5. Launch **`speed.exe`** — the Python sidecar starts automatically in the background! Hold **`B`** anytime in Free Roam, Race, or Pursuit to talk to Crosslink.

---

## 🛠️ Building from Source & Running Tests

### Build `MWVoiceBridge.asi` (C++17 x86)
Requires **Visual Studio 2022 / Build Tools** with the 32-bit x86 MSVC toolchain (`vcvars32.bat`):
```bat
src\MWVoiceBridge\build.bat
```
This compiles `dllmain.cpp`, `audio_options_hook.cpp`, `telemetry_hook.cpp`, `sidecar_launcher.cpp`, and `d3d9_overlay_hook.cpp` directly into `scripts\MWVoiceBridge.asi`.

### Run Sidecar Unit Tests (14 Tests)
```powershell
.\scripts\MWVoiceAI\.venv\Scripts\python.exe -m unittest discover -s .\scripts\MWVoiceAI -p "test_*.py" -v
```

---

## 🧩 Troubleshooting

- **`PROXY / NET ERR` or No Reply:** Check `ApiKey=` in `scripts\MWVoiceAI.ini` and check `scripts\MWVoiceAI\sidecar.log`. If you are on a corporate proxy or custom relay, set `BaseUrl=` in `MWVoiceAI.ini` or leave it at `https://generativelanguage.googleapis.com`.
- **Voice Too Quiet Over Engine Noise:** Open **Options > Audio > AI Voice Volume** and raise it up to **`150%`–`200%`** (completely independent from NFSMW's Master/Car SFX sliders).
- **Nothing Happens When Pressing `B`:** Ensure `dinput8.dll` (Ultimate ASI Loader) is in your NFSMW root directory and check `scripts\MWVoiceBridge.log`.

---

<div align="center">
Made with 🏁 for Rockport City racers • MIT License
</div>
