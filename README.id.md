<div align="center">

<img src="assets/snapshots/hero-banner.png" alt="MostWanted Radio — Crosslink AI Co-Pilot Banner" width="100%" />

# 🏎️ MostWanted Radio (`Crosslink` AI) 📻

**Mod Radio AI Race Engineer Real-Time, Co-Pilot Proaktif, Sabotase ECU, Crew Ambush & Streaming Musik YouTube untuk _Need for Speed: Most Wanted (2005)_**

[![NFSMW 2005](https://img.shields.io/badge/Game-NFS%20Most%20Wanted%20(2005)-ff9900?style=for-the-badge&logo=ea&logoColor=white)](https://github.com/Ciah-ModernGit/MostWanted-Radio)
[![Gemini 3.8 Live](https://img.shields.io/badge/AI-Gemini%203.8%20Live-00d4ff?style=for-the-badge&logo=googlegemini&logoColor=white)](https://ai.google.dev/)
[![Architecture](https://img.shields.io/badge/Stack-C%2B%2B17%20x86%20ASI%20%2B%20Python%203.11%2B-1e293b?style=for-the-badge)](https://github.com/Ciah-ModernGit/MostWanted-Radio)
[![Release](https://img.shields.io/badge/Release-v1.1.0-22c55e?style=for-the-badge&logo=github)](https://github.com/Ciah-ModernGit/MostWanted-Radio/releases/tag/v1.1.0)
[![License](https://img.shields.io/badge/License-MIT-a855f7?style=for-the-badge)](LICENSE)

<br/>

🌐 **Bahasa / Language:** &nbsp; [**`🇺🇸 English (README.md)`**](README.md) &nbsp;|&nbsp; **`🇮🇩 Bahasa Indonesia (Saat Ini)`**

</div>

---

## 🔥 Apa Itu MostWanted Radio?

**MostWanted Radio** menghadirkan **Crosslink** — seorang _race engineer_, pengawas taktis proaktif & *hacker* jalanan — langsung ke dalam radio kokpit mobilmu di **_Need for Speed: Most Wanted (2005)_**.

Cukup tahan tombol **Push-To-Talk (`B`)** sambil melaju 280+ km/jam di jalanan Rockport City dan berbicara langsung pakai **Bahasa Indonesia** maupun **English** — atau biarkan **Co-Pilot Proaktif** memberi peringatan kilat otomatis tanpa perlu menekan tombol! Plugin C++17 `.asi` (`MWVoiceBridge.asi`) membaca & menulis memori game secara langsung (**60 Hz**) lewat **Shared Memory 5.964-byte**, menghubungkannya ke **Gemini 3.8 Live** dengan **13 Tool AI Live**, mengunci **panah GPS oranye game**, meretas ECU lawan, memicu **Overclock Nitro**, menyedot angin **Slipstream**, memanggil **Crew Ambush** (*telefon teman untuk menabrak lawan*), memutar **musik YouTube asli** dengan *auto-ducking*, serta merender **efek taktis, bar Cooldown & subtitle Direct3D 9** langsung di layar.

---

## ✨ Fitur-Fitur Unggulan

- 🤖 **AI Co-Pilot Proaktif (Otomatis Tanpa Tekan `B`)**
  Crosslink otomatis menyala lewat radio (`"Krekkk..."`) saat kondisi darurat — aman saat *pause* dan anti-*spam*:
  - 🚧 **Peringatan Roadblock:** Otomatis lapor saat *roadblock* polisi muncul `< 200m` di depan jalurmu (`14s` CD).
  - 💥 **Ban Pecah / Bocor:** Peringatan instan begitu ban mobilmu pecah kena paku atau kerusakan (`6s` CD).
  - 🚁 **Helikopter Polisi Tiba:** Langsung mengingatkan saat helikopter ikut mengejar di Heat tinggi (`30s` CD).
  - 🏁 **Lawan Menyalip P1/P2:** Menyebutkan nama asli lawan yang baru menyalipmu ke P1 atau P2 (`12s` CD).
- 🛑 **Hack ECU Kendaraan Lawan (`hack_enemy_vehicle` • Cooldown `20s`)**
  Perintahkan *"Woi AI tolong hack kendaraan Razor dan matikan mesinnya!"* — memaksa mobil target **ngerem mendadak secara realistis selama 3 detik** (`ForceStopOn` + deselerasi halus `22.0 m/s²`, bukan berhenti beku seketika). Lengkap dengan efek sudut HUD merah-siber, notifikasi pop-up, **Cooldown Dock** di kiri atas (`ECU HACK CD` → `ECU HACK SIAP!`), dan efek suara EMP.
- ⚡ **Overclock Nitro / Instant Cooling Purge (`overclock_nitro` • Cooldown `30s`)**
  Mengisi instan **`+40%` NOS** (`IEngine::ChargeNOS`) disusul dorongan turbo terkontrol selama **2,5 detik** (`+5.5 m/s²`, dibatasi `+35 km/jam` dan maksimal `380 km/jam` agar tetap seimbang; butuh mobil ber-NOS & kecepatan `≥ 60 km/jam`). Dilengkapi efek garis kecepatan cyan-elektrik, pop-up + Cooldown Dock, dan SFX *purge* turbo.
- 🌪️ **Slipstream / Aerodynamic Draft Assist (Otomatis Saat Balapan)**
  Buntuti lawan cepat (`≥ 90 km/jam`) pada jarak `5m–36m` saat melaju `≥ 110 km/jam` selama **`2,2 detik`** untuk mengisi penuh *bar draft* bawah lalu memicu **Slingshot Boost 1,8 detik** (`+4.2 m/s²`, bonus **`+8%` NOS**, cooldown `8s`) dengan efek angin keemasan di tepi layar dan SFX *whoosh*.
- 📞 **Crew Ambush — Telefon Teman Tabrak Target (`call_friend_ram` • Cooldown `30s`)**
  Bilang *"Tolong telefon teman saya lalu tabrak si Razor!"* — memilih mobil lalu-lintas acak (`VEHICLE_AITRAFFIC`) di sekitar lokasi, menempatkannya secara alami di depan/samping lawan untuk memotong jalur dan menabrak selama maksimal **10 detik**, lalu mengembalikan kendali ke AI lalu-lintas bawaan begitu tabrakan terjadi atau waktu habis agar mobilnya menghilang alami! Lengkap dengan SFX telepon berdering + bunyi benturan serta HUD ungu-emas & Cooldown Dock.
- 📻 **Efek Radio VHF `"Krekkk..."` Pembuka & `"Kshht!"` Penutup yang Sudah Ditala**
  Transmisi dibuka efek statis VHF bersaturasi halus (`np.tanh`) dengan volume nyaman **`-19.9 dBFS`** (*attack* `8 ms`) agar terdengar jelas di atas suara mesin tanpa bikin kaget, lalu ditutup bunyi `"kshht!"` melewati filter EQ radio kokpit.
- 🎙️ **Push-To-Talk (`B`) Real-Time + Indikator HUD Langsung**
  Tahan tombol `B` untuk bicara dan lepas untuk mendengarkan. Bunyi bip radio + pill indikator `[B] CROSSLINK LIVE` di pojok layar memastikan mic aktif.
- 🏁 **Info Posisi Balapan & Nama Asli Lawan (`get_race_status`)**
  Tanya *"Siapa P1 sekarang?"* atau *"Lawan belakang berapa meter?"* — AI membacakan nama asli pembalap (`Razor`, `Bull`, `Ming`, dll.), jarak meter persis, kecepatan mendekat, dan status *Slipstream*.
- 🚔 **Rute Kabur Polisi Cerdas + Kunci GPS Otomatis (`get_pursuit_and_escape_route`, `set_gps_route`, `clear_gps_route`)**
  Sedang dikejar polisi? Crosslink membaca polisi, *roadblock*, dan level Heat secara live, lalu **otomatis mengunci panah GPS oranye game serta bar arah belok** menuju *Pursuit Breaker* atau *Hiding Spot* terbaik.
- 🔧 **Pemindai Mobil, Ban, Velg & Upgrade Lawan (`inspect_vehicles_and_tires`)**
  Cek model mobil, tier ban, nama velg, ban pecah/bocor, dan level *upgrade* Mesin, Turbo, Rem, Suspensi, serta NOS milik lawan atau mobilmu sendiri.
- 💰 **Cek Duit, Bounty, Heat & Nitro (`get_money_and_bounty`, `get_nitro_and_car_status`)**
  Cek Cash (`$`), Bounty, Heat, jumlah unit polisi, persentase Nitro (`NOS %`), estimasi penuh, kecepatan, dan gigi tanpa alihkan pandangan dari jalan.
- 🎵 **Putar Musik YouTube Asli dengan Auto-Ducking (`control_music`)**
  Bilang *"Putar lagu Linkin Park In The End"* atau *"Skip lagu"*. Crosslink memutar audio YouTube asli dan **otomatis mengecilkan volume lagu ke 22%** setiap kali tombol `B` ditahan atau Crosslink berbicara! *(Mendukung EA Trax juga.)*
- 🎚️ **Terintegrasi di Menu `Options > Audio` + 16 Model Suara + Live Preview (`configure_ai_radio`, `switch_language`)**
  Atur langsung di menu **Options > Audio** game tanpa crash (`AI Voice Radio`, `AI Voice Language`, `AI Voice Volume 0%–200%`, **16 Suara Studio** [10 Pria + 6 Wanita], `AI Subtitles`) lengkap dengan *live sample preview* maupun perintah suara langsung!

---

## 📸 Snapshot Tampilan & Arsitektur

### 🖥️ Tampilan HUD Direct3D 9 In-Game (PTT, Cooldown Dock, Slipstream, GPS & Subtitle)
<img src="assets/snapshots/hud-overlay-preview.png" alt="Preview HUD Overlay Direct3D 9" width="100%" />

### 🎚️ Menu `Options > Audio` In-Game, 16 Model Suara & Live Preview *"Saya siap membantu"*
<img src="assets/snapshots/audio-options-preview.png" alt="Preview Menu Options > Audio" width="100%" />

### 🧩 Diagram Arsitektur (`MWVoiceBridge.asi` ↔ `5964 B SHM` ↔ `Gemini 3.8 Live`)
<img src="assets/snapshots/architecture-diagram.png" alt="Diagram Arsitektur MostWanted Radio" width="100%" />

---

## 🗣️ Contoh Perintah Suara (Tahan `B`)

| Kebutuhan | 🇮🇩 Contoh Bahasa Indonesia | 🇺🇸 Contoh English |
| :--- | :--- | :--- |
| **ECU Hack (20s CD)** | *"Woi AI tolong hack kendaraan Razor dan matikan mesinnya!"* | *"Hack Razor's car and shut down his engine!"* |
| **Overclock Nitro (30s CD)** | *"Aktifkan Overclock Nitro sekarang!"* | *"Trigger Overclock Nitro purge now!"* |
| **Crew Ambush (30s CD)** | *"Tolong telefon teman saya lalu tabrak si Razor!"* | *"Call my friend to ram Razor!"* |
| **Cek P1 & Jarak** | *"Siapa P1 sekarang dan jarak musuh di belakang berapa meter?"* | *"Who is P1 right now and how far is the car behind?"* |
| **Kabur & Kunci GPS** | *"Cariin rute kabur tercepat atau Pursuit Breaker terdekat!"* | *"Find the fastest escape route and lock GPS!"* |
| **Cek Mobil & Ban** | *"Lawan di P1 pakai mobil apa, bannya tier apa, ada yang bocor gak?"* | *"What car and tires is the leader running?"* |
| **Duit, Bounty & NOS** | *"Cek duit, bounty sekarang, sama Nitro udah penuh belum?"* | *"Check my cash, bounty, and Nitro percentage."* |
| **Musik YouTube** | *"Setel musik Linkin Park In The End dari YouTube dong!"* | *"Play Styles of Beyond Nine Thou from YouTube!"* |
| **Atur Radio & Subtitle** | *"Tolong kecilkan suara radio karena agak mengganggu, matikan subtitle."* | *"Lower AI radio volume 30% and turn subtitles off."* |
| **Ganti Bahasa** | *"Ganti bahasa ke English."* | *"Switch radio language to Indonesia."* |

---

## 🎙️ Daftar 16 Model Suara Studio

Ke-16 suara studio Gemini Live bisa dipilih langsung dari menu **`Options > Audio > AI Voice Model`** (atau lewat `VoiceEn` / `VoiceId` di `scripts/MWVoiceAI.ini`) lengkap dengan *live preview*:

| Suara Pria (10) | Karakter | Suara Wanita (6) | Karakter |
| :--- | :--- | :--- | :--- |
| **`Charon`** _(Default)_ | Pria • Profesional & Tegas | **`Kore`** | Wanita • Tegas & Jelas |
| **`Orus`** | Pria • Berwibawa & Berat | **`Aoede`** | Wanita • Lembut & Halus |
| **`Fenrir`** | Pria • Berani & Bertenaga | **`Zephyr`** | Wanita • Cerah & Ringan |
| **`Puck`** | Pria • Santai & Responsif | **`Gacrux`** | Wanita • Dewasa & Stabil |
| **`Alnilam`** | Pria • Berat & Dalam | **`Sulafat`** | Wanita • Hangat & Ramah |
| **`Sadaltager`** | Pria • Tenang & Taktis | **`Leda`** | Wanita • Muda & Energik |
| **`Iapetus`** | Pria • Artikulasi Jernih | | |
| **`Rasalgethi`** | Pria • Singkat & Padat | | |
| **`Algenib`** | Pria • Berat Serak Klasik | | |
| **`Schedar`** | Pria • Stabil & Terukur | | |

---

## 🚀 Cara Instalasi Cepat (Pakai Release v1.1.0)

### Persiapan
1. **Need for Speed: Most Wanted (2005)** PC (`speed.exe` disarankan v1.3).
2. **Ultimate ASI Loader** (`dinput8.dll` diletakkan di folder utama NFSMW sejajar `speed.exe` — unduh dari [ThirteenAG/Ultimate-ASI-Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases)).
3. **Python 3.11+** untuk Windows (pastikan centang **"Add Python to PATH"** saat instalasi).
4. **Google Gemini API Key** gratis/berbayar dari [Google AI Studio](https://aistudio.google.com/apikey).

### Langkah Pemasangan
1. Unduh **`MostWanted-Radio-v1.1.0.zip`** dari halaman [**Latest Release (v1.1.0)**](https://github.com/Ciah-ModernGit/MostWanted-Radio/releases/tag/v1.1.0).
2. Ekstrak seluruh isi ZIP ke **folder utama NFSMW** kamu (sehingga `MWVoiceBridge.asi`, `MWVoiceAI.ini`, dan folder `MWVoiceAI\` masuk ke `<NFSMW>\scripts\`):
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
3. Jalankan **`scripts\MWVoiceAI\install_deps.bat`** (klik dua kali) untuk otomatis membuat `.venv` dan menginstal `google-genai`, `numpy`, `sounddevice`, `yt-dlp`, serta `imageio-ffmpeg`.
4. Buka **`scripts\MWVoiceAI.ini`** dengan Notepad lalu isi API Key kamu (paket release sengaja dikosongkan demi keamanan):
   ```ini
   ApiKey=YOUR_GEMINI_API_KEY_HERE
   ```
   *(Atau simpan di environment variable Windows `GEMINI_API_KEY`.)*
5. Jalankan **`speed.exe`** — sidecar AI otomatis menyala di latar belakang! Tahan **`B`** kapan saja saat Free Roam, Race, atau Pursuit untuk berbicara dengan Crosslink.

---

## 🛠️ Build dari Source & Unit Test

### Build `MWVoiceBridge.asi` (C++17 x86)
Membutuhkan **Visual Studio 2022 / Build Tools** dengan komponen 32-bit x86 (`vcvars32.bat`):
```bat
src\MWVoiceBridge\build.bat
```
Output kompilasi langsung tersimpan ke `scripts\MWVoiceBridge.asi`.

### Menjalankan Unit Test Sidecar (18 Test)
```powershell
.\scripts\MWVoiceAI\.venv\Scripts\python.exe -m unittest discover -s .\scripts\MWVoiceAI -p "test_*.py" -v
```

---

## 📋 Catatan Pembaruan (Changelog)

### `v1.1.0` — Fitur Taktis Baru, Co-Pilot Proaktif & Perbaikan Audio Radio
- **✨ Fitur Baru (Updates):**
  - 🤖 **AI Co-Pilot Proaktif (Tanpa Tombol `B`):** Peringatan radio otomatis saat ada *roadblock* `< 200m` di depan, ban pecah/bocor, helikopter polisi tiba, atau lawan menyalip di posisi P1/P2.
  - 🛑 **Hack ECU Lawan (`hack_enemy_vehicle`):** Membuat target ngerem mendadak selama 3 detik secara realistis, lengkap dengan efek HUD merah-siber, pop-up, suara EMP, dan **Cooldown Dock** kiri atas.
  - ⚡ **Overclock Nitro (`overclock_nitro`):** Isi instan `+40%` NOS (`ChargeNOS`) + dorongan turbo terkontrol 2,5 detik (`30s` CD) dengan efek cyan-elektrik & suara *purge*.
  - 🌪️ **Slipstream / Draft Assist:** Otomatis mengisi bar *draft* saat membuntuti lawan (`2,2s`) lalu memicu *Slingshot Boost* `1,8s` + `+8%` NOS dengan efek angin keemasan.
  - 📞 **Crew Ambush (`call_friend_ram`):** Memanggil mobil lalu-lintas acak (`VEHICLE_AITRAFFIC`) untuk memotong jalur dan menabrak target hingga 10 detik lalu kembali ke AI lalu-lintas alami (`30s` CD, suara dering telepon & benturan, HUD ungu-emas).
  - 🧩 Peningkatan Shared Memory IPC (`5.672 B` → **`5.964 B`**), **13 Tool AI Live**, dan **18/18 Unit Test**.
- **🔧 Perbaikan & Penyeimbangan (Fixes & Balance):**
  - 📻 **Perbaikan Suara `"Krekkk..."` yang Sempat Hilang & Terlalu Kencang:** Mengganti *peak normalization* yang menenggelamkan sinyal statis dengan saturasi halus `np.tanh` + `bypass_filter=True`, menambah bunyi `"kshht!"` penutup, lalu menurunkan volume ~8,3 dB ke `-19.9 dBFS` (*attack* `8 ms`) agar nyaman dan tidak mengagetkan.
  - ⚖️ **Penyeimbangan Gameplay:** Cooldown Hack ECU dinaikkan dari `10 detik` → `20 detik` dilengkapi *live Cooldown Dock*, ditambah syarat kecepatan/NOS untuk Overclock Nitro & Slipstream agar balapan tetap menantang.

### `v1.0.0` — Rilis Awal
- Rilis perdana Crosslink Gemini 3.8 Live Voice Engineer, Kunci GPS Otomatis, Telemetri 60 Hz, Musik YouTube Auto-Ducking, Menu `Options > Audio` (16 Suara), dan Subtitle D3D9.

---

## 🧩 Solusi Masalah Umum

- **Muncul `PROXY / NET ERR` atau AI Tidak Menjawab:** Periksa kembali `ApiKey=` di `scripts\MWVoiceAI.ini` dan cek log error di `scripts\MWVoiceAI\sidecar.log`. Pastikan `BaseUrl=https://generativelanguage.googleapis.com` jika tidak memakai proxy khusus.
- **Suara AI Kalah Keras oleh Suara Mesin Mobil:** Masuk ke **Options > Audio > AI Voice Volume**, lalu naikkan ke **`150%`–`200%`** (volume ini terpisah dari volume mesin game).
- **Tombol `B` Tidak Merespons:** Pastikan `dinput8.dll` (Ultimate ASI Loader) ada di folder utama NFSMW dan cek isi `scripts\MWVoiceBridge.log`.

---

<div align="center">
Dibuat dengan 🏁 untuk para pembalap Rockport City • Lisensi MIT
</div>
