<div align="center">

<img src="assets/snapshots/hero-banner.png" alt="MostWanted Radio — Crosslink AI Co-Pilot Banner" width="100%" />

# 🏎️ MostWanted Radio (`Crosslink` AI) 📻

**Mod Radio AI Race Engineer Real-Time, Pemandu Rute GPS Otomatis & Streaming Musik YouTube untuk _Need for Speed: Most Wanted (2005)_**

[![NFSMW 2005](https://img.shields.io/badge/Game-NFS%20Most%20Wanted%20(2005)-ff9900?style=for-the-badge&logo=ea&logoColor=white)](https://github.com/Ciah-ModernGit/MostWanted-Radio)
[![Gemini 3.8 Live](https://img.shields.io/badge/AI-Gemini%203.8%20Live-00d4ff?style=for-the-badge&logo=googlegemini&logoColor=white)](https://ai.google.dev/)
[![Architecture](https://img.shields.io/badge/Stack-C%2B%2B17%20x86%20ASI%20%2B%20Python%203.11%2B-1e293b?style=for-the-badge)](https://github.com/Ciah-ModernGit/MostWanted-Radio)
[![Release](https://img.shields.io/badge/Release-v1.0.0-22c55e?style=for-the-badge&logo=github)](https://github.com/Ciah-ModernGit/MostWanted-Radio/releases/tag/v1.0.0)
[![License](https://img.shields.io/badge/License-MIT-a855f7?style=for-the-badge)](LICENSE)

<br/>

🌐 **Bahasa / Language:** &nbsp; [**`🇺🇸 English (README.md)`**](README.md) &nbsp;|&nbsp; **`🇮🇩 Bahasa Indonesia (Saat Ini)`**

</div>

---

## 🔥 Apa Itu MostWanted Radio?

**MostWanted Radio** menghadirkan **Crosslink** — seorang _race engineer_ & pengawas taktis profesional — langsung ke dalam radio kokpit mobilmu di **_Need for Speed: Most Wanted (2005)_**.

Cukup tahan tombol **Push-To-Talk (`B`)** sambil melaju 280+ km/jam di jalanan Rockport City dan berbicara langsung pakai **Bahasa Indonesia** maupun **English**. Plugin C++17 `.asi` (`MWVoiceBridge.asi`) membaca memori game secara langsung (**60 Hz**) lewat **Shared Memory 5.672-byte**, menghubungkannya ke **Gemini 3.8 Live** secara real-time, **mengunci panah GPS oranye game** ke jalur kabur terbaik, memutar **musik YouTube asli** yang otomatis mengecil saat radio berbicara, serta menampilkan **subtitle & HUD overlay Direct3D 9** langsung di layar.

---

## ✨ Fitur-Fitur Unggulan

- 📻 **Efek Suara Khas Radio VHF `"Krekkk"` & Filter Kokpit**
  Setiap kali AI mulai menjawab, terdengar efek suara statis radio **`"krekkk..."`** (115 ms static crackle + transient tombol mic) sebelum suara Crosslink masuk melalui filter EQ radio agar terasa nyata di dalam kabin mobil balap.
- 🎙️ **Push-To-Talk (`B`) Real-Time + Indikator HUD Langsung**
  Tahan tombol `B` untuk bicara dan lepas untuk mendengarkan. Dilengkapi bunyi bip radio + pill indikator `[B] CROSSLINK LIVE` di pojok layar agar kamu selalu tahu mic aktif.
- 🏁 **Info Posisi Balapan & Nama Asli Lawan (`get_race_status`)**
  Tanya *"Siapa P1 sekarang?"* atau *"Lawan belakang berapa meter?"* — AI membacakan **nama asli pembalap** (misal `Razor`, `Bull`, `Ming`, bukan sekadar "Rival 1"), jarak meter persis, dan status apakah mereka mendekat atau menjauh.
- 🚔 **Rute Kabur Polisi Cerdas + Kunci GPS Otomatis (`get_pursuit_and_escape_route`)**
  Sedang dikejar polisi? Minta rute kabur tercepat, *Pursuit Breaker*, atau *Hiding Spot*. Crosslink membaca posisi polisi, *roadblock*, dan level Heat secara live, lalu **otomatis mengunci panah GPS oranye game serta bar arah belok** (`BELOK KIRI / KANAN / LURUS`) supaya kamu tidak pernah nyasar!
- 🔧 **Pemindai Mobil, Ban, Velg & Upgrade Lawan (`inspect_vehicles_and_tires`)**
  Bisa cek merek/model mobil lawan atau mobilmu sendiri, tier performa ban, nama velg (*rims*), status ban pecah/bocor, serta upgrade Mesin, Turbo, Rem, Suspensi, dan NOS.
- 💰 **Cek Duit, Bounty, Heat & Nitro (`get_money_and_bounty`, `get_nitro_and_car_status`)**
  Tanya jumlah Cash (`$`), total Bounty, level Heat, jumlah polisi aktif, persentase Nitro (`NOS %`), estimasi detik pengisian ulang, kecepatan, dan gigi mobil tanpa mengalihkan pandangan dari jalan.
- 🎵 **Putar Musik YouTube Asli dengan Auto-Ducking (`control_music`)**
  Minta langsung pakai suara: *"Putar lagu Linkin Park In The End"*, *"Skip lagu"*, *"Pause"*, atau *"Kecilkan musik"*. Crosslink memutar **audio YouTube asli** (`yt-dlp` + `ffmpeg` + `sounddevice`) dan **otomatis mengecilkan volume lagu ke 22%** setiap kali kamu menekan `B` atau Crosslink sedang berbicara! *(Bisa juga dipakai untuk EA Trax bawaan game.)*
- 🎚️ **Terintegrasi di Menu `Options > Audio` + 16 Model Suara + Live Preview**
  Langsung atur di dalam menu **Options > Audio** game tanpa crash:
  - `AI Voice Radio` (`Off / On`)
  - `AI Voice Language` (`Indonesia / English`)
  - `AI Voice Volume` (`0%` – `200%` terpisah dari suara mesin mobil yang berisik!)
  - `AI Voice Model` (**16 Suara Studio**: 10 Pria + 6 Wanita)
  - `AI Subtitles` (`Off / On`)
  - Saat mengganti **Volume** atau **Model Suara**, Crosslink langsung berbicara ***"Saya siap membantu"*** (*"Ready to assist"*) agar kamu langsung tahu volume dan karakter suaranya pas atau tidak!
- 💬 **Subtitle Direct3D 9 & Kontrol Pengaturan Lewat Suara (`configure_ai_radio`, `switch_language`)**
  Subtitle muncul rapi di tengah-bawah layar, banner lagu YouTube di kanan-atas, dan arah belok GPS di tengah-atas. Kamu bisa bilang *"Tolong kecilkan suara radio karena cukup mengganggu"* atau *"Matikan subtitle"* langsung pakai suara!

---

## 📸 Snapshot Tampilan & Arsitektur

### 🖥️ Tampilan HUD Direct3D 9 In-Game (PTT, Arah GPS, Banner YouTube & Subtitle)
<img src="assets/snapshots/hud-overlay-preview.png" alt="Preview HUD Overlay Direct3D 9" width="100%" />

### 🎚️ Menu `Options > Audio` In-Game, 16 Model Suara & Live Preview *"Saya siap membantu"*
<img src="assets/snapshots/audio-options-preview.png" alt="Preview Menu Options > Audio" width="100%" />

### 🧩 Diagram Arsitektur (`MWVoiceBridge.asi` ↔ `5672 B SHM` ↔ `Gemini 3.8 Live`)
<img src="assets/snapshots/architecture-diagram.png" alt="Diagram Arsitektur MostWanted Radio" width="100%" />

---

## 🗣️ Contoh Perintah Suara (Tahan `B`)

| Kebutuhan | 🇮🇩 Contoh Bahasa Indonesia | 🇺🇸 Contoh English |
| :--- | :--- | :--- |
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

## 🚀 Cara Instalasi Cepat (Pakai Release v1.0.0)

### Persiapan
1. **Need for Speed: Most Wanted (2005)** PC (`speed.exe` disarankan v1.3).
2. **Ultimate ASI Loader** (`dinput8.dll` diletakkan di folder utama NFSMW sejajar `speed.exe` — unduh dari [ThirteenAG/Ultimate-ASI-Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases)).
3. **Python 3.11+** untuk Windows (pastikan centang **"Add Python to PATH"** saat instalasi).
4. **Google Gemini API Key** gratis/berbayar dari [Google AI Studio](https://aistudio.google.com/apikey).

### Langkah Pemasangan
1. Unduh **`MostWanted-Radio-v1.0.0.zip`** dari halaman [**Latest Release**](https://github.com/Ciah-ModernGit/MostWanted-Radio/releases/tag/v1.0.0).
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
4. Buka **`scripts\MWVoiceAI.ini`** dengan Notepad lalu isi API Key kamu:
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

### Menjalankan Unit Test Sidecar (14 Test)
```powershell
.\scripts\MWVoiceAI\.venv\Scripts\python.exe -m unittest discover -s .\scripts\MWVoiceAI -p "test_*.py" -v
```

---

## 🧩 Solusi Masalah Umum

- **Muncul `PROXY / NET ERR` atau AI Tidak Menjawab:** Periksa kembali `ApiKey=` di `scripts\MWVoiceAI.ini` dan cek log error di `scripts\MWVoiceAI\sidecar.log`. Pastikan `BaseUrl=https://generativelanguage.googleapis.com` jika tidak memakai proxy khusus.
- **Suara AI Kalah Keras oleh Suara Mesin Mobil:** Masuk ke **Options > Audio > AI Voice Volume**, lalu naikkan ke **`150%`–`200%`** (volume ini terpisah dari volume mesin game).
- **Tombol `B` Tidak Merespons:** Pastikan `dinput8.dll` (Ultimate ASI Loader) ada di folder utama NFSMW dan cek isi `scripts\MWVoiceBridge.log`.

---

<div align="center">
Dibuat dengan 🏁 untuk para pembalap Rockport City • Lisensi MIT
</div>
