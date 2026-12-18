/*!
 * Firmware Sentra — ESP32-DevKit V1
 * Perangkat : dev_jalan
 * Sektor    : Jalan + Umum
 *
 * ------------------------------------------------------------------
 * ALUR KERJA
 * ------------------------------------------------------------------
 * 1. Saat boot, firmware menyiapkan pin, servo palang, dan channel.
 * 2. Tiap SAMPLE_FAST_MS sensor tepuk dan sensor getaran dibaca.
 * 3. Lampu lalu lintas berjalan sendiri mengikuti durasi tiap fase.
 *    Palang mengikuti fase lampu: hijau membuka, merah dan kuning
 *    menutup. Tepukan memaksa lampu langsung ke fase merah.
 * 4. Nilai tiap channel diringkas per jendela (v, avg, min, max, n).
 * 5. Tiap SEND_INTERVAL_MS, satu POST /api/telemetry dikirim berisi
 *    seluruh channel perangkat ini.
 * 6. Kejadian kritis (tepukan, getaran) dikirim segera tanpa menunggu
 *    jendela.
 * 7. Respons POST berisi daftar perintah. Perintah dieksekusi, lalu ID-nya
 *    di-ack pada paket telemetri berikutnya.
 * 8. Semua otomasi berjalan di perangkat. WiFi atau server mati tidak
 *    mematikan otomasi; hanya pengiriman data yang tertunda.
 *
 * ------------------------------------------------------------------
 * MAU MENGUBAH APA?
 * ------------------------------------------------------------------
 * - Derajat servo, durasi lampu, level HIGH/LOW keluaran, ambang sensor:
 *   lihat BAGIAN 1 — PENGATURAN di bawah. Semua nilai yang boleh
 *   diotak-atik ada di situ.
 * - Nomor pin: lihat BAGIAN 2 — PETA PIN.
 * - WiFi, alamat server, kredensial perangkat: lihat config.h.
 *
 * Library yang dipakai: hanya ESP32 core. Servo digerakkan lewat LEDC
 * bawaan core, bukan library ESP32Servo.
 */

#if __has_include("config.h")
#include "config.h"
#else
#error "config.h belum ada. Salin config.h.example menjadi config.h lalu isi WiFi dan kredensial perangkat."
#endif

#include <Arduino.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>

// ============================================================
// BAGIAN 1 — PENGATURAN
// Semua nilai yang wajar diubah ada di sini. Setelah mengubah,
// cukup upload ulang; tidak ada yang perlu diubah di server.
// ============================================================

// ------------------------------------------------------------
// 1.1 WAKTU
// ------------------------------------------------------------
const uint32_t SAMPLE_FAST_MS = 1000;    // sensor getaran; tepuk memakai interrupt
const uint32_t SEND_INTERVAL_MS = 10000; // jeda antar paket telemetri
const uint32_t SEQ_SAVE_EVERY = 30;      // simpan seq ke NVS tiap 30 paket
const uint32_t SEQ_BOOT_GAP = 40;        // lompatan seq saat boot
const uint32_t MIN_SEND_GAP_MS = 500;    // jeda minimum antar percobaan POST
const uint32_t WIFI_RETRY_MS = 5000;     // jeda percobaan sambung ulang WiFi

// ------------------------------------------------------------
// 1.2 SERVO PALANG
// Ubah derajat di sini bila palang berputar ke arah yang salah
// atau tidak sampai menutup penuh.
// ------------------------------------------------------------
const uint16_t SERVO_MIN_US = 500;   // pulsa untuk 0 derajat
const uint16_t SERVO_MAX_US = 2400;  // pulsa untuk 180 derajat

const uint8_t BARRIER_CLOSED_DEG = 0; // palang menutup jalan
const uint8_t BARRIER_OPEN_DEG = 90;  // palang membuka jalan

// ------------------------------------------------------------
// 1.3 LAMPU LALU LINTAS
// ------------------------------------------------------------
// Satu modul 5 V 8 mm dengan 4 pin: R, Y, G, GND (common-cathode, tanpa VCC),
// bukan tiga LED terpisah. Pin R/Y/G dihubungkan ke GPIO 25/26/27 dan GND modul
// ke GND board, jadi modul menyala aktif-HIGH. Ubah ke LOW bila memakai modul
// common-anode (yang punya pin VCC).
const uint32_t RYG_RED_MS = 15000;    // lama fase merah
const uint32_t RYG_YELLOW_MS = 5000;  // lama fase kuning
const uint32_t RYG_GREEN_MS = 15000;  // lama fase hijau
const uint32_t LIGHT_OVERRIDE_MS = 60000; // lama override fase dari dashboard

const uint8_t RYG_RED_ACTIVE_LEVEL = HIGH;
const uint8_t RYG_YELLOW_ACTIVE_LEVEL = HIGH;
const uint8_t RYG_GREEN_ACTIVE_LEVEL = HIGH;

// ------------------------------------------------------------
// 1.4 PALANG PINTU
// Palang mengikuti fase lampu lewat syncBarrierWithLight(), kecuali
// saat override manual dari dashboard masih berlaku.
// ------------------------------------------------------------
const uint32_t BARRIER_MANUAL_HOLD_MS = 60000; // override manual 60 detik
const uint32_t CLAP_DEBOUNCE_MS = 1000;        // abaikan tepukan beruntun
const uint32_t CLAP_REFRACTORY_MS = 10000;     // jeda minimum antar paksa merah

// ------------------------------------------------------------
// 1.5 LEVEL AKTIF SENSOR
// true  = modul memberi level LOW saat kejadian terdeteksi
// false = modul memberi level HIGH saat kejadian terdeteksi
// ------------------------------------------------------------
// KY-037 tidak memakai konstanta level aktif: firmware memicu tepukan
// dari perubahan level DO (interrupt CHANGE), sehingga polaritas modul
// yang berbeda-beda tidak berpengaruh.
const bool VIBRATION_ACTIVE_LOW = false;

// ------------------------------------------------------------
// 1.6 GETARAN
// ------------------------------------------------------------
const uint32_t VIBRATION_REFRACTORY_MS = 5000;  // jeda minimum antar laporan
const uint32_t VIBRATION_QUIET_MS = 10000;      // tenang sebelum kembali aman
const uint32_t STATUS_OVERRIDE_MS = 60000;      // override status dari dashboard 60 detik

// ------------------------------------------------------------
// 1.7 PROTOKOL (biasanya tidak perlu diubah)
// ------------------------------------------------------------
const uint8_t MAX_COMMANDS = 10;
const uint8_t MAX_ACKS = 16;
const uint32_t MIN_WINDOW_MS = 1000;
const uint32_t MAX_WINDOW_MS = 3600000UL;
const uint8_t MAX_SLOTS = 8;

// ============================================================
// BAGIAN 2 — PETA PIN
// GPIO 6 sampai 11 dipakai flash internal sehingga tidak boleh
// dipakai. GPIO 34 dan 35 hanya bisa menjadi masukan.
// ============================================================

const uint8_t PIN_BARRIER = 13;   // servo palang
const uint8_t PIN_CLAP = 34;      // KY-037 DO
const uint8_t PIN_RED = 25;
const uint8_t PIN_YELLOW = 26;
const uint8_t PIN_GREEN = 27;
const uint8_t PIN_VIBRATION = 35; // SW-420 DO

// ============================================================
// BAGIAN 3 — TIPE DATA
// ============================================================

/** Jenis nilai channel, mengikuti metadata `kind` pada API. */
enum SlotKind : uint8_t {
  SLOT_NUMBER,  // sensor angka: v, avg, min, max, n
  SLOT_BOOL,    // aktuator boolean: v true/false
  SLOT_STATUS,  // status string: v "<enum>"
  SLOT_EVENT,   // event: event "<teks>"
};

/** Fase lampu lalu lintas Sektor Jalan. */
enum RygState : uint8_t { RYG_RED, RYG_YELLOW, RYG_GREEN };

/** Satu channel beserta akumulator jendelanya. */
struct Slot {
  const char* name;
  SlotKind kind;
  double sum;
  float vmin;
  float vmax;
  float last;
  uint32_t n;
  bool b;
  char text[34];
  char overrideText[34];
  uint32_t overrideUntil;
};

/** Satu perintah dari respons telemetri. */
struct Command {
  String id;
  String type;
  String channel;
  String onAt;
  String offAt;
  String valueText;
  bool hasValue;
  bool value;
  Command() : hasValue(false), value(false) {}
};

/** Indeks channel. Urutan harus sama dengan urutan addSlot(). */
enum : uint8_t {
  J_LAMPU_RYG,
  J_PALANG,
  J_TEPUK,
  U_GEMPA,
  U_STATUS_GEMPA,
  SLOT_TOTAL
};

// ============================================================
// BAGIAN 4 — UTILITAS UMUM
// ============================================================

#if SENTRA_DEBUG
#define LOGF(...) Serial.printf(__VA_ARGS__)
#else
#define LOGF(...) \
  do {            \
  } while (0)
#endif

Preferences prefs;
WiFiClientSecure netTls;
WiFiClient netPlain;
uint32_t seq = 0;
uint32_t sendsSinceSave = 0;
uint32_t windowStart = 0;
uint32_t lastAttemptAt = 0;

Slot slots[MAX_SLOTS];
uint8_t slotCount = 0;

bool flushTelemetry();

/**
 * Menulis satu keluaran digital sesuai level aktif perangkatnya.
 *
 * @param pin         - nomor GPIO.
 * @param activeLevel - HIGH atau LOW saat perangkat harus menyala.
 * @param on          - true bila perangkat harus menyala.
 */
void writeOutput(uint8_t pin, uint8_t activeLevel, bool on) {
  digitalWrite(pin, on ? activeLevel : (activeLevel == HIGH ? LOW : HIGH));
}

/** True bila millis() masih berada di dalam masa tahan sebuah timestamp. */
bool heldUntil(uint32_t until) {
  return static_cast<int32_t>(until - millis()) > 0;
}

// ------------------------------------------------------------
// Penggerak servo di atas LEDC 50 Hz
// ------------------------------------------------------------

/** Periode PWM servo (50 Hz) dan resolusi LEDC 14 bit. */
const uint32_t SERVO_PERIOD_US = 20000;
const uint32_t SERVO_DUTY_MAX = 16384;

/**
 * Penggerak servo sederhana.
 *
 * Library ESP32Servo 3.2.1 belum kompatibel dengan ESP32 core 4.0.0
 * (header driver/mcpwm.h sudah dipindahkan), sehingga servo digerakkan
 * langsung lewat LEDC bawaan core.
 */
class ServoOut {
 public:
  /**
   * Memasang pin servo lalu memarkannya pada 0 derajat.
   *
   * @param pin - GPIO yang mengeluarkan sinyal PWM.
   */
  void attach(uint8_t pin) {
    pin_ = pin;
    ledcAttach(pin_, 50, 14);
    write(0);
  }

  /**
   * Menggerakkan servo ke sudut tertentu.
   *
   * @param degrees - 0 sampai 180 derajat; nilai di luar rentang dipotong.
   */
  void write(uint8_t degrees) {
    if (pin_ == 0xFF) return;
    if (degrees > 180) degrees = 180;
    uint32_t pulse =
        SERVO_MIN_US + (static_cast<uint32_t>(SERVO_MAX_US - SERVO_MIN_US) * degrees) / 180UL;
    ledcWrite(pin_, (pulse * SERVO_DUTY_MAX) / SERVO_PERIOD_US);
  }

 private:
  uint8_t pin_ = 0xFF;
};

// ============================================================
// BAGIAN 5 — PENGELOLA CHANNEL
// ============================================================

/**
 * Mendaftarkan satu channel. Urutan pemanggilan menentukan indeks
 * yang dipakai enum pada BAGIAN 3.
 *
 * @param name - nama channel, mis. "V0".
 * @param kind - jenis nilai channel.
 */
void addSlot(const char* name, SlotKind kind) {
  if (slotCount >= MAX_SLOTS) return;
  Slot& slot = slots[slotCount++];
  slot.name = name;
  slot.kind = kind;
  slot.sum = 0;
  slot.vmin = 0;
  slot.vmax = 0;
  slot.last = 0;
  slot.n = 0;
  slot.b = false;
  slot.text[0] = '\0';
  slot.overrideText[0] = '\0';
  slot.overrideUntil = 0;
}

/** Mencari indeks slot dari nama channel, atau -1 bila tidak ada. */
int findSlot(const String& name) {
  for (uint8_t i = 0; i < slotCount; i++) {
    if (name == slots[i].name) return static_cast<int>(i);
  }
  return -1;
}

/** Menetapkan nilai channel boolean. */
void setBool(uint8_t index, bool value) {
  if (index >= slotCount || slots[index].kind != SLOT_BOOL) return;
  slots[index].b = value;
}

/** Menetapkan nilai channel status; teks lebih dari 32 karakter dipotong. */
void setStatus(uint8_t index, const char* value) {
  if (index >= slotCount || slots[index].kind != SLOT_STATUS) return;
  strncpy(slots[index].text, value, sizeof(slots[index].text) - 1);
  slots[index].text[sizeof(slots[index].text) - 1] = '\0';
}

/** Nilai status yang dikirim: override dashboard bila masih berlaku. */
const char* effectiveStatusText(const Slot& slot) {
  if (slot.overrideUntil != 0 && heldUntil(slot.overrideUntil) &&
      slot.overrideText[0] != '\0') {
    return slot.overrideText;
  }
  return slot.text;
}

/**
 * Memaksa nilai status channel selama durasi tertentu. Nilai otomatis tetap
 * diperbarui lewat setStatus() sehingga pulih sendiri saat override berakhir.
 */
bool forceStatus(uint8_t index, const char* value, uint32_t holdMs) {
  if (index >= slotCount || slots[index].kind != SLOT_STATUS) return false;
  if (value == nullptr || value[0] == '\0') return false;
  Slot& slot = slots[index];
  strncpy(slot.overrideText, value, sizeof(slot.overrideText) - 1);
  slot.overrideText[sizeof(slot.overrideText) - 1] = '\0';
  slot.overrideUntil = holdMs > 0 ? millis() + holdMs : 0;
  return true;
}

/** Menghapus override status sehingga nilai otomatis langsung dipakai. */
void clearStatusOverride(uint8_t index) {
  if (index >= slotCount || slots[index].kind != SLOT_STATUS) return;
  slots[index].overrideUntil = 0;
  slots[index].overrideText[0] = '\0';
}

/** Menandai satu kejadian; dikirim pada paket berikutnya lalu dihapus. */
void setEvent(uint8_t index, const char* value) {
  if (index >= slotCount || slots[index].kind != SLOT_EVENT) return;
  strncpy(slots[index].text, value, sizeof(slots[index].text) - 1);
  slots[index].text[sizeof(slots[index].text) - 1] = '\0';
}

// ============================================================
// BAGIAN 6 — PEMBACA JSON RINGAN
// Firmware tidak memakai ArduinoJson agar tidak menambah library.
// ============================================================

/** Melewati spasi, tab, dan baris baru. */
void skipWhitespace(const String& text, int& index) {
  int length = static_cast<int>(text.length());
  while (index < length) {
    char c = text[index];
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      index++;
      continue;
    }
    break;
  }
}

/**
 * Mencari penutup yang berpasangan dengan pembuka pada openIndex.
 * Tanda kutip di dalam teks dilewati agar kurung di dalam string tidak dihitung.
 *
 * @returns posisi penutup, atau -1 bila tidak ditemukan.
 */
int findMatching(const String& text, int openIndex) {
  int length = static_cast<int>(text.length());
  if (openIndex < 0 || openIndex >= length) return -1;
  char open = text[openIndex];
  char close = (open == '{') ? '}' : ']';
  int depth = 0;
  bool inString = false;
  bool escaped = false;

  for (int i = openIndex; i < length; i++) {
    char c = text[i];
    if (inString) {
      if (escaped) {
        escaped = false;
      } else if (c == '\\') {
        escaped = true;
      } else if (c == '"') {
        inString = false;
      }
      continue;
    }
    if (c == '"') {
      inString = true;
      continue;
    }
    if (c == open) {
      depth++;
    } else if (c == close) {
      depth--;
      if (depth == 0) return i;
    }
  }
  return -1;
}

/** Membaca satu string JSON mulai dari tanda kutip pembuka. */
bool readJsonString(const String& text, int& index, String& out) {
  int length = static_cast<int>(text.length());
  if (index >= length || text[index] != '"') return false;
  out = "";
  index++;
  bool escaped = false;

  while (index < length) {
    char c = text[index++];
    if (escaped) {
      out += c;
      escaped = false;
      continue;
    }
    if (c == '\\') {
      escaped = true;
      continue;
    }
    if (c == '"') return true;
    out += c;
  }
  return false;
}

/** Mengambil nilai string untuk sebuah key. */
bool jsonGetString(const String& text, const char* key, String& out) {
  String pattern = String("\"") + key + "\"";
  int keyIndex = text.indexOf(pattern);
  if (keyIndex < 0) return false;
  int index = keyIndex + static_cast<int>(pattern.length());
  skipWhitespace(text, index);
  if (index >= static_cast<int>(text.length()) || text[index] != ':') return false;
  index++;
  skipWhitespace(text, index);
  return readJsonString(text, index, out);
}

/** Mengambil nilai boolean untuk sebuah key. */
bool jsonGetBool(const String& text, const char* key, bool& out) {
  String pattern = String("\"") + key + "\"";
  int keyIndex = text.indexOf(pattern);
  if (keyIndex < 0) return false;
  int index = keyIndex + static_cast<int>(pattern.length());
  skipWhitespace(text, index);
  if (index >= static_cast<int>(text.length()) || text[index] != ':') return false;
  index++;
  skipWhitespace(text, index);
  if (text.startsWith("true", static_cast<unsigned int>(index))) {
    out = true;
    return true;
  }
  if (text.startsWith("false", static_cast<unsigned int>(index))) {
    out = false;
    return true;
  }
  return false;
}

/**
 * Mengurai array `commands` pada respons telemetri.
 *
 * @returns jumlah perintah yang terbaca.
 */
uint8_t parseCommands(const String& body, Command* out, uint8_t max) {
  int keyIndex = body.indexOf("\"commands\"");
  if (keyIndex < 0) return 0;
  int arrayIndex = body.indexOf('[', keyIndex);
  if (arrayIndex < 0) return 0;
  int arrayEnd = findMatching(body, arrayIndex);
  if (arrayEnd < 0) return 0;

  uint8_t count = 0;
  int index = arrayIndex + 1;

  while (index < arrayEnd && count < max) {
    skipWhitespace(body, index);
    if (index >= arrayEnd) break;
    if (body[index] != '{') {
      index++;
      continue;
    }
    int objectEnd = findMatching(body, index);
    if (objectEnd < 0) break;

    String object = body.substring(index, objectEnd + 1);
    Command command;
    jsonGetString(object, "id", command.id);
    jsonGetString(object, "type", command.type);

    int paramsKey = object.indexOf("\"params\"");
    if (paramsKey >= 0) {
      int paramsStart = object.indexOf('{', paramsKey);
      if (paramsStart >= 0) {
        int paramsEnd = findMatching(object, paramsStart);
        if (paramsEnd > paramsStart) {
          String params = object.substring(paramsStart, paramsEnd + 1);
          jsonGetString(params, "channel", command.channel);
          jsonGetString(params, "on_at", command.onAt);
          jsonGetString(params, "off_at", command.offAt);
          jsonGetString(params, "value", command.valueText);
          command.hasValue = jsonGetBool(params, "value", command.value);
        }
      }
    }

    if (command.id.length() > 0 && command.type.length() > 0) {
      out[count++] = command;
    }
    index = objectEnd + 1;
  }

  return count;
}

// ============================================================
// BAGIAN 7 — KONEKSI DAN PENGIRIMAN
// ============================================================

/** Menyambung ulang WiFi tanpa memblokir loop. */
void ensureWifi() {
  static bool wasConnected = false;
  if (WiFi.status() == WL_CONNECTED) {
    if (!wasConnected) {
      wasConnected = true;
      LOGF("[wifi] tersambung, IP %s\n", WiFi.localIP().toString().c_str());
    }
    return;
  }
  if (wasConnected) {
    wasConnected = false;
    LOGF("[wifi] terputus, mencoba menyambung ulang\n");
  }
  static uint32_t lastTryAt = 0;
  if (lastTryAt != 0 && millis() - lastTryAt < WIFI_RETRY_MS) return;
  lastTryAt = millis();
  LOGF("[wifi] menyambung ke %s\n", WIFI_SSID);
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

#if SENTRA_USE_TLS
// Server NTP bawaan bila config.h belum mendefinisikannya.
#ifndef NTP_SERVER_1
#define NTP_SERVER_1 "pool.ntp.org"
#endif
#ifndef NTP_SERVER_2
#define NTP_SERVER_2 "time.google.com"
#endif

/** True bila waktu sudah tersinkron dan layak dipakai verifikasi TLS. */
bool timeSynced() {
  return time(nullptr) > 1700000000;
}

/** Meminta sinkronisasi waktu NTP selama belum tersinkron. */
void ensureTime() {
  static bool wasSynced = false;
  if (timeSynced()) {
    if (!wasSynced) {
      wasSynced = true;
      LOGF("[waktu] NTP tersinkron (epoch %ld)\n", static_cast<long>(time(nullptr)));
    }
    return;
  }
  wasSynced = false;
  static uint32_t lastTryAt = 0;
  if (lastTryAt != 0 && millis() - lastTryAt < 5000) return;
  lastTryAt = millis();
  LOGF("[waktu] meminta sinkronisasi NTP\n");
  configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
}
#endif

/** Menyusun URL endpoint telemetri. */
String telemetryUrl() {
  String url;
#if SENTRA_USE_TLS
  url = "https://";
#else
  url = "http://";
#endif
  url += SENTRA_HOST;
  url += ":";
  url += String(SENTRA_PORT);
  url += SENTRA_PATH;
  return url;
}

/**
 * Mengirim satu paket telemetri.
 *
 * @returns kode status HTTP, atau nilai negatif bila koneksi gagal.
 */
int postTelemetry(const String& body, String& response) {
  HTTPClient http;

#if SENTRA_USE_TLS
  http.begin(netTls, telemetryUrl());
#else
  http.begin(netPlain, telemetryUrl());
#endif

  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("x-device-id", DEVICE_ID);
  http.addHeader("x-dashboard-id", ID_DASHBOARD);
  http.addHeader("x-device-secret", DASHBOARD_SECRET_KEY);

  int code = http.POST(body);
  if (code > 0) response = http.getString();
  http.end();
  return code;
}

/** True bila channel ini ikut dikirim pada paket sekarang. */
bool shouldSend(uint8_t index) {
  const Slot& slot = slots[index];
  switch (slot.kind) {
    case SLOT_NUMBER:
      return slot.n > 0;
    case SLOT_BOOL:
      return true;
    case SLOT_STATUS:
    case SLOT_EVENT:
      return slot.text[0] != '\0';
  }
  return false;
}

/** Menyusun potongan JSON untuk satu channel. */
void appendSlot(String& out, const Slot& slot) {
  out += '"';
  out += slot.name;
  out += "\":";

  switch (slot.kind) {
    case SLOT_NUMBER: {
      float average = slot.n > 0 ? static_cast<float>(slot.sum / slot.n) : slot.last;
      out += "{\"v\":";
      out += String(slot.last, 2);
      out += ",\"avg\":";
      out += String(average, 2);
      out += ",\"min\":";
      out += String(slot.vmin, 2);
      out += ",\"max\":";
      out += String(slot.vmax, 2);
      out += ",\"n\":";
      out += String(static_cast<unsigned long>(slot.n));
      out += '}';
      break;
    }
    case SLOT_BOOL:
      out += slot.b ? "{\"v\":true}" : "{\"v\":false}";
      break;
    case SLOT_STATUS:
      out += "{\"v\":\"";
      out += effectiveStatusText(slot);
      out += "\"}";
      break;
    case SLOT_EVENT:
      out += "{\"event\":\"";
      out += slot.text;
      out += "\"}";
      break;
  }
}

/** Menyusun seluruh JSON telemetri. */
String buildTelemetry(uint32_t currentSeq, uint32_t windowMs, const String& acksJson) {
  String out;
  out.reserve(768);
  out += "{\"device_id\":\"";
  out += DEVICE_ID;
  out += "\",\"seq\":";
  out += String(currentSeq);
  out += ",\"window_ms\":";
  out += String(windowMs);
  out += ",\"channels\":{";

  bool first = true;
  for (uint8_t i = 0; i < slotCount; i++) {
    if (!shouldSend(i)) continue;
    if (!first) out += ',';
    first = false;
    appendSlot(out, slots[i]);
  }

  out += '}';
  if (acksJson.length() > 0) {
    out += ",\"acks\":";
    out += acksJson;
  }
  out += '}';
  return out;
}

// ============================================================
// BAGIAN 8 — SEKTOR JALAN
// ============================================================

ServoOut servoBarrier;
RygState rygState = RYG_RED;
uint32_t rygChangedAt = 0;
bool barrierOpen = false;
uint32_t barrierManualUntil = 0;
uint32_t lightOverrideUntil = 0;
volatile bool clapEdge = false;
uint32_t lastClapAt = 0;
uint32_t lastBarrierAt = 0;

void openBarrier(const char* reason);
void closeBarrier(const char* reason);
void syncBarrierWithLight();

/** Menulis pin R/Y/G modul sesuai fase aktif dan memperbarui channel status. */
void applyTrafficLight() {
  writeOutput(PIN_RED, RYG_RED_ACTIVE_LEVEL, rygState == RYG_RED);
  writeOutput(PIN_YELLOW, RYG_YELLOW_ACTIVE_LEVEL, rygState == RYG_YELLOW);
  writeOutput(PIN_GREEN, RYG_GREEN_ACTIVE_LEVEL, rygState == RYG_GREEN);
  setStatus(J_LAMPU_RYG,
            rygState == RYG_RED ? "red" : (rygState == RYG_YELLOW ? "yellow" : "green"));
  static int8_t lastLogged = -1;
  if (lastLogged != static_cast<int8_t>(rygState)) {
    lastLogged = static_cast<int8_t>(rygState);
    LOGF("[LED-RYG] lampu %s menyala\n",
         rygState == RYG_RED ? "merah" : (rygState == RYG_YELLOW ? "kuning" : "hijau"));
  }
  syncBarrierWithLight();
}

/** Memajukan fase lampu lalu lintas berdasarkan durasi tiap fase. */
void runTrafficLight() {
  if (heldUntil(lightOverrideUntil)) return;
  uint32_t now = millis();
  uint32_t duration = RYG_RED_MS;
  if (rygState == RYG_YELLOW) duration = RYG_YELLOW_MS;
  if (rygState == RYG_GREEN) duration = RYG_GREEN_MS;
  if (now - rygChangedAt < duration) return;

  rygChangedAt = now;
  if (rygState == RYG_RED) {
    rygState = RYG_YELLOW;
  } else if (rygState == RYG_YELLOW) {
    rygState = RYG_GREEN;
  } else {
    rygState = RYG_RED;
  }
  applyTrafficLight();

  // Fase kuning hanya 5 detik, lebih pendek dari SEND_INTERVAL_MS (10 detik).
  // Tanpa pengiriman segera, status kuning bisa terlewat di dashboard.
  flushTelemetry();
}

/** Membuka palang pintu.
 *
 * @param reason - sumber pembukaan, dipakai pada log serial.
 */
void openBarrier(const char* reason) {
  barrierOpen = true;
  servoBarrier.write(BARRIER_OPEN_DEG);
  setBool(J_PALANG, true);
  LOGF("[SG-90R] palang naik (%s)\n", reason);
}

/** Menutup palang pintu.
 *
 * @param reason - sumber penutupan, dipakai pada log serial.
 */
void closeBarrier(const char* reason) {
  barrierOpen = false;
  servoBarrier.write(BARRIER_CLOSED_DEG);
  setBool(J_PALANG, false);
  LOGF("[SG-90R] palang turun (%s)\n", reason);
}

/**
 * Menyelaraskan posisi palang dengan fase lampu yang sedang aktif.
 *
 * Hijau membuka palang agar kendaraan bisa lewat, merah dan kuning
 * menutupnya. Palang yang sudah sesuai posisi tidak digerakkan ulang agar
 * servo tidak bergetar di setiap pemanggilan. Selama override manual dari
 * dashboard masih berlaku, otomasi tidak menyentuh palang.
 */
void syncBarrierWithLight() {
  if (heldUntil(barrierManualUntil)) return;
  if (rygState == RYG_GREEN) {
    if (!barrierOpen) openBarrier("lampu hijau");
    return;
  }
  if (barrierOpen) closeBarrier(rygState == RYG_RED ? "lampu merah" : "lampu kuning");
}

/** Nama fase lampu untuk log serial. */
const char* rygName(RygState state) {
  return state == RYG_RED ? "merah" : (state == RYG_YELLOW ? "kuning" : "hijau");
}

/**
 * Memaksa lampu ke fase tertentu.
 *
 * @param state  - fase tujuan.
 * @param holdMs - lama fase ditahan sebelum siklus otomatis lanjut; 0 berarti
 *                 tidak menahan dan override dashboard sebelumnya dibatalkan.
 */
void forcePhase(RygState state, uint32_t holdMs) {
  rygState = state;
  rygChangedAt = millis();
  lightOverrideUntil = holdMs > 0 ? millis() + holdMs : 0;
  applyTrafficLight();
}

/** Memaksa lampu langsung ke fase merah dan membatalkan override dashboard. */
void forceRed() {
  forcePhase(RYG_RED, 0);
}

/** ISR KY-037: tandai perubahan level DO (polaritas bebas). */
void IRAM_ATTR onClapChange() {
  clapEdge = true;
}

/** Menyiapkan pin dan nilai awal Sektor Jalan. */
void jalanBegin() {
  pinMode(PIN_CLAP, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_CLAP), onClapChange, CHANGE);
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_YELLOW, OUTPUT);
  pinMode(PIN_GREEN, OUTPUT);

  servoBarrier.attach(PIN_BARRIER);
  servoBarrier.write(BARRIER_CLOSED_DEG);
  LOGF("[SG-90R] palang turun (awal)\n");

  rygState = RYG_RED;
  rygChangedAt = millis();
  applyTrafficLight();

  setBool(J_PALANG, false);
}

/**
 * Memproses tepukan KY-037 dan memaksa lampu merah bila terdeteksi.
 * Dipicu interrupt perubahan level DO karena pulsa tepukan bisa sangat
 * singkat (jauh di bawah interval sampling 1 detik).
 */
void jalanSample() {
  if (!clapEdge) return;
  clapEdge = false;

  uint32_t now = millis();
  if (now - lastClapAt < CLAP_DEBOUNCE_MS) return;
  if (now - lastBarrierAt < CLAP_REFRACTORY_MS) return;

  lastClapAt = now;
  lastBarrierAt = now;
  setEvent(J_TEPUK, "clap");
  LOGF("[KY-037] tepukan terdeteksi, lampu dipaksa merah\n");
  forceRed();
  flushTelemetry();
}

/** Menjalankan otomasi Sektor Jalan; palang mengikuti fase lewat applyTrafficLight(). */
void jalanAutomate() {
  runTrafficLight();

  // Setelah override fase dari dashboard berakhir, siklus otomatis lanjut
  // dengan durasi penuh dari fase yang sedang menyala.
  if (lightOverrideUntil != 0 && !heldUntil(lightOverrideUntil)) {
    lightOverrideUntil = 0;
    rygChangedAt = millis();
    LOGF("[LED-RYG] override dashboard selesai, siklus otomatis lanjut\n");
  }

  // Setelah override manual berakhir, palang dikembalikan ke aturan lampu.
  if (barrierManualUntil != 0 && !heldUntil(barrierManualUntil)) {
    barrierManualUntil = 0;
    LOGF("[SG-90R] override manual selesai, palang kembali mengikuti lampu\n");
    syncBarrierWithLight();
  }
}

/** Menerapkan perintah aktuator Sektor Jalan. */
bool jalanSetActuator(uint8_t local, bool on) {
  if (local != J_PALANG) return false;

  lastBarrierAt = millis();
  barrierManualUntil = millis() + BARRIER_MANUAL_HOLD_MS;
  if (on) {
    openBarrier("manual dashboard");
  } else {
    closeBarrier("manual dashboard");
  }
  return true;
}

/** Mereset palang ke kondisi tertutup. */
void jalanAlarmReset() {
  lastBarrierAt = millis();
  barrierManualUntil = 0;
  closeBarrier("reset alarm");
}

// ============================================================
// BAGIAN 9 — SEKTOR UMUM
// ============================================================

bool lastVibrationLevel = false;
uint32_t lastVibrationAt = 0;
uint32_t lastVibrationReportAt = 0;
bool quakeActive = false;
uint32_t umumLastFast = 0;

/** Menyiapkan pin dan nilai awal Sektor Umum. */
void umumBegin() {
  pinMode(PIN_VIBRATION, INPUT);
  setStatus(U_STATUS_GEMPA, "aman");
}

/** Membaca sensor getaran dan melaporkan kejadian. */
void umumSample() {
  uint32_t now = millis();
  if (now - umumLastFast < SAMPLE_FAST_MS) return;
  umumLastFast = now;

  bool level = (digitalRead(PIN_VIBRATION) == LOW) == VIBRATION_ACTIVE_LOW;
  if (level && !lastVibrationLevel &&
      now - lastVibrationReportAt >= VIBRATION_REFRACTORY_MS) {
    lastVibrationReportAt = now;
    lastVibrationAt = now;
    quakeActive = true;
    setEvent(U_GEMPA, "getar");
    setStatus(U_STATUS_GEMPA, "getar");
    LOGF("[SW-420] getaran terdeteksi\n");
    flushTelemetry();
  }
  lastVibrationLevel = level;
}

/** Mengembalikan status getaran ke aman setelah kondisi tenang. */
void umumAutomate() {
  if (!quakeActive) return;
  if (millis() - lastVibrationAt < VIBRATION_QUIET_MS) return;

  quakeActive = false;
  setStatus(U_STATUS_GEMPA, "aman");
  LOGF("[SW-420] getaran mereda, kondisi aman\n");
  flushTelemetry();
}

/** Mereset status getaran dari dashboard. */
void umumAlarmReset() {
  quakeActive = false;
  lastVibrationAt = 0;
  clearStatusOverride(U_STATUS_GEMPA);
  setStatus(U_STATUS_GEMPA, "aman");
  LOGF("[SW-420] status gempa direset dari dashboard\n");
}

// ============================================================
// BAGIAN 10 — EKSEKUSI PERINTAH DAN ACK
// ============================================================

String ackQueue[MAX_ACKS];
uint8_t ackCount = 0;

/** Menyimpan ID perintah yang sudah dieksekusi untuk di-ack pada paket berikutnya. */
void queueAck(const String& id) {
  if (id.length() == 0) return;
  if (ackCount >= MAX_ACKS) {
    for (uint8_t i = 1; i < MAX_ACKS; i++) ackQueue[i - 1] = ackQueue[i];
    ackCount = MAX_ACKS - 1;
  }
  ackQueue[ackCount++] = id;
}

/** Menyusun array JSON berisi ack yang tertunda. */
String buildAcksJson() {
  String out;
  if (ackCount == 0) return out;
  out.reserve(ackCount * 20);
  out += '[';
  for (uint8_t i = 0; i < ackCount; i++) {
    if (i > 0) out += ',';
    out += '"';
    out += ackQueue[i];
    out += '"';
  }
  out += ']';
  return out;
}

/**
 * Menerapkan satu perintah dari dashboard.
 *
 * @returns true bila perintah berhasil diterapkan dan layak di-ack.
 */
bool applyCommand(const Command& command) {
  if (command.type == "relay.set" || command.type == "door.set") {
    int index = findSlot(command.channel);
    if (index < 0) {
      LOGF("[cmd] channel %s tidak dikenal\n", command.channel.c_str());
      return false;
    }
    if (slots[index].kind != SLOT_BOOL) {
      LOGF("[cmd] channel %s bukan aktuator\n", command.channel.c_str());
      return false;
    }
    bool value = command.hasValue ? command.value : true;
    bool applied = jalanSetActuator(static_cast<uint8_t>(index), value);
    LOGF("[cmd] %s %s = %s -> %s\n", command.type.c_str(), command.channel.c_str(),
         value ? "true" : "false", applied ? "diterapkan" : "ditolak");
    return applied;
  }

  if (command.type == "status.set") {
    int index = findSlot(command.channel);
    if (index < 0) {
      LOGF("[cmd] channel %s tidak dikenal\n", command.channel.c_str());
      return false;
    }

    if (index == J_LAMPU_RYG) {
      RygState target;
      if (command.valueText == "red") {
        target = RYG_RED;
      } else if (command.valueText == "yellow") {
        target = RYG_YELLOW;
      } else if (command.valueText == "green") {
        target = RYG_GREEN;
      } else {
        LOGF("[cmd] status.set nilai %s tidak dikenal\n", command.valueText.c_str());
        return false;
      }

      forcePhase(target, LIGHT_OVERRIDE_MS);
      LOGF("[LED-RYG] lampu dipaksa %s dari dashboard (%lu detik)\n", rygName(target),
           static_cast<unsigned long>(LIGHT_OVERRIDE_MS / 1000));
      return true;
    }

    if (index == U_STATUS_GEMPA) {
      if (command.valueText != "aman" && command.valueText != "getar") {
        LOGF("[cmd] status.set nilai %s tidak dikenal\n", command.valueText.c_str());
        return false;
      }
      forceStatus(static_cast<uint8_t>(index), command.valueText.c_str(), STATUS_OVERRIDE_MS);
      LOGF("[SW-420] status gempa dipaksa %s dari dashboard (%lu detik)\n",
           command.valueText.c_str(), static_cast<unsigned long>(STATUS_OVERRIDE_MS / 1000));
      return true;
    }

    LOGF("[cmd] status.set hanya untuk lampu lalu lintas dan status gempa\n");
    return false;
  }

  if (command.type == "alarm.reset") {
    jalanAlarmReset();
    umumAlarmReset();
    LOGF("[cmd] alarm.reset diterapkan\n");
    return true;
  }

  LOGF("[cmd] tipe %s tidak didukung pada board ini\n", command.type.c_str());
  return false;
}

/** Menangani isi respons telemetri: eksekusi perintah lalu catat ack. */
void handleResponse(const String& body) {
  Command commands[MAX_COMMANDS];
  uint8_t count = parseCommands(body, commands, MAX_COMMANDS);
  if (count > 0) LOGF("[http] %u perintah diterima\n", count);
  for (uint8_t i = 0; i < count; i++) {
    if (applyCommand(commands[i])) queueAck(commands[i].id);
  }
}

// ============================================================
// BAGIAN 11 — SIKLUS PENGIRIMAN
// ============================================================

/** Mengosongkan akumulator setelah paket berhasil terkirim. */
void resetWindow(uint32_t now) {
  for (uint8_t i = 0; i < slotCount; i++) {
    Slot& slot = slots[i];
    if (slot.kind == SLOT_NUMBER) {
      slot.sum = 0;
      slot.vmin = 0;
      slot.vmax = 0;
      slot.n = 0;
    } else if (slot.kind == SLOT_EVENT) {
      slot.text[0] = '\0';
    }
  }
  ackCount = 0;
  windowStart = now;
}

/** Menyimpan seq ke NVS secara berkala agar tahan reboot. */
void saveSeqIfDue() {
  sendsSinceSave++;
  if (sendsSinceSave < SEQ_SAVE_EVERY) return;
  sendsSinceSave = 0;
  prefs.putULong("seq", static_cast<unsigned long>(seq));
}

/**
 * Mengirim telemetri bila memungkinkan dan memproses perintah pada respons.
 *
 * @returns true bila paket diterima server.
 */
bool flushTelemetry() {
  if (WiFi.status() != WL_CONNECTED) return false;
  uint32_t now = millis();
  if (lastAttemptAt != 0 && now - lastAttemptAt < MIN_SEND_GAP_MS) return false;
  lastAttemptAt = now;

  uint32_t windowMs = now - windowStart;
  if (windowMs < MIN_WINDOW_MS) windowMs = MIN_WINDOW_MS;
  if (windowMs > MAX_WINDOW_MS) windowMs = MAX_WINDOW_MS;

  seq += 1;
  String body = buildTelemetry(seq, windowMs, buildAcksJson());
  String response;
  int code = postTelemetry(body, response);

  if (code == 200) {
    LOGF("[http] terkirim seq %lu, jendela %lu ms\n", static_cast<unsigned long>(seq),
         static_cast<unsigned long>(windowMs));
    handleResponse(response);
    resetWindow(now);
    saveSeqIfDue();
    return true;
  }

  // Paket gagal terkirim: nomor seq dikembalikan agar percobaan ulang tetap
  // idempoten di sisi server (UNIQUE device_id + seq).
  seq -= 1;
  LOGF("[http] gagal, kode %d\n", code);
  return false;
}

// ============================================================
// BAGIAN 12 — SETUP DAN LOOP
// ============================================================

void setup() {
  Serial.begin(115200);
  delay(200);
  LOGF("\n=== Sentra — ESP32-DevKit V1 (dev_jalan) ===\n");
  LOGF("[boot] sektor: Jalan + Umum\n");

  addSlot("V0", SLOT_STATUS);  // J_LAMPU_RYG
  addSlot("V1", SLOT_BOOL);    // J_PALANG
  addSlot("V2", SLOT_EVENT);   // J_TEPUK
  addSlot("V3", SLOT_EVENT);   // U_GEMPA
  addSlot("V4", SLOT_STATUS);  // U_STATUS_GEMPA

  LOGF("[boot] jumlah channel: %u\n", slotCount);

  prefs.begin("sentra", false);
  seq = static_cast<uint32_t>(prefs.getULong("seq", 0)) + SEQ_BOOT_GAP;
  LOGF("[boot] seq mulai dari %lu\n", static_cast<unsigned long>(seq));

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

#if SENTRA_USE_TLS
  #if SENTRA_TLS_INSECURE
  netTls.setInsecure();
  LOGF("[tls] verifikasi sertifikat dimatikan (hanya untuk uji)\n");
  #elif defined(SENTRA_ROOT_CA)
  netTls.setCACert(SENTRA_ROOT_CA);
  LOGF("[tls] verifikasi sertifikat aktif\n");
  #else
  #error "SENTRA_TLS_INSECURE 0 membutuhkan SENTRA_ROOT_CA di config.h"
  #endif
#endif

  jalanBegin();
  umumBegin();

  windowStart = millis();
  lastAttemptAt = 0;
}

void loop() {
  ensureWifi();
#if SENTRA_USE_TLS
  ensureTime();
#endif

  jalanSample();
  umumSample();

  jalanAutomate();
  umumAutomate();

  if (lastAttemptAt == 0 || millis() - lastAttemptAt >= SEND_INTERVAL_MS) {
#if SENTRA_USE_TLS && !SENTRA_TLS_INSECURE
    // Verifikasi sertifikat butuh jam yang sudah tersinkron via NTP.
    if (timeSynced()) flushTelemetry();
#else
    flushTelemetry();
#endif
  }

  delay(5);
}
