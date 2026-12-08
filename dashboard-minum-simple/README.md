# Dashboard Rekomendasi Air Minum Harian (Versi Sederhana untuk GitHub Pages)

Versi sederhana dari proyek monitoring & rekomendasi air minum harian menggunakan **ESP32** (`DHT22`, `MPU6050`, `LED`, `Buzzer`) dan web statis **1 file (`index.html`)** yang siap langsung di-host di **GitHub Pages** tanpa server Python dan tanpa setting IP lokal.

## Fitur Utama
1. **Koneksi Otomatis Tanpa IP Lokal**:
   - Web GitHub Pages dan ESP32 terhubung otomatis melalui **Cloud MQTT (`broker.emqx.io`)** menggunakan `ROOM_ID` yang sama (`minum-pintar-01`).
2. **Perhitungan Kebutuhan Air Minum (Persamaan Yamada dkk., 2022)**:
   - Input profil pengguna (**Usia**, **Jenis Kelamin**, **Berat Badan**) + pembacaan sensor **DHT22** (suhu, kelembapan) + penghitung langkah **MPU6050** (konversi langkah → PAL dari *Ohkawara dkk., BMC Research Notes 2011*: `(8.973; 1,42)`, `(23.755; 1,74)`, `(29.588; 1,82)`).
   - Faktor air minum `0,85 × (1 - 0,20) = 0,68`, dibagi ke **6 jadwal pengingat** (`07:00, 10:00, 13:00, 16:00, 19:00, 22:00`) beserta mode uji 1 menit.
3. **Kontrol Penuh 2-Arah Web ↔ ESP32**:
   - Kontrol langsung **LED (GPIO 2)**: `ON`, `OFF`, `Auto`.
   - Kontrol langsung **Buzzer (GPIO 18)**: `ON`, `Mute (OFF)`, `Auto`, `Tes Bip`.
   - Kontrol **Pengingat**, **`+100 Langkah Uji`**, dan **`Reset Langkah (0)`**.
4. **Penghitung Langkah Histeresis & Penghalus (MPU6050)**:
   - Menggunakan penghalus EMA (`alpha = 0,25`) dan histeresis (`1,15 g` atas / `1,05 g` bawah) untuk mencegah hitung ganda, ditambah dukungan tombol uji opsional di `GPIO 15`.
5. **Pemisahan Data Simulasi & Ekspor `riwayat.csv`**:
   - Data simulasi **tidak pernah masuk** ke riwayat resmi maupun unduhan `riwayat.csv`.

---

## Struktur Folder
```text
dashboard-minum-simple/
├── index.html            # Web dashboard lengkap (HTML + CSS + JS dalam 1 file)
├── esp32/
│   └── esp32_minum.ino   # Firmware ESP32 (DHT22, MPU6050, LED, Buzzer, GPIO 15, MQTT)
├── DOKUMEN_REVISI.md     # Panduan perbaikan dokumen Word proyek PiL
└── README.md             # Panduan wiring, upload ESP32, dan GitHub Pages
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
| **LED** | Anoda (+) *(resistor 220Ω)* | GPIO 2 *(bawaan ESP32)* |
| | Katoda (-) | GND |
| **Buzzer** | Positif (+) | GPIO 18 |
| | Negatif (-) | GND |
| **Tombol Uji *(opsional)*** | Satu kaki ke GPIO 15, satu kaki ke GND | GPIO 15 |

---

## 2. Upload ke ESP32 (Arduino IDE)

1. Buka [esp32_minum.ino](esp32/esp32_minum.ino) di **Arduino IDE**.
2. Install library melalui **Library Manager**:
   - **PubSubClient** (oleh Nick O'Leary)
   - **DHT sensor library** (oleh Adafruit) + **Adafruit Unified Sensor**
3. Isi nama & password WiFi Anda di bagian atas kode (atau hotspot HP untuk akses internet):
   ```cpp
   const char* WIFI_SSID     = "NAMA_WIFI_ANDA";
   const char* WIFI_PASSWORD = "PASSWORD_WIFI_ANDA";
   const char* ROOM_ID       = "minum-pintar-01";
   ```
4. Pilih board **ESP32 Dev Module** dan port COM, lalu **Upload**.
5. Buka **Serial Monitor (115200 baud)** untuk memastikan muncul `[WiFi] Terhubung!` dan `[MQTT] Terhubung!`.

---

## 3. Upload ke GitHub & Aktifkan GitHub Pages

1. Upload seluruh isi folder `dashboard-minum-simple` ke repository GitHub Anda (pastikan `index.html` ada di root branch `main`).
2. Buka **Settings → Pages** pada repository GitHub.
3. Pilih **Deploy from a branch** → branch `main`, folder `/ (root)` → **Save**.
4. Buka URL GitHub Pages Anda. Pastikan badge di pojok kanan atas berubah menjadi **Cloud Terhubung** dan **ESP32: Terhubung**, lalu isi **Profil Pengguna** untuk mulai mencatat riwayat asli.
