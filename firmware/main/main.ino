/*!
 * main.ino — Firmware perangkat Sentra
 *
 * Satu berkas untuk kedua perangkat. Perakitan board dipilih lewat DEVICE_ROLE
 * pada config.h:
 *
 *   BOARD_S3_RUMAH_BELAKANG (ESP32-S3)         → modul Rumah + modul Belakang
 *   BOARD_DEVKIT_JALAN_UMUM (ESP32-DevKit V1)  → modul Jalan + modul Umum
 *
 * ESP32-S3 dipilih untuk Rumah + Belakang karena jumlah pin dan kapasitasnya
 * lebih longgar, sekaligus menyiapkan ruang bagi rencana fitur perintah suara
 * dari dashboard (lihat firmware/README.md).
 *
 * Semua otomasi berjalan di perangkat, sehingga tetap bekerja saat WiFi atau
 * server mati. Server hanya menerima telemetri dan mengirim perintah.
 *
 * Alur utama:
 *   1. Sensor dibaca tiap 1 detik (DHT22 dan FC-28 tiap 2 detik).
 *   2. Nilai diringkas per jendela, lalu dikirim satu POST tiap 10 detik.
 *   3. Kejadian kritis (kebakaran, gempa) dikirim segera tanpa menunggu jendela.
 *   4. Perintah dashboard diambil dari respons POST, dieksekusi, lalu di-ack
 *      pada paket telemetri berikutnya.
 *
 * Library yang dipakai hanya yang sudah terpasang: ESP32 core dan DHT_kxn (API
 * standar Adafruit DHT). Servo digerakkan langsung lewat LEDC bawaan core,
 * bukan lewat library ESP32Servo, karena versi 3.2.1 belum kompatibel dengan
 * ESP32 core 4.0.0 (header `driver/mcpwm.h` sudah dipindahkan).
 */

#if __has_include("config.h")
#include "config.h"
#else
#error "config.h belum ada. Salin firmware/main/config.h.example menjadi config.h lalu isi kredensialnya."
#endif

#include <Arduino.h>
#include <DHT.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <math.h>
#include <time.h>

#if DEVICE_ROLE == BOARD_S3_RUMAH_BELAKANG
#define HAS_RUMAH 1
#define HAS_BELAKANG 1
#define HAS_JALAN 0
#define HAS_UMUM 0
#elif DEVICE_ROLE == BOARD_DEVKIT_JALAN_UMUM
#define HAS_RUMAH 0
#define HAS_BELAKANG 0
#define HAS_JALAN 1
#define HAS_UMUM 1
#else
#error "DEVICE_ROLE tidak dikenal. Pakai BOARD_S3_RUMAH_BELAKANG atau BOARD_DEVKIT_JALAN_UMUM."
#endif

// ============================================================
// BAGIAN 1 — KONSTANTA PROTOKOL
// ============================================================

#define FIRMWARE_VERSION "1.0.0"

/** Jarak baca sensor cepat (jarak, api, getaran, tepuk). */
static const uint32_t SAMPLE_FAST_MS = 1000;

/** Jarak baca sensor lambat (DHT22 butuh minimal 2 detik antar pembacaan). */
static const uint32_t SAMPLE_SLOW_MS = 2000;

/** Jendela agregasi dan pengiriman telemetri. */
static const uint32_t SEND_INTERVAL_MS = 10000;

/** Batas window_ms yang diterima server. */
static const uint32_t MIN_WINDOW_MS = 1000;
static const uint32_t MAX_WINDOW_MS = 3600000UL;

/** Jeda minimum antar percobaan POST agar limiter server tidak terbebani. */
static const uint32_t MIN_SEND_GAP_MS = 500;

/** Jarak percobaan sambung ulang WiFi. */
static const uint32_t WIFI_RETRY_MS = 5000;

/** Jumlah paket antar penyimpanan seq ke NVS. */
static const uint32_t SEQ_PERSIST_EVERY = 30;

/**
 * Lonjakan seq saat boot. Nilai seq yang tersimpan lebih rendah dari paket
 * terakhir yang sudah terkirim, jadi boot berikutnya harus melompat agar
 * tidak ada paket baru yang dianggap duplikat oleh server.
 */
static const uint32_t SEQ_BOOT_GAP = 40;

/** Lama override manual sebelum otomasi mengambil alih kembali. */
static const uint32_t OVERRIDE_HOLD_MS = 3600000UL;

/** Jumlah maksimum perintah per respons dan ack yang ditahan. */
static const uint8_t MAX_COMMANDS = 10;
static const uint8_t MAX_ACKS = 16;

/** Batas jumlah slot channel per perangkat. */
static const uint8_t MAX_SLOTS = 24;

// ============================================================
// BAGIAN 2 — TIPE DATA
// ============================================================

/** Jenis nilai channel, mengikuti metadata `kind` pada API. */
enum SlotKind : uint8_t {
  SLOT_NUMBER,  // sensor angka: v, avg, min, max, n
  SLOT_BOOL,    // aktuator boolean: v true/false
  SLOT_STATUS,  // status string: v "<enum>"
  SLOT_EVENT,   // event: event "<teks>"
};

/** Satu channel pada satu perangkat, beserta akumulator jendelanya. */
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
};

/** Satu perintah yang diterima dari respons telemetri. */
struct Command {
  String id;
  String type;
  String channel;
  String onAt;
  String offAt;
  bool hasValue;
  bool value;
  Command() : hasValue(false), value(false) {}
};

// ============================================================
// BAGIAN 3 — DEKLARASI AWAL
// ============================================================

static Slot slots[MAX_SLOTS];
static uint8_t slotCount = 0;

static bool flushTelemetry();
static void addSlot(const char* name, SlotKind kind);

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

static Preferences prefs;
static WiFiClientSecure netTls;
static WiFiClient netPlain;
static uint32_t seq = 0;
static uint32_t sendsSincePersist = 0;
static uint32_t windowStart = 0;
static uint32_t lastAttemptAt = 0;

/** Membatasi nilai ke rentang tertentu. */
static float clampf(float value, float low, float high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

/**
 * Menulis satu keluaran digital dengan menghormati polaritas modul.
 *
 * @param pin - nomor GPIO.
 * @param on - true bila perangkat harus menyala.
 */
static void writeOutput(uint8_t pin, bool on) {
#if OUTPUT_ACTIVE_LOW
  digitalWrite(pin, on ? LOW : HIGH);
#else
  digitalWrite(pin, on ? HIGH : LOW);
#endif
}

/** True bila waktu sudah tersinkron dan layak dipakai untuk jadwal. */
static bool timeSynced() {
  return time(nullptr) > 1700000000;
}

/** Menit sejak tengah malam pada zona waktu perangkat, atau -1 bila belum sinkron. */
static int minuteOfDay() {
  if (!timeSynced()) return -1;
  time_t now = time(nullptr) + TIMEZONE_OFFSET_SECONDS;
  return static_cast<int>((now % 86400L) / 60L);
}

/** Hari ke-berapa sejak epoch pada zona waktu perangkat, untuk penanda harian. */
static int dayIndex() {
  if (!timeSynced()) return -1;
  time_t now = time(nullptr) + TIMEZONE_OFFSET_SECONDS;
  return static_cast<int>(now / 86400L);
}

/**
 * Mengurai jam berbentuk "HH:MM" menjadi menit sejak tengah malam.
 *
 * @param text - teks jam.
 * @param out - keluaran menit.
 * @returns true bila bentuknya sah.
 */
static bool parseClock(const String& text, int& out) {
  int colon = text.indexOf(':');
  if (colon <= 0) return false;
  String hourText = text.substring(0, colon);
  String minuteText = text.substring(colon + 1);
  if (hourText.length() == 0 || hourText.length() > 2) return false;
  if (minuteText.length() == 0 || minuteText.length() > 2) return false;
  int hour = hourText.toInt();
  int minute = minuteText.toInt();
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
  out = hour * 60 + minute;
  return true;
}

/**
 * True bila menit sekarang berada di dalam jendela [mulai, selesai) yang boleh
 * melewati tengah malam.
 */
static bool insideWindow(int nowMinute, int startMinute, int endMinute) {
  if (startMinute == endMinute) return false;
  if (startMinute < endMinute) return nowMinute >= startMinute && nowMinute < endMinute;
  return nowMinute >= startMinute || nowMinute < endMinute;
}

/** True bila waktu sekarang masih di dalam masa tahan sebuah timestamp. */
static bool heldUntil(uint32_t until) {
  return static_cast<int32_t>(until - millis()) > 0;
}

// ============================================================
// BAGIAN 4A — PENGGERAK SERVO
// ============================================================

/** Rentang pulsa servo standar (SG90/MG90S). */
static const uint16_t SERVO_MIN_US = 500;
static const uint16_t SERVO_MAX_US = 2400;

/** Periode PWM servo 50 Hz dalam mikrodetik, dan resolusi LEDC 14 bit. */
static const uint32_t SERVO_PERIOD_US = 20000;
static const uint32_t SERVO_DUTY_MAX = 16384;

/**
 * Penggerak servo sederhana di atas LEDC 50 Hz.
 *
 * Sudut 0–180 derajat dipetakan ke pulsa 500–2400 mikrodetik, sesuai rentang
 * yang biasa dipakai servo hobi.
 */
class ServoOut {
 public:
  /**
   * Memasang pin servo dan memarkannya pada posisi 0 derajat.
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
   * @param degrees - sudut 0–180 derajat; nilai di luar rentang dipotong.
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
// BAGIAN 5 — PENGELOLA SLOT CHANNEL
// ============================================================

/**
 * Mendaftarkan satu channel baru. Urutan pendaftaran menentukan indeks lokal
 * yang dipakai enum pada tiap modul sektor.
 *
 * @param name - nama channel, mis. "V0".
 * @param kind - jenis nilai channel.
 */
static void addSlot(const char* name, SlotKind kind) {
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
}

/** Mencari indeks slot berdasarkan nama channel. Mengembalikan -1 bila tidak ada. */
static int findSlot(const String& name) {
  for (uint8_t i = 0; i < slotCount; i++) {
    if (name == slots[i].name) return static_cast<int>(i);
  }
  return -1;
}

/**
 * Menambahkan satu sampel ke akumulator channel angka.
 *
 * @param index - indeks slot.
 * @param value - nilai sampel.
 */
static void addNumber(uint8_t index, float value) {
  if (index >= slotCount || slots[index].kind != SLOT_NUMBER) return;
  if (isnan(value) || isinf(value)) return;
  Slot& slot = slots[index];
  if (slot.n == 0) {
    slot.vmin = value;
    slot.vmax = value;
  } else {
    if (value < slot.vmin) slot.vmin = value;
    if (value > slot.vmax) slot.vmax = value;
  }
  slot.sum += value;
  slot.n += 1;
  slot.last = value;
}

/** Menetapkan nilai channel boolean. */
static void setBool(uint8_t index, bool value) {
  if (index >= slotCount || slots[index].kind != SLOT_BOOL) return;
  slots[index].b = value;
}

/** Menetapkan nilai channel status. Teks lebih dari 32 karakter dipotong. */
static void setStatus(uint8_t index, const char* value) {
  if (index >= slotCount || slots[index].kind != SLOT_STATUS) return;
  strncpy(slots[index].text, value, sizeof(slots[index].text) - 1);
  slots[index].text[sizeof(slots[index].text) - 1] = '\0';
}

/** Menandai satu kejadian pada channel event. Dikirim pada paket berikutnya. */
static void setEvent(uint8_t index, const char* value) {
  if (index >= slotCount || slots[index].kind != SLOT_EVENT) return;
  strncpy(slots[index].text, value, sizeof(slots[index].text) - 1);
  slots[index].text[sizeof(slots[index].text) - 1] = '\0';
}

// ============================================================
// BAGIAN 6 — PEMBACA JSON RINGAN
// ============================================================

/**
 * Melewati karakter spasi.
 *
 * @param text - teks JSON.
 * @param index - posisi baca, dimajukan.
 */
static void skipWhitespace(const String& text, int& index) {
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
 * Mencari posisi penutup yang berpasangan dengan pembuka pada `openIndex`.
 * Tanda kutip di dalam teks dilewati agar kurung di dalam string tidak dihitung.
 *
 * @param text - teks JSON.
 * @param openIndex - posisi karakter '{' atau '['.
 * @returns posisi penutup, atau -1 bila tidak ditemukan.
 */
static int findMatching(const String& text, int openIndex) {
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

/**
 * Membaca satu string JSON mulai dari posisi tanda kutip pembuka.
 *
 * @param text - teks JSON.
 * @param index - posisi pada '"', dimajukan sampai setelah kutip penutup.
 * @param out - hasil tanpa tanda kutip.
 * @returns true bila string terbaca lengkap.
 */
static bool readJsonString(const String& text, int& index, String& out) {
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

/**
 * Mengambil nilai string untuk sebuah key dari potongan JSON.
 *
 * @param text - potongan JSON.
 * @param key - nama key tanpa tanda kutip.
 * @param out - nilai hasil.
 * @returns true bila key ditemukan dan nilainya string.
 */
static bool jsonGetString(const String& text, const char* key, String& out) {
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

/**
 * Mengambil nilai boolean untuk sebuah key dari potongan JSON.
 *
 * @param text - potongan JSON.
 * @param key - nama key tanpa tanda kutip.
 * @param out - nilai hasil.
 * @returns true bila key ditemukan dan nilainya boolean.
 */
static bool jsonGetBool(const String& text, const char* key, bool& out) {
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
 * @param body - isi respons.
 * @param out - array tujuan.
 * @param max - kapasitas array.
 * @returns jumlah perintah yang terbaca.
 */
static uint8_t parseCommands(const String& body, Command* out, uint8_t max) {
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
static void ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  static uint32_t lastTryAt = 0;
  if (lastTryAt != 0 && millis() - lastTryAt < WIFI_RETRY_MS) return;
  lastTryAt = millis();
  LOGF("[wifi] menyambung ke %s\n", WIFI_SSID);
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

/** Meminta sinkronisasi waktu NTP selama belum tersinkron. */
static void ensureTime() {
  if (timeSynced()) return;
  static uint32_t lastTryAt = 0;
  if (lastTryAt != 0 && millis() - lastTryAt < 5000) return;
  lastTryAt = millis();
  LOGF("[waktu] meminta sinkronisasi NTP\n");
  configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
}

/** Menyusun URL endpoint telemetri. */
static String telemetryUrl() {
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
 * @param body - JSON payload.
 * @param response - isi respons bila berhasil.
 * @returns kode status HTTP, atau nilai negatif bila koneksi gagal.
 */
static int postTelemetry(const String& body, String& response) {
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

/** True bila slot harus ikut dikirim pada paket ini. */
static bool shouldSend(uint8_t index) {
  const Slot& slot = slots[index];
  switch (slot.kind) {
    case SLOT_NUMBER:
      return slot.n > 0;
    case SLOT_BOOL:
      return true;
    case SLOT_STATUS:
      return slot.text[0] != '\0';
    case SLOT_EVENT:
      return slot.text[0] != '\0';
  }
  return false;
}

/** Menyusun potongan JSON untuk satu channel. */
static void appendSlot(String& out, const Slot& slot) {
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
      out += slot.text;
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
static String buildTelemetry(uint32_t currentSeq, uint32_t windowMs, const String& acksJson) {
  String out;
  out.reserve(1280);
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
// BAGIAN 8 — MODUL SEKTOR RUMAH
// ============================================================

#if HAS_RUMAH

/** Pin Sektor Rumah (ESP32-S3). */
static const uint8_t PIN_DHT = 4;
static const uint8_t PIN_TRIG = 5;
static const uint8_t PIN_ECHO = 6;
static const uint8_t PIN_FLAME = 7;
static const uint8_t PIN_DOOR = 8;
static const uint8_t PIN_GARAGE = 9;
static const uint8_t PIN_BUZZER = 10;
static const uint8_t PIN_ALARM_LED = 11;
static const uint8_t PIN_FAN = 12;
static const uint8_t PIN_LAMP[6] = {13, 14, 38, 39, 40, 41};

/** Indeks lokal channel Sektor Rumah. */
enum : uint8_t {
  R_SUHU,
  R_KELEMBAPAN,
  R_PINTU,
  R_GARASI,
  R_JARAK,
  R_API,
  R_BUZZER,
  R_LED_ALARM,
  R_KIPAS,
  R_LAMPU_1,
  R_LAMPU_2,
  R_LAMPU_3,
  R_LAMPU_4,
  R_LAMPU_5,
  R_LAMPU_6,
  R_SLOT_COUNT
};

/** Ambang dan durasi otomasi Sektor Rumah. */
static const float FAN_ON_C = 32.0f;
static const float FAN_OFF_C = 31.0f;
static const float TEMP_ALERT_C = 40.0f;
static const float TEMP_ALARM_C = 50.0f;
static const float TEMP_ALARM_CLEAR_C = 48.0f;
static const float GARAGE_OPEN_CM = 100.0f;
static const float GARAGE_SAFE_CM = 20.0f;
static const uint32_t GARAGE_CLOSE_DELAY_MS = 10000;
static const uint32_t GARAGE_MANUAL_HOLD_MS = 60000;
static const uint32_t GARAGE_BLOCK_HOLD_MS = 3000;
static const uint32_t ALARM_BLINK_MS = 300;
static const uint8_t R_SERVO_CLOSED_DEG = 0;
static const uint8_t R_SERVO_OPEN_DEG = 90;

/** True bila sensor api KY-026 memberi level LOW saat mendeteksi api. */
static const bool FLAME_ACTIVE_LOW = true;

/** True bila garasi ikut terbuka otomatis saat mobil terdeteksi. */
static const bool GARAGE_AUTO_OPEN = true;

/** Jadwal bawaan lampu putih: padam 06.00 sampai 17.00. */
static const int LAMP_DEFAULT_OFF_FROM = 6 * 60;
static const int LAMP_DEFAULT_OFF_UNTIL = 17 * 60;

static uint8_t rumahBase = 0;
static uint8_t rumahSlots = 0;

static DHT dht(PIN_DHT, DHT22);
static ServoOut servoDoor;
static ServoOut servoGarage;

static bool fireActive = false;
static bool buzzerManual = false;
static bool ledManual = false;
static bool tempAlarmActive = false;
static bool fanAuto = false;
static bool fanManual = false;
static bool doorOpen = false;
static bool garageOpen = false;
static bool haveTemperature = false;
static bool haveDistance = false;
static float lastTemperature = 0;
static float lastDistance = -1.0f;
static bool blinkOn = false;
static int lampScheduleOn[6];
static int lampScheduleOff[6];
static uint32_t fanOverrideUntil = 0;
static uint32_t garageManualUntil = 0;
static uint32_t garageOpenedAt = 0;
static uint32_t garageBlockedUntil = 0;
static uint32_t lampOverrideUntil[6];
static bool lampManual[6];
static uint32_t blinkAt = 0;
static uint32_t rumahLastFast = 0;
static uint32_t rumahLastSlow = 0;

static void rumahNumber(uint8_t local, float value) {
  addNumber(static_cast<uint8_t>(rumahBase + local), value);
}

static void rumahBool(uint8_t local, bool value) {
  setBool(static_cast<uint8_t>(rumahBase + local), value);
}

static void rumahStatus(uint8_t local, const char* value) {
  setStatus(static_cast<uint8_t>(rumahBase + local), value);
}

/** Membaca jarak HC-SR04 dalam cm. Mengembalikan -1 bila tidak ada pantulan. */
static float readDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long duration = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (duration == 0) return -1.0f;
  return static_cast<float>(duration) * 0.0343f / 2.0f;
}

/** Menulis posisi kedua servo sesuai status logisnya. */
static void applyDoorOutputs() {
  servoDoor.write(doorOpen ? R_SERVO_OPEN_DEG : R_SERVO_CLOSED_DEG);
  servoGarage.write(garageOpen ? R_SERVO_OPEN_DEG : R_SERVO_CLOSED_DEG);
}

/** Menyalakan atau mematikan lampu putih tertentu dengan interlock alarm api. */
static void applyLamp(uint8_t lampIndex) {
  bool desired;
  if (heldUntil(lampOverrideUntil[lampIndex])) {
    desired = lampManual[lampIndex];
  } else {
    int nowMinute = minuteOfDay();
    if (nowMinute < 0) {
      // Waktu belum tersinkron: lampu dibiarkan padam agar tidak menyala acak.
      desired = false;
    } else {
      int offFrom =
          lampScheduleOn[lampIndex] >= 0 ? lampScheduleOn[lampIndex] : LAMP_DEFAULT_OFF_FROM;
      int offUntil =
          lampScheduleOff[lampIndex] >= 0 ? lampScheduleOff[lampIndex] : LAMP_DEFAULT_OFF_UNTIL;
      desired = !insideWindow(nowMinute, offFrom, offUntil);
    }
  }
  bool physical = desired && !fireActive;
  writeOutput(PIN_LAMP[lampIndex], physical);
  rumahBool(static_cast<uint8_t>(R_LAMPU_1 + lampIndex), physical);
}

/** Menyelaraskan keluaran alarm api dengan status kebakaran dan override manual. */
static void applyAlarmOutputs() {
  bool buzzer = buzzerManual || fireActive;
  bool led = ledManual || fireActive;
  writeOutput(PIN_BUZZER, buzzer);
  if (fireActive && led) {
    if (millis() - blinkAt >= ALARM_BLINK_MS) {
      blinkAt = millis();
      blinkOn = !blinkOn;
    }
    writeOutput(PIN_ALARM_LED, blinkOn);
  } else {
    blinkOn = led;
    writeOutput(PIN_ALARM_LED, led);
  }
  rumahBool(R_BUZZER, buzzer);
  rumahBool(R_LED_ALARM, led);
}

/** Menjalankan otomasi kipas berdasarkan suhu dengan histeresis. */
static void applyFan() {
  if (haveTemperature) {
    if (lastTemperature >= FAN_ON_C) {
      fanAuto = true;
    } else if (lastTemperature < FAN_OFF_C) {
      fanAuto = false;
    }
  }
  bool manual = fanManual && heldUntil(fanOverrideUntil);
  bool physical = manual ? fanManual : fanAuto;
  writeOutput(PIN_FAN, physical);
  rumahBool(R_KIPAS, physical);
}

/** Otomasi buka dan tutup garasi. */
static void applyGarage() {
  if (haveDistance && lastDistance < GARAGE_SAFE_CM) {
    garageBlockedUntil = millis() + GARAGE_BLOCK_HOLD_MS;
  }

  if (heldUntil(garageManualUntil)) return;

  if (GARAGE_AUTO_OPEN && !garageOpen && haveDistance && lastDistance < GARAGE_OPEN_CM) {
    garageOpen = true;
    garageOpenedAt = millis();
    applyDoorOutputs();
    rumahBool(R_GARASI, true);
    LOGF("[garasi] mobil terdeteksi %.1f cm, garasi dibuka\n", static_cast<double>(lastDistance));
    return;
  }

  if (!garageOpen) return;
  bool allowClose = millis() - garageOpenedAt >= GARAGE_CLOSE_DELAY_MS;
  if (allowClose && !heldUntil(garageBlockedUntil)) {
    garageOpen = false;
    applyDoorOutputs();
    rumahBool(R_GARASI, false);
    LOGF("[garasi] menutup setelah 10 detik tanpa halangan\n");
  }
}

static void rumahBegin() {
  rumahBase = slotCount;

  addSlot("V0", SLOT_NUMBER);   // R_SUHU
  addSlot("V1", SLOT_NUMBER);   // R_KELEMBAPAN
  addSlot("V2", SLOT_BOOL);     // R_PINTU
  addSlot("V3", SLOT_BOOL);     // R_GARASI
  addSlot("V4", SLOT_NUMBER);   // R_JARAK
  addSlot("V5", SLOT_STATUS);   // R_API
  addSlot("V6", SLOT_BOOL);     // R_BUZZER
  addSlot("V7", SLOT_BOOL);     // R_LED_ALARM
  addSlot("V8", SLOT_BOOL);     // R_KIPAS
  addSlot("V9", SLOT_BOOL);     // R_LAMPU_1
  addSlot("V10", SLOT_BOOL);    // R_LAMPU_2
  addSlot("V11", SLOT_BOOL);    // R_LAMPU_3
  addSlot("V12", SLOT_BOOL);    // R_LAMPU_4
  addSlot("V13", SLOT_BOOL);    // R_LAMPU_5
  addSlot("V14", SLOT_BOOL);    // R_LAMPU_6

  rumahSlots = static_cast<uint8_t>(slotCount - rumahBase);

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_FLAME, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_ALARM_LED, OUTPUT);
  pinMode(PIN_FAN, OUTPUT);

  for (uint8_t i = 0; i < 6; i++) {
    pinMode(PIN_LAMP[i], OUTPUT);
    lampManual[i] = false;
    lampOverrideUntil[i] = 0;
    lampScheduleOn[i] = -1;
    lampScheduleOff[i] = -1;
    applyLamp(i);
  }

  dht.begin();
  servoDoor.attach(PIN_DOOR);
  servoGarage.attach(PIN_GARAGE);
  applyDoorOutputs();

  writeOutput(PIN_BUZZER, false);
  writeOutput(PIN_ALARM_LED, false);
  writeOutput(PIN_FAN, false);

  rumahStatus(R_API, "aman");
  rumahBool(R_PINTU, false);
  rumahBool(R_GARASI, false);
  rumahBool(R_BUZZER, false);
  rumahBool(R_LED_ALARM, false);
  rumahBool(R_KIPAS, false);
}

static void rumahSample() {
  uint32_t now = millis();

  if (now - rumahLastFast >= SAMPLE_FAST_MS) {
    rumahLastFast = now;

    float distance = readDistanceCm();
    if (distance > 0) {
      rumahNumber(R_JARAK, distance);
      lastDistance = distance;
      haveDistance = true;
    }

    bool flame = (digitalRead(PIN_FLAME) == LOW) == FLAME_ACTIVE_LOW;
    if (flame != fireActive) {
      fireActive = flame;
      rumahStatus(R_API, flame ? "bahaya" : "aman");
      applyAlarmOutputs();
      for (uint8_t i = 0; i < 6; i++) applyLamp(i);
      LOGF("[api] status %s\n", flame ? "bahaya" : "aman");
      flushTelemetry();
    }
  }

  if (now - rumahLastSlow >= SAMPLE_SLOW_MS) {
    rumahLastSlow = now;
    float temperature = dht.readTemperature();
    float humidity = dht.readHumidity();

    if (!isnan(temperature)) {
      rumahNumber(R_SUHU, temperature);
      lastTemperature = temperature;
      haveTemperature = true;

      if (temperature >= TEMP_ALERT_C && temperature < TEMP_ALARM_C) {
        LOGF("[suhu] anomali suhu tinggi %.2f C\n", static_cast<double>(temperature));
      }

      if (temperature >= TEMP_ALARM_C && !tempAlarmActive) {
        tempAlarmActive = true;
        buzzerManual = true;
        ledManual = true;
        applyAlarmOutputs();
        LOGF("[suhu] alarm suhu menyala pada %.2f C\n", static_cast<double>(temperature));
      } else if (tempAlarmActive && temperature <= TEMP_ALARM_CLEAR_C) {
        tempAlarmActive = false;
        if (!fireActive) {
          buzzerManual = false;
          ledManual = false;
        }
        applyAlarmOutputs();
        LOGF("[suhu] alarm suhu padam pada %.2f C\n", static_cast<double>(temperature));
      }
    }

    if (!isnan(humidity)) rumahNumber(R_KELEMBAPAN, humidity);
  }
}

static void rumahAutomate() {
  applyFan();
  applyGarage();
  applyAlarmOutputs();
  for (uint8_t i = 0; i < 6; i++) applyLamp(i);
}

static bool rumahSetActuator(uint8_t local, bool on) {
  switch (local) {
    case R_PINTU:
      doorOpen = on;
      applyDoorOutputs();
      rumahBool(R_PINTU, on);
      return true;
    case R_GARASI:
      garageOpen = on;
      garageOpenedAt = millis();
      garageManualUntil = millis() + GARAGE_MANUAL_HOLD_MS;
      applyDoorOutputs();
      rumahBool(R_GARASI, on);
      return true;
    case R_BUZZER:
      buzzerManual = on;
      applyAlarmOutputs();
      return true;
    case R_LED_ALARM:
      ledManual = on;
      applyAlarmOutputs();
      return true;
    case R_KIPAS:
      fanManual = on;
      fanOverrideUntil = millis() + OVERRIDE_HOLD_MS;
      applyFan();
      return true;
    case R_LAMPU_1:
    case R_LAMPU_2:
    case R_LAMPU_3:
    case R_LAMPU_4:
    case R_LAMPU_5:
    case R_LAMPU_6: {
      uint8_t lampIndex = static_cast<uint8_t>(local - R_LAMPU_1);
      lampManual[lampIndex] = on;
      lampOverrideUntil[lampIndex] = millis() + OVERRIDE_HOLD_MS;
      applyLamp(lampIndex);
      return true;
    }
    default:
      return false;
  }
}

static bool rumahPress(uint8_t local) {
  (void)local;
  return false;
}

static void rumahAlarmReset() {
  fireActive = false;
  tempAlarmActive = false;
  buzzerManual = false;
  ledManual = false;
  rumahStatus(R_API, "aman");
  applyAlarmOutputs();
  for (uint8_t i = 0; i < 6; i++) applyLamp(i);
  LOGF("[alarm] alarm rumah direset dari dashboard\n");
}

static bool rumahSchedule(uint8_t local, const String& onAt, const String& offAt) {
  if (local < R_LAMPU_1 || local >= R_LAMPU_1 + 6) return false;

  int onMinute = 0;
  int offMinute = 0;
  if (!parseClock(onAt, onMinute) || !parseClock(offAt, offMinute)) return false;

  uint8_t lampIndex = static_cast<uint8_t>(local - R_LAMPU_1);
  lampScheduleOn[lampIndex] = onMinute;
  lampScheduleOff[lampIndex] = offMinute;
  LOGF("[jadwal] lampu %u padam %02d:%02d sampai %02d:%02d\n", lampIndex + 1, onMinute / 60,
       onMinute % 60, offMinute / 60, offMinute % 60);
  return true;
}

#endif  // HAS_RUMAH

// ============================================================
// BAGIAN 9 — MODUL SEKTOR BELAKANG
// ============================================================

#if HAS_BELAKANG

/**
 * Pin Sektor Belakang. Berbagi board ESP32-S3 dengan Sektor Rumah.
 *
 * GPIO 1 dipakai FC-28 karena berada di ADC1 (S3: GPIO1 sampai GPIO10).
 * GPIO 42 dan 21 dipakai servo pakan serta lampu kandang. GPIO 15 sampai 18
 * sengaja dibiarkan bebas untuk rencana fitur suara/I2S (lihat firmware/README.md).
 */
static const uint8_t PIN_SOIL = 1;
static const uint8_t PIN_PUMP = 2;
static const uint8_t PIN_FEED_SERVO = 42;
static const uint8_t PIN_COOP_LAMP = 21;

/** Indeks lokal channel Sektor Belakang. */
enum : uint8_t {
  B_PAKAN,
  B_STATUS_PAKAN,
  B_TANAH,
  B_POMPA,
  B_KANDANG,
  B_SLOT_COUNT
};

/** Kalibrasi FC-28: nilai ADC mentah saat kering dan saat basah. */
static const int SOIL_RAW_DRY = 3200;
static const int SOIL_RAW_WET = 1200;

/** Ambang penyiraman dan perlindungan pompa. */
static const float SOIL_DRY_PERCENT = 30.0f;
static const float SOIL_WET_PERCENT = 45.0f;
static const uint32_t PUMP_MAX_RUN_MS = 60000;
static const uint32_t PUMP_COOLDOWN_MS = 600000;

/** Jadwal pakan otomatis dalam menit sejak tengah malam. */
static const int FEED_SCHEDULE[3] = {8 * 60, 13 * 60, 18 * 60};

/** Jendela pencegah: pakan dalam 60 menit sebelum jadwal membatalkan jadwal. */
static const uint32_t FEED_SKIP_WINDOW_SEC = 3600;

/** Lama gerakan servo pakan. */
static const uint32_t FEED_MOVE_MS = 700;
static const uint32_t FEED_REST_MS = 700;
static const uint8_t FEED_PUSH_DEG = 90;
static const uint8_t FEED_REST_DEG = 0;

/** Jadwal lampu kandang ayam: menyala 18.00 sampai 06.00. */
static const int COOP_ON_MINUTE = 18 * 60;
static const int COOP_OFF_MINUTE = 6 * 60;

enum FeedState : uint8_t { FEED_IDLE, FEED_PUSHING, FEED_RETURNING };

static uint8_t belakangBase = 0;
static uint8_t belakangSlots = 0;

static ServoOut servoFeed;
static FeedState feedState = FEED_IDLE;
static uint32_t feedStateAt = 0;
static time_t lastFeedEpoch = 0;
static int feedDay = -1;
static uint8_t feedDoneMask = 0;
static bool pumpOn = false;
static bool pumpManual = false;
static bool coopManual = false;
static uint32_t pumpStartedAt = 0;
static uint32_t pumpCooldownUntil = 0;
static uint32_t coopOverrideUntil = 0;
static uint32_t belakangLastFast = 0;
static uint32_t belakangLastSlow = 0;

static void belakangNumber(uint8_t local, float value) {
  addNumber(static_cast<uint8_t>(belakangBase + local), value);
}

static void belakangBool(uint8_t local, bool value) {
  setBool(static_cast<uint8_t>(belakangBase + local), value);
}

static void belakangStatus(uint8_t local, const char* value) {
  setStatus(static_cast<uint8_t>(belakangBase + local), value);
}

static void belakangEvent(uint8_t local, const char* value) {
  setEvent(static_cast<uint8_t>(belakangBase + local), value);
}

/** Memulai siklus pemberian pakan. */
static void startFeed() {
  if (feedState != FEED_IDLE) return;
  feedState = FEED_PUSHING;
  feedStateAt = millis();
  servoFeed.write(FEED_PUSH_DEG);
  belakangStatus(B_STATUS_PAKAN, "memberi");
  LOGF("[pakan] mulai memberi pakan\n");
}

/** Menjalankan mesin status siklus pakan tanpa memblokir loop. */
static void runFeed() {
  if (feedState == FEED_IDLE) return;
  uint32_t now = millis();

  if (feedState == FEED_PUSHING && now - feedStateAt >= FEED_MOVE_MS) {
    servoFeed.write(FEED_REST_DEG);
    feedState = FEED_RETURNING;
    feedStateAt = now;
    return;
  }

  if (feedState == FEED_RETURNING && now - feedStateAt >= FEED_REST_MS) {
    feedState = FEED_IDLE;
    lastFeedEpoch = time(nullptr);
    belakangStatus(B_STATUS_PAKAN, "selesai");
    belakangEvent(B_PAKAN, "feed");
    flushTelemetry();
    LOGF("[pakan] selesai\n");
  }
}

/** Menghitung kelembapan tanah dalam persen dari nilai ADC. */
static float readSoilPercent() {
  int raw = analogRead(PIN_SOIL);
  float span = static_cast<float>(SOIL_RAW_DRY - SOIL_RAW_WET);
  if (span <= 0) return 0;
  float percent = (static_cast<float>(SOIL_RAW_DRY - raw) * 100.0f) / span;
  return clampf(percent, 0.0f, 100.0f);
}

/** Otomasi penyiraman dengan ambang, durasi maksimum, dan jeda. */
static void applyPump(float moisture) {
  uint32_t now = millis();

  if (pumpManual) {
    writeOutput(PIN_PUMP, pumpOn);
    belakangBool(B_POMPA, pumpOn);
    return;
  }

  if (pumpOn) {
    bool done = moisture >= SOIL_WET_PERCENT || now - pumpStartedAt >= PUMP_MAX_RUN_MS;
    if (done) {
      pumpOn = false;
      pumpCooldownUntil = now + PUMP_COOLDOWN_MS;
      writeOutput(PIN_PUMP, false);
      belakangBool(B_POMPA, false);
      LOGF("[pompa] berhenti pada %.1f%%, jeda 10 menit\n", static_cast<double>(moisture));
    }
    return;
  }

  if (moisture < SOIL_DRY_PERCENT && !heldUntil(pumpCooldownUntil)) {
    pumpOn = true;
    pumpStartedAt = now;
    writeOutput(PIN_PUMP, true);
    belakangBool(B_POMPA, true);
    LOGF("[pompa] menyala pada %.1f%%\n", static_cast<double>(moisture));
  }
}

/** Menyelaraskan lampu kandang dengan jadwal atau override manual. */
static void applyCoopLamp() {
  bool desired;
  if (heldUntil(coopOverrideUntil)) {
    desired = coopManual;
  } else {
    int nowMinute = minuteOfDay();
    desired = nowMinute < 0 ? false : insideWindow(nowMinute, COOP_ON_MINUTE, COOP_OFF_MINUTE);
  }
  writeOutput(PIN_COOP_LAMP, desired);
  belakangBool(B_KANDANG, desired);
}

/** True bila jadwal pakan ke-n sudah waktunya dan belum dijalankan hari ini. */
static bool feedDue(uint8_t index, int nowMinute) {
  if (nowMinute != FEED_SCHEDULE[index]) return false;
  if (feedDoneMask & (1u << index)) return false;

  if (lastFeedEpoch != 0 &&
      time(nullptr) - lastFeedEpoch < static_cast<time_t>(FEED_SKIP_WINDOW_SEC)) {
    LOGF("[pakan] jadwal %u dilewati, sudah diberi dalam 60 menit terakhir\n", index + 1);
    feedDoneMask |= (1u << index);
    return false;
  }
  return true;
}

static void belakangBegin() {
  belakangBase = slotCount;

  addSlot("V15", SLOT_EVENT);   // B_PAKAN
  addSlot("V16", SLOT_STATUS);  // B_STATUS_PAKAN
  addSlot("V17", SLOT_NUMBER);  // B_TANAH
  addSlot("V18", SLOT_BOOL);    // B_POMPA
  addSlot("V19", SLOT_BOOL);    // B_KANDANG

  belakangSlots = static_cast<uint8_t>(slotCount - belakangBase);

  pinMode(PIN_SOIL, INPUT);
  pinMode(PIN_PUMP, OUTPUT);
  pinMode(PIN_COOP_LAMP, OUTPUT);

  // FC-28 mengeluarkan tegangan 0–3,3 V; atenuasi 11 dB memberi rentang penuh.
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_SOIL, ADC_11db);

  servoFeed.attach(PIN_FEED_SERVO);
  servoFeed.write(FEED_REST_DEG);

  writeOutput(PIN_PUMP, false);
  writeOutput(PIN_COOP_LAMP, false);

  belakangStatus(B_STATUS_PAKAN, "siap");
  belakangBool(B_POMPA, false);
  belakangBool(B_KANDANG, false);
}

static void belakangSample() {
  uint32_t now = millis();

  if (now - belakangLastSlow >= SAMPLE_SLOW_MS) {
    belakangLastSlow = now;
    belakangNumber(B_TANAH, readSoilPercent());
  }

  if (now - belakangLastFast >= SAMPLE_FAST_MS) {
    belakangLastFast = now;
    runFeed();
  }
}

static void belakangAutomate() {
  float moisture = slots[belakangBase + B_TANAH].last;
  applyPump(moisture);
  applyCoopLamp();

  int nowMinute = minuteOfDay();
  if (nowMinute < 0) return;

  int today = dayIndex();
  if (today != feedDay) {
    feedDay = today;
    feedDoneMask = 0;
  }

  for (uint8_t i = 0; i < 3; i++) {
    if (!feedDue(i, nowMinute)) continue;
    feedDoneMask |= (1u << i);
    startFeed();
  }
}

static bool belakangSetActuator(uint8_t local, bool on) {
  switch (local) {
    case B_POMPA:
      pumpManual = true;
      pumpOn = on;
      if (!on) pumpCooldownUntil = millis() + PUMP_COOLDOWN_MS;
      writeOutput(PIN_PUMP, on);
      belakangBool(B_POMPA, on);
      return true;
    case B_KANDANG:
      coopManual = on;
      coopOverrideUntil = millis() + OVERRIDE_HOLD_MS;
      applyCoopLamp();
      return true;
    default:
      return false;
  }
}

static bool belakangPress(uint8_t local) {
  if (local != B_PAKAN) return false;
  if (feedState != FEED_IDLE) return false;
  startFeed();
  return true;
}

static void belakangAlarmReset() {
  pumpManual = false;
  pumpOn = false;
  pumpCooldownUntil = 0;
  writeOutput(PIN_PUMP, false);
  belakangBool(B_POMPA, false);
  belakangStatus(B_STATUS_PAKAN, "siap");
  LOGF("[alarm] status pakan dan pompa direset\n");
}

static bool belakangSchedule(uint8_t local, const String& onAt, const String& offAt) {
  (void)local;
  (void)onAt;
  (void)offAt;
  return false;
}

#endif  // HAS_BELAKANG

// ============================================================
// BAGIAN 10 — MODUL SEKTOR JALAN
// ============================================================

#if HAS_JALAN

/**
 * Pin Sektor Jalan (ESP32-DevKit V1).
 *
 * GPIO 6 sampai 11 dipakai flash internal sehingga tidak boleh dipakai.
 * GPIO 34 dan 35 hanya bisa jadi masukan, cocok untuk sensor digital KY-037.
 */
static const uint8_t PIN_BARRIER = 13;
static const uint8_t PIN_CLAP = 34;
static const uint8_t PIN_RED = 25;
static const uint8_t PIN_YELLOW = 26;
static const uint8_t PIN_GREEN = 27;

/** Indeks lokal channel Sektor Jalan. */
enum : uint8_t { J_LAMPU_RYG, J_PALANG, J_TEPUK, J_SLOT_COUNT };

/** Durasi fase lampu lalu lintas. */
static const uint32_t RYG_RED_MS = 15000;
static const uint32_t RYG_YELLOW_MS = 5000;
static const uint32_t RYG_GREEN_MS = 15000;

/** Pengaman palang pintu. */
static const uint32_t BARRIER_CLOSE_DELAY_MS = 10000;
static const uint32_t CLAP_DEBOUNCE_MS = 1000;
static const uint32_t CLAP_REFRACTORY_MS = 10000;
static const uint8_t J_SERVO_CLOSED_DEG = 0;
static const uint8_t J_SERVO_OPEN_DEG = 90;

/** True bila modul KY-037 memberi level LOW saat ada tepukan. */
static const bool CLAP_ACTIVE_LOW = true;

enum RygState : uint8_t { RYG_RED, RYG_YELLOW, RYG_GREEN };

static uint8_t jalanBase = 0;
static uint8_t jalanSlots = 0;

static ServoOut servoBarrier;
static RygState rygState = RYG_RED;
static uint32_t rygChangedAt = 0;
static bool barrierOpen = false;
static uint32_t barrierOpenedAt = 0;
static bool lastClapLevel = false;
static uint32_t lastClapAt = 0;
static uint32_t lastBarrierAt = 0;
static uint32_t jalanLastFast = 0;

static void jalanStatus(uint8_t local, const char* value) {
  setStatus(static_cast<uint8_t>(jalanBase + local), value);
}

static void jalanBool(uint8_t local, bool value) {
  setBool(static_cast<uint8_t>(jalanBase + local), value);
}

static void jalanEvent(uint8_t local, const char* value) {
  setEvent(static_cast<uint8_t>(jalanBase + local), value);
}

/** Menulis ketiga LED sesuai fase aktif dan memperbarui channel status. */
static void applyTrafficLight() {
  writeOutput(PIN_RED, rygState == RYG_RED);
  writeOutput(PIN_YELLOW, rygState == RYG_YELLOW);
  writeOutput(PIN_GREEN, rygState == RYG_GREEN);
  jalanStatus(J_LAMPU_RYG,
              rygState == RYG_RED ? "red" : (rygState == RYG_YELLOW ? "yellow" : "green"));
}

/** Memajukan fase lampu lalu lintas berdasarkan durasi tiap fase. */
static void runTrafficLight() {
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
}

/** Membuka palang pintu. */
static void openBarrier() {
  barrierOpen = true;
  barrierOpenedAt = millis();
  servoBarrier.write(J_SERVO_OPEN_DEG);
  jalanBool(J_PALANG, true);
}

/** Menutup palang pintu. */
static void closeBarrier() {
  barrierOpen = false;
  servoBarrier.write(J_SERVO_CLOSED_DEG);
  jalanBool(J_PALANG, false);
}

static void jalanBegin() {
  jalanBase = slotCount;

  addSlot("V0", SLOT_STATUS);  // J_LAMPU_RYG
  addSlot("V1", SLOT_BOOL);    // J_PALANG
  addSlot("V2", SLOT_EVENT);   // J_TEPUK

  jalanSlots = static_cast<uint8_t>(slotCount - jalanBase);

  pinMode(PIN_CLAP, INPUT);
  pinMode(PIN_RED, OUTPUT);
  pinMode(PIN_YELLOW, OUTPUT);
  pinMode(PIN_GREEN, OUTPUT);
  servoBarrier.attach(PIN_BARRIER);
  servoBarrier.write(J_SERVO_CLOSED_DEG);

  rygState = RYG_RED;
  rygChangedAt = millis();
  applyTrafficLight();

  jalanBool(J_PALANG, false);
}

static void jalanSample() {
  uint32_t now = millis();
  if (now - jalanLastFast < SAMPLE_FAST_MS) return;
  jalanLastFast = now;

  bool level = (digitalRead(PIN_CLAP) == LOW) == CLAP_ACTIVE_LOW;
  if (level && !lastClapLevel && now - lastBarrierAt >= CLAP_REFRACTORY_MS &&
      now - lastClapAt >= CLAP_DEBOUNCE_MS) {
    lastClapAt = now;
    lastBarrierAt = now;
    jalanEvent(J_TEPUK, "clap");
    openBarrier();
    LOGF("[palang] tepukan terdeteksi, palang dibuka\n");
  }
  lastClapLevel = level;
}

static void jalanAutomate() {
  runTrafficLight();
  if (barrierOpen && millis() - barrierOpenedAt >= BARRIER_CLOSE_DELAY_MS) {
    closeBarrier();
    LOGF("[palang] menutup otomatis setelah 10 detik\n");
  }
}

static bool jalanSetActuator(uint8_t local, bool on) {
  if (local != J_PALANG) return false;
  lastBarrierAt = millis();
  if (on) {
    openBarrier();
  } else {
    closeBarrier();
  }
  return true;
}

static bool jalanPress(uint8_t local) {
  (void)local;
  return false;
}

static void jalanAlarmReset() {
  LOGF("[alarm] tidak ada alarm pada sektor jalan\n");
}

static bool jalanSchedule(uint8_t local, const String& onAt, const String& offAt) {
  (void)local;
  (void)onAt;
  (void)offAt;
  return false;
}

#endif  // HAS_JALAN

// ============================================================
// BAGIAN 11 — MODUL SEKTOR UMUM
// ============================================================

#if HAS_UMUM

/**
 * Pin sensor getaran SW-420 (ESP32-DevKit V1).
 * GPIO 35 hanya bisa jadi masukan, cukup untuk keluaran digital SW-420.
 */
static const uint8_t PIN_VIBRATION = 35;

/** Indeks lokal channel Sektor Umum. */
enum : uint8_t { U_GEMPA, U_STATUS_GEMPA, U_SLOT_COUNT };

/** Waktu tahan minimum antar laporan getaran dan waktu tenang sebelum aman. */
static const uint32_t VIBRATION_REFRACTORY_MS = 5000;
static const uint32_t VIBRATION_QUIET_MS = 10000;

static uint8_t umumBase = 0;
static uint8_t umumSlots = 0;

static bool lastVibrationLevel = false;
static uint32_t lastVibrationAt = 0;
static uint32_t lastVibrationReportAt = 0;
static bool quakeActive = false;
static uint32_t umumLastFast = 0;

static void umumStatus(uint8_t local, const char* value) {
  setStatus(static_cast<uint8_t>(umumBase + local), value);
}

static void umumEvent(uint8_t local, const char* value) {
  setEvent(static_cast<uint8_t>(umumBase + local), value);
}

static void umumBegin() {
  umumBase = slotCount;

  addSlot("V3", SLOT_EVENT);   // U_GEMPA
  addSlot("V4", SLOT_STATUS);  // U_STATUS_GEMPA

  umumSlots = static_cast<uint8_t>(slotCount - umumBase);

  pinMode(PIN_VIBRATION, INPUT);
  umumStatus(U_STATUS_GEMPA, "aman");
}

static void umumSample() {
  uint32_t now = millis();
  if (now - umumLastFast < SAMPLE_FAST_MS) return;
  umumLastFast = now;

  bool level = digitalRead(PIN_VIBRATION) == HIGH;
  if (level && !lastVibrationLevel && now - lastVibrationReportAt >= VIBRATION_REFRACTORY_MS) {
    lastVibrationReportAt = now;
    lastVibrationAt = now;
    quakeActive = true;
    umumEvent(U_GEMPA, "getar");
    umumStatus(U_STATUS_GEMPA, "getar");
    LOGF("[gempa] getaran berlebih terdeteksi\n");
    flushTelemetry();
  }
  lastVibrationLevel = level;
}

static void umumAutomate() {
  if (!quakeActive) return;
  if (millis() - lastVibrationAt < VIBRATION_QUIET_MS) return;
  quakeActive = false;
  umumStatus(U_STATUS_GEMPA, "aman");
  LOGF("[gempa] kondisi kembali aman\n");
  flushTelemetry();
}

static bool umumSetActuator(uint8_t local, bool on) {
  (void)local;
  (void)on;
  return false;
}

static bool umumPress(uint8_t local) {
  (void)local;
  return false;
}

static void umumAlarmReset() {
  quakeActive = false;
  umumStatus(U_STATUS_GEMPA, "aman");
  LOGF("[alarm] status gempa direset\n");
}

static bool umumSchedule(uint8_t local, const String& onAt, const String& offAt) {
  (void)local;
  (void)onAt;
  (void)offAt;
  return false;
}

#endif  // HAS_UMUM

// ============================================================
// BAGIAN 12 — PERAKITAN BOARD
// ============================================================

/** Merakit semua modul yang dimiliki board ini dan mengembalikan namanya. */
static const char* boardBegin() {
#if HAS_RUMAH
  rumahBegin();
#endif
#if HAS_BELAKANG
  belakangBegin();
#endif
#if HAS_JALAN
  jalanBegin();
#endif
#if HAS_UMUM
  umumBegin();
#endif

#if HAS_RUMAH && HAS_BELAKANG
  return "Rumah+Belakang (ESP32-S3)";
#elif HAS_JALAN && HAS_UMUM
  return "Jalan+Umum (ESP32-DevKit V1)";
#else
  return "board tidak dikenal";
#endif
}

static void boardSample() {
#if HAS_RUMAH
  rumahSample();
#endif
#if HAS_BELAKANG
  belakangSample();
#endif
#if HAS_JALAN
  jalanSample();
#endif
#if HAS_UMUM
  umumSample();
#endif
}

static void boardAutomate() {
#if HAS_RUMAH
  rumahAutomate();
#endif
#if HAS_BELAKANG
  belakangAutomate();
#endif
#if HAS_JALAN
  jalanAutomate();
#endif
#if HAS_UMUM
  umumAutomate();
#endif
}

/**
 * Meneruskan perintah aktuator ke modul pemilik channel.
 *
 * @param index - indeks slot global.
 * @param on - nilai yang diminta dashboard.
 * @returns true bila perintah diterapkan.
 */
static bool boardSetActuator(uint8_t index, bool on) {
#if HAS_RUMAH
  if (index >= rumahBase && index < rumahBase + rumahSlots) {
    return rumahSetActuator(static_cast<uint8_t>(index - rumahBase), on);
  }
#endif
#if HAS_BELAKANG
  if (index >= belakangBase && index < belakangBase + belakangSlots) {
    return belakangSetActuator(static_cast<uint8_t>(index - belakangBase), on);
  }
#endif
#if HAS_JALAN
  if (index >= jalanBase && index < jalanBase + jalanSlots) {
    return jalanSetActuator(static_cast<uint8_t>(index - jalanBase), on);
  }
#endif
#if HAS_UMUM
  if (index >= umumBase && index < umumBase + umumSlots) {
    return umumSetActuator(static_cast<uint8_t>(index - umumBase), on);
  }
#endif
  return false;
}

/**
 * Meneruskan penekanan tombol ke modul pemilik channel.
 *
 * @param index - indeks slot global.
 * @returns true bila aksi dijalankan.
 */
static bool boardPress(uint8_t index) {
#if HAS_RUMAH
  if (index >= rumahBase && index < rumahBase + rumahSlots) {
    return rumahPress(static_cast<uint8_t>(index - rumahBase));
  }
#endif
#if HAS_BELAKANG
  if (index >= belakangBase && index < belakangBase + belakangSlots) {
    return belakangPress(static_cast<uint8_t>(index - belakangBase));
  }
#endif
#if HAS_JALAN
  if (index >= jalanBase && index < jalanBase + jalanSlots) {
    return jalanPress(static_cast<uint8_t>(index - jalanBase));
  }
#endif
#if HAS_UMUM
  if (index >= umumBase && index < umumBase + umumSlots) {
    return umumPress(static_cast<uint8_t>(index - umumBase));
  }
#endif
  return false;
}

/**
 * Meneruskan jadwal ke modul pemilik channel.
 *
 * @param index - indeks slot global.
 * @returns true bila jadwal diterapkan.
 */
static bool boardSchedule(uint8_t index, const String& onAt, const String& offAt) {
#if HAS_RUMAH
  if (index >= rumahBase && index < rumahBase + rumahSlots) {
    return rumahSchedule(static_cast<uint8_t>(index - rumahBase), onAt, offAt);
  }
#endif
#if HAS_BELAKANG
  if (index >= belakangBase && index < belakangBase + belakangSlots) {
    return belakangSchedule(static_cast<uint8_t>(index - belakangBase), onAt, offAt);
  }
#endif
#if HAS_JALAN
  if (index >= jalanBase && index < jalanBase + jalanSlots) {
    return jalanSchedule(static_cast<uint8_t>(index - jalanBase), onAt, offAt);
  }
#endif
#if HAS_UMUM
  if (index >= umumBase && index < umumBase + umumSlots) {
    return umumSchedule(static_cast<uint8_t>(index - umumBase), onAt, offAt);
  }
#endif
  return false;
}

/** Mereset alarm pada semua modul yang dimiliki board ini. */
static void boardAlarmReset() {
#if HAS_RUMAH
  rumahAlarmReset();
#endif
#if HAS_BELAKANG
  belakangAlarmReset();
#endif
#if HAS_JALAN
  jalanAlarmReset();
#endif
#if HAS_UMUM
  umumAlarmReset();
#endif
}

// ============================================================
// BAGIAN 13 — ANTREAN ACK DAN EKSEKUSI PERINTAH
// ============================================================

static String ackQueue[MAX_ACKS];
static uint8_t ackCount = 0;

/**
 * Menyimpan ID perintah yang sudah dieksekusi untuk di-ack pada paket berikutnya.
 *
 * @param id - ID perintah berbentuk `cmd_...`.
 */
static void queueAck(const String& id) {
  if (id.length() == 0) return;
  if (ackCount >= MAX_ACKS) {
    for (uint8_t i = 1; i < MAX_ACKS; i++) ackQueue[i - 1] = ackQueue[i];
    ackCount = MAX_ACKS - 1;
  }
  ackQueue[ackCount++] = id;
}

/** Menyusun array JSON berisi ack yang tertunda. */
static String buildAcksJson() {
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
 * Mengeksekusi satu perintah dari dashboard.
 *
 * @param command - perintah hasil parsing.
 * @returns true bila perintah berhasil diterapkan dan layak di-ack.
 */
static bool applyCommand(const Command& command) {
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
    bool applied = boardSetActuator(static_cast<uint8_t>(index), value);
    LOGF("[cmd] %s %s = %s -> %s\n", command.type.c_str(), command.channel.c_str(),
         value ? "true" : "false", applied ? "diterapkan" : "ditolak");
    return applied;
  }

  if (command.type == "button.press") {
    int index = findSlot(command.channel);
    if (index < 0) return false;
    bool applied = boardPress(static_cast<uint8_t>(index));
    LOGF("[cmd] button.press %s -> %s\n", command.channel.c_str(),
         applied ? "diterapkan" : "ditolak");
    return applied;
  }

  if (command.type == "alarm.reset") {
    boardAlarmReset();
    LOGF("[cmd] alarm.reset diterapkan\n");
    return true;
  }

  if (command.type == "schedule.set") {
    int index = findSlot(command.channel);
    if (index < 0) return false;
    bool applied = boardSchedule(static_cast<uint8_t>(index), command.onAt, command.offAt);
    LOGF("[cmd] schedule.set %s -> %s\n", command.channel.c_str(),
         applied ? "diterapkan" : "ditolak");
    return applied;
  }

  LOGF("[cmd] tipe %s tidak didukung\n", command.type.c_str());
  return false;
}

/**
 * Menangani isi respons telemetri: mengeksekusi perintah dan mencatat ack.
 *
 * @param body - isi respons server.
 */
static void handleResponse(const String& body) {
  Command commands[MAX_COMMANDS];
  uint8_t count = parseCommands(body, commands, MAX_COMMANDS);
  if (count > 0) LOGF("[http] %u perintah diterima\n", count);
  for (uint8_t i = 0; i < count; i++) {
    if (applyCommand(commands[i])) queueAck(commands[i].id);
  }
}

// ============================================================
// BAGIAN 14 — SIKLUS PENGIRIMAN
// ============================================================

/** Mengosongkan akumulator setelah paket berhasil terkirim. */
static void resetWindow(uint32_t now) {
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
static void persistSeqIfDue() {
  sendsSincePersist++;
  if (sendsSincePersist < SEQ_PERSIST_EVERY) return;
  sendsSincePersist = 0;
  prefs.putULong("seq", static_cast<unsigned long>(seq));
}

/**
 * Mengirim telemetri bila memungkinkan dan memproses perintah pada respons.
 *
 * @returns true bila paket diterima server.
 */
static bool flushTelemetry() {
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
    handleResponse(response);
    resetWindow(now);
    persistSeqIfDue();
    return true;
  }

  // Paket gagal terkirim: nomor seq dikembalikan agar percobaan ulang tetap
  // idempoten di sisi server.
  seq -= 1;
  LOGF("[http] gagal, kode %d\n", code);
  return false;
}

// ============================================================
// BAGIAN 15 — SETUP DAN LOOP
// ============================================================

void setup() {
  Serial.begin(115200);
  delay(200);
  LOGF("\n=== Sentra firmware %s ===\n", FIRMWARE_VERSION);
  LOGF("[boot] board=%s\n", boardBegin());
  LOGF("[boot] device_id=%s, jumlah channel=%u\n", DEVICE_ID, slotCount);

  prefs.begin("sentra", false);
  seq = static_cast<uint32_t>(prefs.getULong("seq", 0)) + SEQ_BOOT_GAP;
  LOGF("[boot] seq mulai dari %lu\n", static_cast<unsigned long>(seq));

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

#if SENTRA_USE_TLS && SENTRA_TLS_INSECURE
  netTls.setInsecure();
  LOGF("[tls] verifikasi sertifikat dimatikan\n");
#endif

  windowStart = millis();
  lastAttemptAt = 0;
}

void loop() {
  ensureWifi();
  ensureTime();

  boardSample();
  boardAutomate();

  if (lastAttemptAt == 0 || millis() - lastAttemptAt >= SEND_INTERVAL_MS) {
    flushTelemetry();
  }

  delay(5);
}
