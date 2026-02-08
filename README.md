# 🛡️ TeleGuard — IoT Smart Access System

![ESP32](https://img.shields.io/badge/Device-ESP32--CAM-000000?logo=espressif\&logoColor=white)
![Telegram](https://img.shields.io/badge/Bot-Telegram-2CA5E0?logo=telegram\&logoColor=white)
![Status](https://img.shields.io/badge/Status-Completed-success)

**TeleGuard** (codename: *SUP3K*) adalah sistem keamanan pintu pintar berbasis **ESP32-CAM** yang terintegrasi dengan **Telegram Bot API** untuk notifikasi visual *real-time* dan kontrol jarak jauh.

Project ini dirancang menggunakan **Arsitektur IoT 4-Layer** agar sistem tetap aman, cepat, dan responsif.

> **Key Highlight**
> Menggunakan protokol **HTTP Multipart custom** untuk *bypass* SSL overhead sehingga pengiriman gambar hingga **2× lebih cepat** dibanding library standar.

---

## 🌟 Key Features

### 📸 Instant Visual Alert
* Foto tamu otomatis dikirim ke Telegram saat tombol bel ditekan
* Latency pengiriman < **5 detik** (bergantung jaringan WiFi)
* **Auto-Retry (3×)** jika kamera gagal mengambil gambar

### 🔓 Remote Unlocking

* Kontrol servo pintu langsung via chat Telegram
* **Inline Keyboard**: tombol **BUKA** / **TOLAK** muncul bersama foto
* **Auto-Lock**: pintu terkunci kembali otomatis setelah **5 detik**

### 🛡️ Secure & Robust

* **Software Debounce** untuk mencegah spam trigger tombol fisik
* Kredensial aman melalui file terpisah `secrets.h`
* **Auto Flash LED** untuk kondisi cahaya rendah

---

## 🏗️ IoT Architecture (4-Layer)

Implementasi sistem mengikuti standar arsitektur IoT:

1. **Perception Layer**
   ESP32-CAM (kamera), Push Button (input), Servo (aktuator)
2. **Network Layer**
   WiFi 802.11 b/g/n & Protokol HTTP/HTTPS
3. **Middleware Layer**
   Telegram Bot API Server (processing & authentication)
4. **Application Layer**
   Aplikasi Telegram (user interface)

---

## ⚙️ Wiring Diagram & Hardware

### Pin Configuration

| Komponen     | Pin ESP32-CAM | Fungsi                      |
| ------------ | ------------- | --------------------------- |
| Servo Signal | GPIO 12       | Menggerakkan pengunci pintu |
| Push Button  | GPIO 13       | Trigger bel & kamera        |
| Flash LED    | GPIO 4        | Penerangan malam            |
| Power        | 5V / GND      | Sumber daya                 |

![Wiring Diagram](assets/wiring-diagram.png)

### 🛠️ Hardware Checklist

* ESP32-CAM (AI-Thinker)
* FTDI Programmer (USB to TTL)
* Servo Motor (MG996R / SG90)
* Push Button (Tactile Switch)
* Mini Breadboard & Kabel Jumper
* Power Supply 5V 2A (recommended)

---

## 🚀 Installation & Setup

### 1️⃣ Clone Repository

```bash
git clone https://github.com/starbaudelaire/TeleGuard-IoT.git
cd TeleGuard-IoT
```

### 2️⃣ Configure Credentials

Gunakan file `secrets.h` agar kredensial tidak terekspos.

Buat file **secrets.h** sejajar dengan file `.ino`:

```cpp
#ifndef SECRETS_H
#define SECRETS_H

// WiFi Credentials
const char* SECRET_SSID = "YOUR_SSID";
const char* SECRET_PASS = "YOUR_PASSWORD";

// Telegram Bot Token (@BotFather)
String SECRET_BOT_TOKEN = "123456789:ABCdefGHIjkLmnOPQrsTuvWxyz";

// Telegram Chat ID (@userinfobot)
String SECRET_CHAT_ID = "12345678";

#endif
```

### 3️⃣ Upload Firmware

1. Buka project di **Arduino IDE** / **PlatformIO**
2. Install library berikut:

   * ESP32Servo
   * ArduinoJson
   * UniversalTelegramBot
3. Pilih board: **AI Thinker ESP32-CAM**
4. Hubungkan **GPIO 0 → GND** (Flash Mode)
5. Klik **Upload**
6. Lepas GPIO 0, lalu tekan **Reset**

---

## 📱 How to Use

### Start Bot

* Buka bot Telegram
* Kirim command:

  ```
  /start
  ```
* Bot akan membalas: **✅ SUP3K Online!**

### Tamu Datang

* Tombol fisik ditekan
* Bot mengirim foto tamu + opsi aksi

### Action Buttons

* **✅ BUKA** → Pintu terbuka (servo 90°)
* **⛔ TOLAK** → Tidak ada aksi

### Manual Commands

| Command | Fungsi                   |
| ------- | ------------------------ |
| /photo  | Ambil foto live          |
| /flash  | Nyalakan flash 1.5 detik |
| /buka   | Buka pintu manual        |

---

## 👨‍💻 Credits

Project ini dibuat sebagai **Project Akhir Mata Kuliah Internet of Things**.

* **Author**: Muhammad Bintang Alkautsar (@starbaudelaire)
* **Team Members**:
  Reynard Adimas | T.M. Kalladara Raja | Bagoes Lanang
* **Institution**: Jurusan Informatika | UPN "Veteran" Yogyakarta

---

🛠️ Feel free to fork, modify, dan explore.
Kalau mau versi lebih *industrial-grade* (MQTT, TLS, RTOS), tinggal gas upgrade 😎
