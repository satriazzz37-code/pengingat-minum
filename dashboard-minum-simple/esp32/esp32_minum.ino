/*
 * Dashboard Minum Pintar - ESP32
 * Sensor: DHT22 (Suhu & Kelembapan) + MPU6050 (Deteksi Minum) + Buzzer + LED
 * Koneksi: Otomatis ke Cloud MQTT (broker.emqx.io) tanpa IP server lokal.
 *
 * Library yang wajib diinstall di Arduino IDE:
 * 1. PubSubClient (by Nick O'Leary)
 * 2. DHT sensor library (by Adafruit) + Adafruit Unified Sensor
 */

#include <WiFi.h>
#include <Wire.h>
#include <PubSubClient.h>
#include <Preferences.h>
#include <DHT.h>
#include <math.h>

// ================= PENGATURAN WIFI & KANAL =================
const char* WIFI_SSID     = "NAMA_WIFI_ANDA";
const char* WIFI_PASSWORD = "PASSWORD_WIFI_ANDA";

// Samakan ROOM_ID ini dengan "ID Kanal Otomatis" di web dashboard
const char* ROOM_ID       = "minum-pintar-01";
const char* MQTT_BROKER   = "broker.emqx.io";
const int   MQTT_PORT     = 1883;
// ===========================================================

// ================= PENGATURAN PIN HARDWARE =================
#define DHTPIN       4        // Pin DATA DHT22
#define DHTTYPE      DHT22
#define BUZZER_PIN   18       // Pin positif Buzzer aktif/pasif
#define LED_PIN      2        // Pin LED indikator (GPIO 2 = LED bawaan ESP32)
#define SDA_PIN      21       // Pin SDA MPU6050
#define SCL_PIN      22       // Pin SCL MPU6050
// ===========================================================

// ================= PARAMETER DETEKSI MINUM ===================
const float TILT_THRESHOLD_DEG = 35.0;   // Sudut minimal dianggap sedang minum
const float TILT_RESET_DEG     = 20.0;   // Sudut kembali tegak
const unsigned long MIN_DRINK_MS      = 1200;     // Minimal botol miring (1.2 detik)
const unsigned long DRINK_COOLDOWN_MS = 5000;     // Jeda antar pencatatan minum (5 detik)
const unsigned long REMINDER_MS       = 1800000;  // Pengingat tiap 30 menit (30 * 60 * 1000)
const unsigned long PUBLISH_MS        = 3000;     // Kirim data sensor ke web tiap 3 detik
// ===========================================================

const uint8_t MPU_ADDR = 0x68;

DHT dht(DHTPIN, DHTTYPE);
WiFiClient espClient;
PubSubClient mqtt(espClient);
Preferences prefs;

String topicData;
String topicCmd;

// Status sensor & minum
float suhu = NAN;
float kelembapan = NAN;
float sudutKemiringan = 0.0;
bool sedangMiring = false;
bool mpuTersedia = false;

// Vektor gravitasi awal (kalibrasi posisi botol tegak)
float baseX = 0.0, baseY = 0.0, baseZ = 1.0;

int jumlahMinum = 0;
int totalMl = 0;
int targetMl = 2000;
int mlPerMinum = 200;
bool buzzerAktif = true;
bool pengingatAktif = false;

// Timer non-blocking
unsigned long waktuMulaiMiring = 0;
bool sudahHitungMiringIni = false;
unsigned long waktuMinumTerakhir = 0;
unsigned long waktuPublishTerakhir = 0;
unsigned long waktuReconnectTerakhir = 0;
unsigned long waktuWifiTerakhir = 0;
unsigned long waktuBeepPengingat = 0;

void bunyiBip(int ulang, int durasiMs) {
  if (!buzzerAktif) return;
  for (int i = 0; i < ulang; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    digitalWrite(LED_PIN, HIGH);
    delay(durasiMs);
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_PIN, LOW);
    if (i < ulang - 1) delay(80);
  }
}

void simpanDataLokal() {
  prefs.putInt("jml", jumlahMinum);
  prefs.putInt("total", totalMl);
  prefs.putInt("target", targetMl);
  prefs.putInt("per", mlPerMinum);
  prefs.putBool("buz", buzzerAktif);
}

void muatDataLokal() {
  jumlahMinum = prefs.getInt("jml", 0);
  totalMl     = prefs.getInt("total", 0);
  targetMl    = prefs.getInt("target", 2000);
  mlPerMinum  = prefs.getInt("per", 200);
  buzzerAktif = prefs.getBool("buz", true);
}

bool bacaAccelMPU(float &ax, float &ay, float &az) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;

  Wire.requestFrom(MPU_ADDR, (uint8_t)6, (uint8_t)true);
  if (Wire.available() < 6) return false;

  int16_t rawX = (Wire.read() << 8) | Wire.read();
  int16_t rawY = (Wire.read() << 8) | Wire.read();
  int16_t rawZ = (Wire.read() << 8) | Wire.read();

  ax = rawX / 16384.0;
  ay = rawY / 16384.0;
  az = rawZ / 16384.0;
  return true;
}

void inisialisasiMPU() {
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); // Register Power Management
  Wire.write(0x00); // Bangunkan MPU6050
  if (Wire.endTransmission(true) != 0) {
    Serial.println("[MPU6050] Tidak terdeteksi, cek kabel SDA/SCL.");
    mpuTersedia = false;
    return;
  }

  mpuTersedia = true;
  // Kalibrasi posisi tegak selama 10 sampel
  float sx = 0, sy = 0, sz = 0;
  int valid = 0;
  for (int i = 0; i < 10; i++) {
    float ax, ay, az;
    if (bacaAccelMPU(ax, ay, az)) {
      sx += ax; sy += ay; sz += az;
      valid++;
    }
    delay(30);
  }
  if (valid > 0) {
    baseX = sx / valid;
    baseY = sy / valid;
    baseZ = sz / valid;
  }
  Serial.println("[MPU6050] Siap dan terkalibrasi.");
}

float hitungSudutKemiringan() {
  if (!mpuTersedia) return 0.0;
  float ax, ay, az;
  if (!bacaAccelMPU(ax, ay, az)) return sudutKemiringan;

  float magNow = sqrt(ax * ax + ay * ay + az * az);
  float magBase = sqrt(baseX * baseX + baseY * baseY + baseZ * baseZ);
  if (magNow < 0.1 || magBase < 0.1) return 0.0;

  float dot = (ax * baseX + ay * baseY + az * baseZ) / (magNow * magBase);
  if (dot > 1.0) dot = 1.0;
  if (dot < -1.0) dot = -1.0;

  return acos(dot) * (180.0 / PI);
}

void catatMinum() {
  jumlahMinum++;
  totalMl += mlPerMinum;
  pengingatAktif = false;
  waktuMinumTerakhir = millis();
  simpanDataLokal();
  bunyiBip(1, 120);
  Serial.printf("[MINUM] Tercatat! Total: %d ml (%d kali)\n", totalMl, jumlahMinum);
}

void kirimDataKeWeb() {
  if (!mqtt.connected()) return;

  char payload[320];
  snprintf(
    payload, sizeof(payload),
    "{\"suhu\":%.1f,\"kelembapan\":%.1f,\"sudut\":%.1f,\"sedangMiring\":%s,"
    "\"jumlahMinum\":%d,\"totalMl\":%d,\"targetMl\":%d,\"mlPerMinum\":%d,"
    "\"buzzerAktif\":%s,\"pengingatAktif\":%s}",
    isnan(suhu) ? -99.0 : suhu,
    isnan(kelembapan) ? -1.0 : kelembapan,
    sudutKemiringan,
    sedangMiring ? "true" : "false",
    jumlahMinum,
    totalMl,
    targetMl,
    mlPerMinum,
    buzzerAktif ? "true" : "false",
    pengingatAktif ? "true" : "false"
  );

  // retain = true agar web langsung mendapat data terbaru saat baru dibuka
  mqtt.publish(topicData.c_str(), payload, true);
}

// Helper sederhana membaca angka dari JSON perintah web
int ambilAngkaJson(const String &json, const char* key, int defaultVal) {
  String pola = String("\"") + key + "\":";
  int idx = json.indexOf(pola);
  if (idx < 0) return defaultVal;
  int start = idx + pola.length();
  while (start < (int)json.length() && json[start] == ' ') start++;
  return json.substring(start).toInt();
}

void terimaPerintahWeb(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  Serial.println("[WEB CMD] " + msg);

  if (msg.indexOf("\"tambah\"") >= 0) {
    catatMinum();
    kirimDataKeWeb();
  } else if (msg.indexOf("\"reset\"") >= 0) {
    jumlahMinum = 0;
    totalMl = 0;
    pengingatAktif = false;
    waktuMinumTerakhir = millis();
    simpanDataLokal();
    bunyiBip(2, 70);
    kirimDataKeWeb();
  } else if (msg.indexOf("\"tes_buzzer\"") >= 0) {
    bool statusLama = buzzerAktif;
    buzzerAktif = true;
    bunyiBip(2, 150);
    buzzerAktif = statusLama;
  } else if (msg.indexOf("\"config\"") >= 0) {
    targetMl   = constrain(ambilAngkaJson(msg, "targetMl", targetMl), 500, 6000);
    mlPerMinum = constrain(ambilAngkaJson(msg, "mlPerMinum", mlPerMinum), 50, 1000);
    if (msg.indexOf("\"buzzerAktif\":false") >= 0) {
      buzzerAktif = false;
      pengingatAktif = false;
    } else if (msg.indexOf("\"buzzerAktif\":true") >= 0) {
      buzzerAktif = true;
    }
    simpanDataLokal();
    bunyiBip(1, 80);
    kirimDataKeWeb();
  }
}

void hubungkanWiFi(bool tungguAwal) {
  if (WiFi.status() == WL_CONNECTED) return;
  if (!tungguAwal && (millis() - waktuWifiTerakhir < 10000)) return;
  waktuWifiTerakhir = millis();

  Serial.print("[WiFi] Menghubungkan ke ");
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  if (tungguAwal) {
    int coba = 0;
    while (WiFi.status() != WL_CONNECTED && coba < 15) {
      delay(300);
      Serial.print(".");
      coba++;
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("[WiFi] Terhubung ke internet!");
    } else {
      Serial.println("[WiFi] Belum terhubung, lanjut cek otomatis di loop.");
    }
  }
}

void hubungkanMQTT() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (millis() - waktuReconnectTerakhir < 5000) return;
  waktuReconnectTerakhir = millis();

  String clientId = "esp32_minum_" + String((uint32_t)ESP.getEfuseMac(), HEX);
  Serial.print("[MQTT] Menghubungkan ke ");
  Serial.println(MQTT_BROKER);

  if (mqtt.connect(clientId.c_str())) {
    Serial.println("[MQTT] Terhubung otomatis!");
    mqtt.subscribe(topicCmd.c_str());
    kirimDataKeWeb();
  } else {
    Serial.print("[MQTT] Gagal, rc=");
    Serial.println(mqtt.state());
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);

  topicData = String("dashboard_minum/") + ROOM_ID + "/data";
  topicCmd  = String("dashboard_minum/") + ROOM_ID + "/cmd";

  prefs.begin("minum-v5", false);
  muatDataLokal();

  dht.begin();
  inisialisasiMPU();

  hubungkanWiFi(true);
  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setBufferSize(512);
  mqtt.setCallback(terimaPerintahWeb);

  waktuMinumTerakhir = millis();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    hubungkanWiFi(false);
  }
  hubungkanMQTT();
  mqtt.loop();

  unsigned long sekarang = millis();

  // 1. Cek kemiringan MPU6050 untuk deteksi minum otomatis
  sudutKemiringan = hitungSudutKemiringan();
  if (sudutKemiringan >= TILT_THRESHOLD_DEG) {
    if (!sedangMiring) {
      sedangMiring = true;
      waktuMulaiMiring = sekarang;
      sudahHitungMiringIni = false;
      kirimDataKeWeb();
    }
    if (!sudahHitungMiringIni &&
        (sekarang - waktuMulaiMiring >= MIN_DRINK_MS) &&
        (sekarang - waktuMinumTerakhir >= DRINK_COOLDOWN_MS)) {
      sudahHitungMiringIni = true;
      catatMinum();
      kirimDataKeWeb();
    }
  } else if (sudutKemiringan <= TILT_RESET_DEG && sedangMiring) {
    sedangMiring = false;
    sudahHitungMiringIni = false;
    kirimDataKeWeb();
  }

  // 2. Cek pengingat minum otomatis jika terlalu lama tidak minum
  if (totalMl < targetMl && (sekarang - waktuMinumTerakhir >= REMINDER_MS)) {
    if (!pengingatAktif) {
      pengingatAktif = true;
      kirimDataKeWeb();
    }
    if (sekarang - waktuBeepPengingat >= 10000) {
      waktuBeepPengingat = sekarang;
      bunyiBip(2, 100);
    }
  }

  // LED menyala saat pengingat aktif, mati saat normal
  digitalWrite(LED_PIN, pengingatAktif ? HIGH : LOW);

  // 3. Baca DHT22 & kirim status ke web tiap 3 detik
  if (sekarang - waktuPublishTerakhir >= PUBLISH_MS) {
    waktuPublishTerakhir = sekarang;
    float s = dht.readTemperature();
    float k = dht.readHumidity();
    if (!isnan(s)) suhu = s;
    if (!isnan(k)) kelembapan = k;
    kirimDataKeWeb();
  }
}
