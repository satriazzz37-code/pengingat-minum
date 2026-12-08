/*
 * Sistem Rekomendasi Air Minum Harian - Firmware ESP32 (Versi Sederhana Tanpa IP Lokal)
 * Sensor & Aktuator:
 * - DHT22 (Suhu & Kelembapan) -> GPIO 4
 * - MPU6050 (Penghitung Langkah dengan penghalus EMA + histeresis 1.15g / 1.05g) -> SDA 21, SCL 22
 * - LED Indikator -> GPIO 2 (bawaan ESP32)
 * - Buzzer -> GPIO 18
 * - Tombol Uji Langkah (Opsional) -> GPIO 15 (ke GND)
 *
 * Koneksi: Otomatis ke Web GitHub Pages via Cloud MQTT (broker.emqx.io), tanpa IP server lokal.
 *
 * Library wajib di Arduino IDE:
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
#define DHTPIN        4
#define DHTTYPE       DHT22
#define SDA_PIN       21
#define SCL_PIN       22
#define LED_PIN       2
#define BUZZER_PIN    18
#define BTN_TEST_PIN  15     // Tombol uji opsional (hubungkan ke GND saat ditekan)
// ===========================================================

// ============= PARAMETER PENGHITUNG LANGKAH ================
const float EMA_ALPHA         = 0.25;   // Penghalus sinyal akselerometer
const float STEP_HIGH_G       = 1.15;   // Ambang atas histeresis (g)
const float STEP_LOW_G        = 1.05;   // Ambang bawah histeresis (g)
const unsigned long STEP_COOLDOWN_MS = 300; // Jeda minimal antar langkah
const unsigned long PUBLISH_MS       = 3000; // Kirim data ke web tiap 3 detik
// ===========================================================

const uint8_t MPU_ADDR = 0x68;

DHT dht(DHTPIN, DHTTYPE);
WiFiClient espClient;
PubSubClient mqtt(espClient);
Preferences prefs;

String topicData;
String topicCmd;

// Data sensor
float suhu = NAN;
float kelembapan = NAN;
float magHalus = 1.0;
bool mpuTersedia = false;
bool sedangLangkah = false;
unsigned long langkahTotal = 0;

// Status kontrol aktuator dari web:
// modeLed: 0 = auto (kedip saat pengingat/langkah), 1 = paksa ON, 2 = paksa OFF
int modeLed = 0;
// modeBuzzer: 0 = auto (bunyi saat pengingat), 1 = paksa ON, 2 = paksa OFF (mute)
int modeBuzzer = 0;
bool pengingatAktif = false;

// Timer non-blocking
unsigned long waktuLangkahTerakhir = 0;
unsigned long waktuPublishTerakhir = 0;
unsigned long waktuReconnectMqtt = 0;
unsigned long waktuReconnectWifi = 0;
unsigned long waktuKedipLed = 0;
bool kondisiKedip = false;
unsigned long waktuBipAkhir = 0;
unsigned long ledPulseUntil = 0;
unsigned long buzzerPulseUntil = 0;

// Debounce tombol uji GPIO 15
int lastBtnState = HIGH;
unsigned long lastBtnTime = 0;

void simpanLangkah() {
  prefs.putULong("langkah", langkahTotal);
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
  Wire.write(0x6B);
  Wire.write(0x00);
  if (Wire.endTransmission(true) != 0) {
    Serial.println("[MPU6050] Tidak terdeteksi (cek SDA=21, SCL=22).");
    mpuTersedia = false;
    return;
  }
  mpuTersedia = true;
  Serial.println("[MPU6050] Siap dengan penghalus EMA + histeresis (1.15g / 1.05g).");
}

void kirimDataKeWeb() {
  if (!mqtt.connected()) return;

  const char* ledStr = (modeLed == 1) ? "on" : (modeLed == 2 ? "off" : "auto");
  const char* buzStr = (modeBuzzer == 1) ? "on" : (modeBuzzer == 2 ? "off" : "auto");

  char payload[320];
  snprintf(
    payload, sizeof(payload),
    "{\"suhu\":%.1f,\"kelembapan\":%.1f,\"langkahTotal\":%lu,\"magG\":%.2f,"
    "\"mpuTersedia\":%s,\"ledMode\":\"%s\",\"buzzerMode\":\"%s\",\"pengingatAktif\":%s}",
    isnan(suhu) ? -99.0 : suhu,
    isnan(kelembapan) ? -1.0 : kelembapan,
    langkahTotal,
    magHalus,
    mpuTersedia ? "true" : "false",
    ledStr,
    buzStr,
    pengingatAktif ? "true" : "false"
  );

  mqtt.publish(topicData.c_str(), payload, true);
}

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

  if (msg.indexOf("\"aksi\":\"led\"") >= 0) {
    if (msg.indexOf("\"on\"") >= 0) {
      modeLed = 1;
    } else if (msg.indexOf("\"off\"") >= 0) {
      modeLed = 2;
    } else {
      modeLed = 0;
    }
    kirimDataKeWeb();
  } else if (msg.indexOf("\"aksi\":\"buzzer\"") >= 0) {
    if (msg.indexOf("\"on\"") >= 0) {
      modeBuzzer = 1;
    } else if (msg.indexOf("\"off\"") >= 0) {
      modeBuzzer = 2;
      pengingatAktif = false;
    } else if (msg.indexOf("\"bip\"") >= 0) {
      buzzerPulseUntil = millis() + 250;
      ledPulseUntil = millis() + 250;
    } else {
      modeBuzzer = 0;
    }
    kirimDataKeWeb();
  } else if (msg.indexOf("\"aksi\":\"pengingat\"") >= 0) {
    pengingatAktif = true;
    buzzerPulseUntil = millis() + 300;
    kirimDataKeWeb();
  } else if (msg.indexOf("\"aksi\":\"stop_pengingat\"") >= 0) {
    pengingatAktif = false;
    if (modeBuzzer == 1) modeBuzzer = 0;
    kirimDataKeWeb();
  } else if (msg.indexOf("\"aksi\":\"tambah_langkah\"") >= 0) {
    int tambah = constrain(ambilAngkaJson(msg, "jumlah", 100), 1, 5000);
    langkahTotal += tambah;
    simpanLangkah();
    ledPulseUntil = millis() + 120;
    kirimDataKeWeb();
  } else if (msg.indexOf("\"aksi\":\"reset_langkah\"") >= 0) {
    langkahTotal = 0;
    pengingatAktif = false;
    simpanLangkah();
    buzzerPulseUntil = millis() + 120;
    kirimDataKeWeb();
  }
}

void hubungkanWiFi(bool tungguAwal) {
  if (WiFi.status() == WL_CONNECTED) return;
  if (!tungguAwal && (millis() - waktuReconnectWifi < 10000)) return;
  waktuReconnectWifi = millis();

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
      Serial.println("[WiFi] Terhubung! Siap koneksi ke Cloud MQTT.");
    } else {
      Serial.println("[WiFi] Belum terhubung, akan dicoba otomatis di background.");
    }
  }
}

void hubungkanMQTT() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (millis() - waktuReconnectMqtt < 5000) return;
  waktuReconnectMqtt = millis();

  String clientId = "esp32_minum_" + String((uint32_t)ESP.getEfuseMac(), HEX);
  Serial.print("[MQTT] Menghubungkan ke ");
  Serial.println(MQTT_BROKER);

  if (mqtt.connect(clientId.c_str())) {
    Serial.println("[MQTT] Terhubung! Menunggu perintah dari web pada: " + topicCmd);
    mqtt.subscribe(topicCmd.c_str());
    kirimDataKeWeb();
  } else {
    Serial.print("[MQTT] Gagal konek, rc=");
    Serial.println(mqtt.state());
  }
}

void updateAktuator(unsigned long sekarang) {
  // Update timer kedip untuk mode pengingat
  if (sekarang - waktuKedipLed >= 450) {
    waktuKedipLed = sekarang;
    kondisiKedip = !kondisiKedip;
  }

  // Kendali LED (GPIO 2)
  bool ledState = LOW;
  if (modeLed == 1) {
    ledState = HIGH;
  } else if (modeLed == 2) {
    ledState = LOW;
  } else {
    // Mode Auto: kedip saat pengingat aktif, atau pulse singkat saat langkah/tes
    if (pengingatAktif) {
      ledState = kondisiKedip ? HIGH : LOW;
    } else if (sekarang < ledPulseUntil) {
      ledState = HIGH;
    }
  }
  digitalWrite(LED_PIN, ledState);

  // Kendali Buzzer (GPIO 18)
  bool buzState = LOW;
  if (modeBuzzer == 1) {
    buzState = HIGH;
  } else if (modeBuzzer == 2) {
    buzState = LOW;
  } else {
    if (sekarang < buzzerPulseUntil) {
      buzState = HIGH;
    } else if (pengingatAktif && (sekarang - waktuBipAkhir >= 5000)) {
      waktuBipAkhir = sekarang;
      buzzerPulseUntil = sekarang + 180;
      buzState = HIGH;
    }
  }
  digitalWrite(BUZZER_PIN, buzState);
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BTN_TEST_PIN, INPUT_PULLUP);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  topicData = String("dashboard_minum/") + ROOM_ID + "/data";
  topicCmd  = String("dashboard_minum/") + ROOM_ID + "/cmd";

  prefs.begin("minum-v5", false);
  langkahTotal = prefs.getULong("langkah", 0);

  dht.begin();
  inisialisasiMPU();

  hubungkanWiFi(true);
  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setBufferSize(512);
  mqtt.setCallback(terimaPerintahWeb);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    hubungkanWiFi(false);
  }
  hubungkanMQTT();
  mqtt.loop();

  unsigned long sekarang = millis();

  // 1. Penghitung langkah MPU6050 dengan penghalus EMA + histeresis (1.15g / 1.05g)
  if (mpuTersedia) {
    float ax, ay, az;
    if (bacaAccelMPU(ax, ay, az)) {
      float mag = sqrt(ax * ax + ay * ay + az * az);
      magHalus = (EMA_ALPHA * mag) + ((1.0 - EMA_ALPHA) * magHalus);

      if (!sedangLangkah && magHalus >= STEP_HIGH_G &&
          (sekarang - waktuLangkahTerakhir >= STEP_COOLDOWN_MS)) {
        sedangLangkah = true;
        langkahTotal++;
        waktuLangkahTerakhir = sekarang;
        ledPulseUntil = sekarang + 80;
        simpanLangkah();
        kirimDataKeWeb();
      } else if (sedangLangkah && magHalus <= STEP_LOW_G) {
        sedangLangkah = false;
      }
    }
  }

  // 2. Tombol uji langkah opsional pada GPIO 15
  int reading = digitalRead(BTN_TEST_PIN);
  if (reading == LOW && lastBtnState == HIGH && (sekarang - lastBtnTime > 250)) {
    lastBtnTime = sekarang;
    langkahTotal += 50;
    ledPulseUntil = sekarang + 120;
    simpanLangkah();
    kirimDataKeWeb();
    Serial.printf("[TOMBOL GPIO15] +50 langkah uji -> total %lu\n", langkahTotal);
  }
  lastBtnState = reading;

  // 3. Perbarui LED & Buzzer non-blocking
  updateAktuator(sekarang);

  // 4. Baca DHT22 & kirim data terbaru tiap 3 detik
  if (sekarang - waktuPublishTerakhir >= PUBLISH_MS) {
    waktuPublishTerakhir = sekarang;
    float s = dht.readTemperature();
    float k = dht.readHumidity();
    if (!isnan(s)) suhu = s;
    if (!isnan(k)) kelembapan = k;
    kirimDataKeWeb();
  }
}
