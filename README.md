<div align="center">

<img src="assets/snapshots/hero-banner.png" alt="MostWanted Radio — Crosslink AI Co-Pilot Banner" width="100%" />

# 🏎️ MostWanted Radio (`Crosslink` AI) 📻

**Real-Time Gemini Live AI Race Engineer, Proactive Tactical Co-Pilot, Combat Hacking & Crew Ambush Radio for _Need for Speed: Most Wanted (2005)_**

[![NFSMW 2005](https://img.shields.io/badge/Game-NFS%20Most%20Wanted%20(2005)-ff9900?style=for-the-badge&logo=ea&logoColor=white)](https://github.com/Ciah-ModernGit/MostWanted-Radio)
[![Gemini 3.8 Live](https://img.shields.io/badge/AI-Gemini%203.8%20Live-00d4ff?style=for-the-badge&logo=googlegemini&logoColor=white)](https://ai.google.dev/)
[![Architecture](https://img.shields.io/badge/Stack-C%2B%2B17%20x86%20ASI%20%2B%20Python%203.11%2B-1e293b?style=for-the-badge)](https://github.com/Ciah-ModernGit/MostWanted-Radio)
[![Release](https://img.shields.io/badge/Release-v1.1.0-22c55e?style=for-the-badge&logo=github)](https://github.com/Ciah-ModernGit/MostWanted-Radio/releases/tag/v1.1.0)
[![License](https://img.shields.io/badge/License-MIT-a855f7?style=for-the-badge)](LICENSE)

<br/>

🌐 **Language / Bahasa:** &nbsp; **`🇺🇸 English (Current)`** &nbsp;|&nbsp; [**`🇮🇩 Bahasa Indonesia (README.id.md)`**](README.id.md)

</div>

---

## 🔥 What is MostWanted Radio?

**MostWanted Radio** puts **Crosslink** — a calm, sharp, bilingual AI race engineer, proactive spotter & tactical hacker — directly inside your cockpit radio in **_Need for Speed: Most Wanted (2005)_**.

Hold **Push-To-Talk (`B`)** while tearing through Rockport at 280+ km/h and talk naturally in **English** or **Bahasa Indonesia** — or let **Proactive Co-Pilot** call out emergencies automatically without touching a key. A native x86 C++17 `.asi` bridge (`MWVoiceBridge.asi`) reads and writes live game memory at **60 Hz** via a **5,964-byte Shared Memory IPC**, streams it to a **Gemini 3.8 Live** Python sidecar with **13 Live AI Tools**, locks NFSMW's orange **GPS escape arrow**, hacks rival ECUs, purges Overclock Nitro, drafts behind rivals via **Slipstream**, dispatches **Crew Ambush** traffic interceptors, plays real **YouTube music** with automatic voice ducking, and renders crisp **Direct3D 9 tactical FX, live cooldown cards & subtitles** directly on your screen.

---

## ✨ Key Features

- 🤖 **Proactive Hands-Free AI Co-Pilot (No `B` Key Required)**
  Crosslink automatically interrupts via radio (`"Krekkk..."`) during critical moments — pause-safe and edge-triggered with anti-spam cooldowns:
  - 🚧 **Roadblock Alert:** Warns when a police roadblock spawns `< 200m` ahead in your driving direction (`14s` CD).
  - 💥 **Blown Tire Alert:** Instant puncture/blown-tire notification (`6s` CD).
  - 🚁 **Police Chopper Alert:** Calls out helicopter arrival during high-Heat pursuits (`30s` CD).
  - 🏁 **Rival P1/P2 Overtake:** Alerts you with the exact rival name when someone overtakes you into P1 or P2 (`12s` CD).
- 🛑 **Enemy Vehicle ECU Hack (`hack_enemy_vehicle` • `20s` Cooldown)**
  Tell Crosslink *"Hack Razor's car and shut down his engine!"* — overrides the targeted rival's throttle & brakes (`ForceStopOn` + smooth `22.0 m/s²` emergency braking curve) for a realistic **3-second hard brake** instead of an instant freeze. Includes crimson cyber corner-bracket FX, tactical pop-up alert, live top-left **Cooldown Dock** (`ECU HACK CD` → `ECU HACK SIAP!`), and synthesized EMP SFX.
- ⚡ **Overclock Nitro / Instant Cooling Purge (`overclock_nitro` • `30s` Cooldown)**
  Triggers an emergency `+40%` instant NOS recharge via `IEngine::ChargeNOS` followed by a **2.5-second controlled turbo surge** (`+5.5 m/s²`, capped at `+35 km/h` / `380 km/h` max so racing stays balanced; requires NOS installed and speed `≥ 60 km/h`). Features electric-cyan speed-streak FX, pop-up + Cooldown Dock, and pneumatic purge SFX.
- 🌪️ **Slipstream / Aerodynamic Draft Assist (Automatic in Races)**
  Hold clean alignment `5m–36m` behind a fast rival (`≥ 90 km/h`) while driving `≥ 110 km/h` for **`2.2s`** to charge the bottom draft gauge and fire a **`1.8s` Slingshot Boost** (`+4.2 m/s²`, `+8%` NOS recovery, `8s` internal cooldown) with golden wind-streak edge FX and whoosh SFX.
- 📞 **Crew Ambush — Call a Friend to Ram Target (`call_friend_ram` • `30s` Cooldown)**
  Ask *"Call my friend to ram Razor!"* — selects a random active local traffic car (`VEHICLE_AITRAFFIC`), positions it naturally ahead/beside the target on an intercept vector, rams the target for up to **`10s`**, applies a realistic impact shunt on collision, and cleanly returns control to native traffic AI on hit or timeout so the vehicle drives off and despawns naturally! Includes violet-gold HUD FX, Cooldown Dock, phone-ring SFX, and collision chime.
- 📻 **Tuned VHF `"Krekkk"` Opening + `"Kshht!"` Closing Squelch & Cockpit EQ**
  Every Crosslink transmission opens with a soft-saturated (`np.tanh`) **VHF radio crackle** tuned to a comfortable **`-19.9 dBFS`** with `8 ms` attack (clearly audible over engine roar without startling you) and closes with a crisp `"kshht!"` tail after bandpass radio EQ.
- 🎙️ **Real-Time Low-Latency Push-To-Talk (`B`)**
  Hold `B` to speak and release to listen — tactile radio beeps + an on-screen `[B] CROSSLINK LIVE` HUD pill confirm every transmission.
- 🏁 **Live Race Grid & Real Racer Names (`get_race_status`)**
  Ask *"Who's P1?"* or *"How close is P3?"* — Crosslink reads actual competitor names (e.g. `Razor`, `Bull`, `Ming`), exact meter gaps, closing speeds, and live Slipstream draft state.
- 🚔 **Smart Pursuit Escape & Native GPS Auto-Lock (`get_pursuit_and_escape_route`, `set_gps_route`, `clear_gps_route`)**
  Ask for the fastest escape route, Pursuit Breaker, or Hiding Spot. Crosslink evaluates cops, roadblocks, Heat level, and Rockport landmarks, **automatically locks NFSMW's orange GPS arrow and HUD turn bar** onto the best target, and calls out left/right turns.
- 🔧 **Opponent Car, Tire, Rim & Upgrade Scanner (`inspect_vehicles_and_tires`)**
  Inspect any opponent's car model, tire performance tier, custom rims, blown/punctured tires, and performance upgrades (Engine, Turbo, Brakes, Suspension, NOS).
- 💰 **Cash, Career Bounty & Nitro Telemetry (`get_money_and_bounty`, `get_nitro_and_car_status`)**
  Check Cash (`$`), total Bounty, Heat level, active police units, exact Nitro (`NOS %`), recharge ETA, speed, and gear without taking your eyes off traffic.
- 🎵 **Live YouTube Music Streaming with Auto-Ducking (`control_music`)**
  Say *"Play Linkin Park - In The End"* or *"Skip track"*. Streams real YouTube audio (`yt-dlp` + `ffmpeg` + `sounddevice`) and **automatically ducks music down to 22%** whenever PTT is held or Crosslink speaks! *(Also supports EA Trax mode.)*
- 🎚️ **Crash-Free Native `Options > Audio` Controls + 16 Studio Voices + Live Preview (`configure_ai_radio`, `switch_language`)**
  Built directly into NFSMW's **Options > Audio** menu (`AI Voice Radio`, `AI Voice Language`, `AI Voice Volume 0%–200%`, **16 Studio Voices** [10 Male + 6 Female], and `AI Subtitles`) with instant live sample preview — plus hands-free voice adjustment anytime!

---

## 📸 Visual Snapshots

### 🖥️ In-Game D3D9 HUD Overlay, Cooldown Dock, Slipstream Bar, GPS & Subtitles
<img src="assets/snapshots/hud-overlay-preview.png" alt="In-Game D3D9 HUD Overlay Preview" width="100%" />

### 🎚️ Native `Options > Audio` Hook, 16 Studio Voices & Instant Voice Preview
<img src="assets/snapshots/audio-options-preview.png" alt="Native Options > Audio Preview" width="100%" />

### 🧩 System Architecture (`MWVoiceBridge.asi` ↔ `5964 B SHM` ↔ `Gemini 3.8 Live`)
<img src="assets/snapshots/architecture-diagram.png" alt="MostWanted Radio Architecture Diagram" width="100%" />

---

## 🗣️ Example Voice Commands (Hold `B`)

| Intent | 🇺🇸 English Example | 🇮🇩 Indonesian Example |
| :--- | :--- | :--- |
| **ECU Hack (20s CD)** | *"Hack Razor's car and shut down his engine!"* | *"Woi AI tolong hack kendaraan Razor dan matikan mesinnya!"* |
| **Overclock Nitro (30s CD)** | *"Trigger Overclock Nitro purge now!"* | *"Aktifkan Overclock Nitro sekarang!"* |
| **Crew Ambush (30s CD)** | *"Call my friend to ram Razor!"* | *"Tolong telefon teman saya lalu tabrak si Razor!"* |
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

## 🚀 Quick Installation (Using Release v1.1.0)

### Prerequisites
1. **Need for Speed: Most Wanted (2005)** PC (`speed.exe` v1.3 recommended).
2. **Ultimate ASI Loader** (`dinput8.dll` placed in your NFSMW root folder next to `speed.exe` — available from [ThirteenAG/Ultimate-ASI-Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases)).
3. **Python 3.11+** (x64 or x86 Windows, with *"Add Python to PATH"* enabled).
4. A **Google Gemini API Key** from [Google AI Studio](https://aistudio.google.com/apikey).

### Setup Steps
1. Download **`MostWanted-Radio-v1.1.0.zip`** from the [**Latest Release (v1.1.0)**](https://github.com/Ciah-ModernGit/MostWanted-Radio/releases/tag/v1.1.0).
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
4. Open **`scripts\MWVoiceAI.ini`** in Notepad and paste your own Gemini API key (the release package ships with a blank placeholder):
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

### Run Sidecar Unit Tests (18 Tests)
```powershell
.\scripts\MWVoiceAI\.venv\Scripts\python.exe -m unittest discover -s .\scripts\MWVoiceAI -p "test_*.py" -v
```

---

## 📋 Changelog

### `v1.1.0` — Tactical Abilities, Proactive Co-Pilot & VHF Audio Overhaul
- **✨ What's New:**
  - 🤖 **Proactive Hands-Free AI Co-Pilot:** Automatic voice alerts (no `B` key) for roadblocks `< 200m` ahead, blown player tires, police chopper arrivals, and P1/P2 rival overtakes.
  - 🛑 **Enemy Vehicle ECU Hack (`hack_enemy_vehicle`):** Realistic `3s` hard-braking sabotage with crimson cyber corner FX, tactical pop-up, EMP SFX, and top-left **Cooldown Dock**.
  - ⚡ **Overclock Nitro (`overclock_nitro`):** Instant `+40%` NOS purge (`ChargeNOS`) + `2.5s` speed-capped turbo surge (`30s` CD) with cyan speed-streak FX & purge SFX.
  - 🌪️ **Slipstream / Aerodynamic Draft Assist:** Automatic race drafting (`2.2s` charge → `1.8s` Slingshot boost + `+8%` NOS) with bottom draft gauge & golden wind-streak FX.
  - 📞 **Crew Ambush (`call_friend_ram`):** Calls a random local traffic interceptor (`VEHICLE_AITRAFFIC`) to ram a named target for up to `10s`, then releases back to natural traffic AI to despawn (`30s` CD, phone + collision SFX, violet-gold HUD).
  - 🧩 Upgraded Shared Memory IPC from `5,672 B` → **`5,964 B`**, **13 Live AI Tools**, and **18/18 Unit Tests**.
- **🔧 Bug Fixes & Balance:**
  - 📻 **Fixed Inaudible VHF `"Krekkk..."` Squelch:** Replaced peak-crushing spike normalization with `np.tanh` soft saturation + `bypass_filter=True`, added crisp `"kshht!"` closing tail, and tuned open RMS down ~8.3 dB to `-19.9 dBFS` with `8 ms` attack so it sounds natural without startling players.
  - ⚖️ **Balance Tuning:** Rebalanced ECU Hack cooldown from `10s` → `20s` and added the live top-left Cooldown Dock + skill gating on Overclock Nitro & Slipstream so races remain competitive.

### `v1.0.0` — Initial Release
- Initial release of Crosslink Gemini 3.8 Live Voice Engineer, Native GPS Auto-Lock, 60 Hz Telemetry, YouTube Auto-Ducking, Native `Options > Audio` Hook (16 Voices), and D3D9 Subtitles Overlay.

---

## 🧩 Troubleshooting

- **`PROXY / NET ERR` or No Reply:** Check `ApiKey=` in `scripts\MWVoiceAI.ini` and check `scripts\MWVoiceAI\sidecar.log`. If you are on a corporate proxy or custom relay, set `BaseUrl=` in `MWVoiceAI.ini` or leave it at `https://generativelanguage.googleapis.com`.
- **Voice Too Quiet Over Engine Noise:** Open **Options > Audio > AI Voice Volume** and raise it up to **`150%`–`200%`** (completely independent from NFSMW's Master/Car SFX sliders).
- **Nothing Happens When Pressing `B`:** Ensure `dinput8.dll` (Ultimate ASI Loader) is in your NFSMW root directory and check `scripts\MWVoiceBridge.log`.

---

<div align="center">
Made with 🏁 for Rockport City racers • MIT License
</div>
