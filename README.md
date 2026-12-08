# Dashboard Rekomendasi Air Minum Harian (ESP32 WiFi Langsung Tanpa MQTT)

Proyek monitoring & rekomendasi air minum harian menggunakan **ESP32** (`DHT22`, `MPU6050`, `LED`, `Buzzer`) yang terhubung **langsung melalui WiFi** tanpa broker MQTT dan tanpa perlu mencari IP Address secara manual.

## Cara Koneksi (ESP32 WiFi Langsung Tanpa MQTT)
1. **Tanpa MQTT & Tanpa Server Python**: ESP32 menjalankan **Web Server** sendiri langsung melalui WiFi.
2. **Otomatis Tanpa Ketik IP (`mDNS`)**: Setelah ESP32 tersambung ke WiFi Anda, cukup buka **`http://minum-pintar.local`** di browser laptop/HP pada WiFi yang sama (atau buka `index.html` langsung di laptop — otomatis mengarah ke `http://minum-pintar.local`).
3. **Hotspot Cadangan Otomatis**: Jika WiFi utama belum tersedia, ESP32 otomatis memancarkan WiFi `ESP32-Minum-Pintar` (buka `http://192.168.4.1`).

---

## Struktur Folder
```text
dashboard-minum-simple/
├── index.html            # Web dashboard mandiri (otomatis akses http://minum-pintar.local)
├── esp32/
│   └── esp32_minum.ino   # Firmware ESP32 (WebServer + mDNS + DHT22 + MPU6050 + LED + Buzzer)
├── DOKUMEN_REVISI.md     # Catatan perbaikan dokumen Word proyek PiL
└── README.md             # Panduan wiring & cara pakai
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
2. Install library wajib melalui **Library Manager**:
   - **DHT sensor library** (oleh Adafruit) + **Adafruit Unified Sensor**
   *(Tidak perlu PubSubClient/MQTT lagi karena `WiFi`, `WebServer`, `ESPmDNS`, `Wire`, dan `Preferences` sudah bawaan ESP32.)*
3. Isi nama & password WiFi Anda di bagian atas kode:
   ```cpp
   const char* WIFI_SSID     = "NAMA_WIFI_ANDA";
   const char* WIFI_PASSWORD = "PASSWORD_WIFI_ANDA";
   ```
4. Pilih board **ESP32 Dev Module** dan port COM, lalu **Upload**.
5. Buka **Serial Monitor (115200 baud)** untuk memastikan muncul:
   `[WEB] Buka otomatis di browser: http://minum-pintar.local`

---

## 3. Cara Membuka Dashboard

- **Paling Praktis (Langsung dari ESP32)**: Pastikan laptop/HP satu WiFi dengan ESP32, lalu buka **`http://minum-pintar.local`** di browser.
- **Dari File Laptop**: Klik 2 kali [index.html](index.html) — akan otomatis membaca data dari `http://minum-pintar.local`.
- **Catatan GitHub Pages (`https://`)**: Browser modern memblokir halaman `https://` yang mengakses HTTP lokal ESP32 (*Mixed Content*), jadi untuk kontrol alat langsung gunakan `http://minum-pintar.local` atau `index.html` lokal. Repository GitHub tetap menyimpan seluruh kode proyek.
