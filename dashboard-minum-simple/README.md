# Dashboard Minum Pintar (Versi Sederhana)

Proyek monitoring hidrasi sederhana menggunakan **ESP32** (`DHT22`, `MPU6050`, `Buzzer`, `LED`) dan web statis yang dapat langsung di-host di **GitHub Pages** tanpa setting IP lokal.

## Cara Kerja Koneksi (Tanpa IP Lokal)
- **ESP32** dan **Web GitHub Pages** sama-sama terhubung otomatis melalui **Cloud MQTT (`broker.emqx.io`)**.
- Tidak perlu mengetik atau mencari IP Address lokal ESP32.
- Cukup pastikan `ROOM_ID` di kode ESP32 sama dengan **ID Kanal Otomatis** di web (default: `minum-pintar-01`).

---

## Struktur Folder
```text
dashboard-minum-simple/
├── index.html            # Halaman utama web (siap untuk GitHub Pages)
├── style.css             # Desain dashboard responsif
├── app.js                # Koneksi MQTT WebSocket & logika dashboard
├── esp32/
│   └── esp32_minum.ino   # Program ESP32 (DHT22, MPU6050, Buzzer, LED, MQTT)
└── README.md             # Panduan proyek
```

---

## 1. Wiring / Rangkaian Pin ESP32

| Komponen | Pin Komponen | Pin ESP32 |
|---|---|---|
| **DHT22** | VCC | 3.3V |
| | DATA | GPIO 4 |
| | GND | GND |
| **MPU6050** | VCC | 3.3V |
| | GND | GND |
| | SDA | GPIO 21 |
| | SCL | GPIO 22 |
| **Buzzer** | Positif (+) | GPIO 18 |
| | Negatif (-) | GND |
| **LED** | Anoda (+) *(lewat resistor 220Ω)* | GPIO 2 *(bawaan ESP32)* |
| | Katoda (-) | GND |

*(Semua pin dapat diubah di bagian atas file `esp32/esp32_minum.ino`.)*

---

## 2. Pengaturan & Upload ke ESP32 (Arduino IDE)

1. Buka file `esp32/esp32_minum.ino` di **Arduino IDE**.
2. Install library berikut melalui **Library Manager** (`Sketch -> Include Library -> Manage Libraries`):
   - **PubSubClient** (oleh Nick O'Leary)
   - **DHT sensor library** (oleh Adafruit) — klik *Install all* jika diminta memasang *Adafruit Unified Sensor*.
3. Ubah bagian WiFi di atas kode:
   ```cpp
   const char* WIFI_SSID     = "NAMA_WIFI_ANDA";
   const char* WIFI_PASSWORD = "PASSWORD_WIFI_ANDA";
   const char* ROOM_ID       = "minum-pintar-01"; // Ubah agar unik jika perlu
   ```
4. Pilih board **ESP32 Dev Module** dan port COM yang sesuai, lalu klik **Upload**.
5. Saat ESP32 menyala, letakkan botol/gelas dalam posisi **tegak** selama 1–2 detik pertama agar MPU6050 mengkalibrasi sudut `0°` secara otomatis.

---

## 3. Cara Upload ke GitHub & Aktifkan GitHub Pages

1. Buat repository baru di GitHub (misalnya `dashboard-minum`).
2. Upload seluruh isi folder `dashboard-minum-simple` ke repository tersebut (pastikan `index.html`, `style.css`, `app.js`, dan folder `esp32/` berada di root branch `main`).
3. Di halaman repository GitHub, buka **Settings -> Pages**.
4. Pada bagian **Build and deployment -> Source**, pilih **Deploy from a branch**.
5. Pada **Branch**, pilih `main` dan folder `/ (root)`, lalu klik **Save**.
6. Tunggu 1–2 menit hingga muncul link website (contoh: `https://username.github.io/dashboard-minum/`).
7. Buka link tersebut — web akan langsung terhubung otomatis ke ESP32 Anda.
