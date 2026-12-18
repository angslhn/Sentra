/*!
 * Firmware Sentra — ESP32-S3
 * Perangkat : dev_rumah
 * Sektor    : Rumah + Belakang
 *
 * ------------------------------------------------------------------
 * ALUR KERJA
 * ------------------------------------------------------------------
 * 1. Saat boot, firmware menyiapkan pin, servo, dan seluruh channel.
 * 2. Sensor cepat (jarak, api) dibaca tiap SAMPLE_FAST_MS.
 *    DHT22 dan FC-28 dibaca tiap SAMPLE_SLOW_MS karena butuh konversi.
 * 3. Nilai tiap channel diringkas per jendela (v, avg, min, max, n).
 * 4. Tiap SEND_INTERVAL_MS, satu POST /api/telemetry dikirim berisi
 *    seluruh channel perangkat ini.
 * 5. Kejadian kritis (api menyala, pakan selesai) dikirim segera tanpa
 *    menunggu jendela.
 * 6. Respons POST berisi daftar perintah dan flag `gempa` (true/false) dari
 *    API. Perintah dieksekusi, lalu ID-nya di-ack pada paket telemetri
 *    berikutnya.
 * 7. Semua otomasi berjalan di perangkat. WiFi atau server mati tidak
 *    mematikan otomasi; hanya pengiriman data yang tertunda.
 * 8. Saat `gempa` bernilai true, alarm + LED merah menyala dan seluruh lampu
 *    putih dipaksa menyala. Kebakaran (api) tetap memadamkan seluruh lampu
 *    putih karena prioritas keselamatan kebakaran (skenario konslet).
 *
 * ------------------------------------------------------------------
 * MAU MENGUBAH APA?
 * ------------------------------------------------------------------
 * - Derajat servo, ambang suhu, jadwal, level HIGH/LOW keluaran:
 *   lihat BAGIAN 1 — PENGATURAN di bawah. Semua nilai yang boleh
 *   diotak-atik ada di situ.
 * - Nomor pin: lihat BAGIAN 2 — PETA PIN.
 * - WiFi, alamat server, kredensial perangkat: lihat config.h.
 *
 * Library yang dipakai: hanya ESP32 core dan DHT_kxn (API Adafruit DHT).
 * Servo digerakkan lewat LEDC bawaan core, bukan library ESP32Servo.
 */

#if __has_include("config.h")
#include "config.h"
#else
#error "config.h belum ada. Salin config.h.example menjadi config.h lalu isi WiFi dan kredensial perangkat."
#endif

#include <Arduino.h>
#include <DHT.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <math.h>
#include <time.h>

// ============================================================
// BAGIAN 1 — PENGATURAN
// Semua nilai yang wajar diubah ada di sini. Setelah mengubah,
// cukup upload ulang; tidak ada yang perlu diubah di server.
// ============================================================

// ------------------------------------------------------------
// 1.1 WAKTU
// ------------------------------------------------------------
const uint32_t SAMPLE_FAST_MS = 1000;    // jarak mobil dan sensor api
const uint32_t SAMPLE_SLOW_MS = 2000;    // DHT22 dan FC-28
const uint32_t SEND_INTERVAL_MS = 10000; // jeda antar paket telemetri
const uint32_t OVERRIDE_HOLD_MS = 3600000UL; // override dashboard: 1 jam
const uint32_t SEQ_SAVE_EVERY = 30;      // simpan seq ke NVS tiap 30 paket
const uint32_t SEQ_BOOT_GAP = 40;        // lompatan seq saat boot
const uint32_t MIN_SEND_GAP_MS = 500;    // jeda minimum antar percobaan POST
const uint32_t WIFI_RETRY_MS = 5000;     // jeda percobaan sambung ulang WiFi

// ------------------------------------------------------------
// 1.2 SERVO
// Ubah derajat di sini bila servo berputar ke arah yang salah
// atau tidak sampai menutup penuh.
// ------------------------------------------------------------
const uint16_t SERVO_MIN_US = 500;   // pulsa untuk 0 derajat
const uint16_t SERVO_MAX_US = 2400;  // pulsa untuk 180 derajat

const uint8_t DOOR_CLOSED_DEG = 90;  // pintu depan tertutup
const uint8_t DOOR_OPEN_DEG = 0;     // pintu depan terbuka
const uint8_t GARAGE_CLOSED_DEG = 0; // garasi tertutup
const uint8_t GARAGE_OPEN_DEG = 90;  // garasi terbuka

const uint8_t FEED_REST_DEG = 90;     // posisi diam dispenser pakan
const uint8_t FEED_PUSH_DEG = 0;      // posisi mendorong pakan
const uint16_t FEED_PUSH_MS = 1500;   // lama mendorong
const uint16_t FEED_RETURN_MS = 1500; // lama kembali ke posisi diam

// ------------------------------------------------------------
// 1.3 LEVEL AKTIF KELUARAN (HIGH / LOW)
// Modul relay biasanya aktif-LOW. Bila perangkat menyala saat
// seharusnya mati, tukar nilai di baris yang bersangkutan.
// ------------------------------------------------------------
const uint8_t BUZZER_ACTIVE_LEVEL = HIGH;
const uint8_t ALARM_LED_ACTIVE_LEVEL = HIGH;
const uint8_t FAN_ACTIVE_LEVEL = HIGH;
const uint8_t LAMP_ACTIVE_LEVEL = HIGH;
const uint8_t PUMP_ACTIVE_LEVEL = HIGH;
const uint8_t COOP_LAMP_ACTIVE_LEVEL = HIGH;

// ------------------------------------------------------------
// 1.4 LEVEL AKTIF SENSOR
// true  = modul memberi level LOW saat kejadian terdeteksi
// false = modul memberi level HIGH saat kejadian terdeteksi
// ------------------------------------------------------------
const bool FLAME_ACTIVE_LOW = false; // modul KY-026 dipakai aktif-HIGH

// ------------------------------------------------------------
// 1.5 SUHU DAN KIPAS
// ------------------------------------------------------------
const float FAN_ON_C = 32.0;           // kipas menyala mulai suhu ini
const float FAN_OFF_C = 31.0;          // kipas mati di bawah suhu ini
const float TEMP_REPORT_C = 40.0;      // batas laporan suhu tinggi
const float TEMP_ALARM_C = 50.0;       // alarm dapur menyala
const float TEMP_ALARM_CLEAR_C = 48.0; // alarm dapur padam
const uint32_t ALARM_BLINK_MS = 300;   // jeda kedip LED alarm

// ------------------------------------------------------------
// 1.6 GARASI
// ------------------------------------------------------------
const float GARAGE_OPEN_CM = 100.0;             // mobil terdeteksi
const float GARAGE_SAFE_CM = 20.0;              // ada halangan di bawah palang
const uint32_t GARAGE_CLOSE_DELAY_MS = 10000;   // tutup 10 detik setelah buka
const uint32_t GARAGE_BLOCK_HOLD_MS = 3000;     // tahan tutup saat ada halangan
const uint32_t GARAGE_MANUAL_HOLD_MS = 60000;   // override garasi 60 detik
const bool GARAGE_AUTO_OPEN = true;             // false = hanya pengaman tutup

// ------------------------------------------------------------
// 1.7 LAMPU PUTIH
// Bawaan: padam pukul 06.00 sampai 17.00, menyala di luar itu.
// ------------------------------------------------------------
const int LAMP_OFF_FROM_MINUTE = 6 * 60;
const int LAMP_OFF_UNTIL_MINUTE = 17 * 60;

// ------------------------------------------------------------
// 1.8 PAKAN IKAN
// ------------------------------------------------------------
const int FEED_SCHEDULE_MINUTE[3] = {8 * 60, 13 * 60, 18 * 60};
const uint8_t FEED_SCHEDULE_COUNT = 3;
const int FEED_WINDOW_MINUTES = 5;         // toleransi menit jadwal
const uint32_t FEED_SKIP_WINDOW_SEC = 3600; // pakan manual membatalkan jadwal

// ------------------------------------------------------------
// 1.9 PENYIRAMAN
// Kalibrasi SOIL_RAW_DRY dan SOIL_RAW_WET dengan tanah asli:
// baca nilai ADC saat tanah kering, lalu saat tanah basah.
// ------------------------------------------------------------
const int SOIL_RAW_DRY = 3200;
const int SOIL_RAW_WET = 1200;
const float SOIL_DRY_PERCENT = 30.0;   // pompa menyala di bawah ini
const float SOIL_WET_PERCENT = 45.0;   // pompa mati di atas ini
const uint32_t PUMP_MAX_RUN_MS = 60000;    // pengaman pompa: 60 detik
const uint32_t PUMP_COOLDOWN_MS = 600000;  // jeda 10 menit setelah menyiram

// ------------------------------------------------------------
// 1.10 LAMPU KANDANG AYAM
// ------------------------------------------------------------
const int COOP_ON_MINUTE = 18 * 60;  // menyala pukul 18.00
const int COOP_OFF_MINUTE = 6 * 60;  // padam pukul 06.00

// ------------------------------------------------------------
// 1.11 PROTOKOL (biasanya tidak perlu diubah)
// ------------------------------------------------------------
const uint8_t MAX_COMMANDS = 10;
const uint8_t MAX_ACKS = 16;
const uint32_t MIN_WINDOW_MS = 1000;
const uint32_t MAX_WINDOW_MS = 3600000UL;
const uint8_t MAX_SLOTS = 20;

// ============================================================
// BAGIAN 2 — PETA PIN
// ============================================================

const uint8_t PIN_DHT = 4;
const uint8_t PIN_TRIG = 5;
const uint8_t PIN_ECHO = 6;
const uint8_t PIN_FLAME = 7;
const uint8_t PIN_DOOR = 8;
const uint8_t PIN_GARAGE = 9;
const uint8_t PIN_BUZZER = 10;
const uint8_t PIN_ALARM_LED = 11;
const uint8_t PIN_FAN = 12;
const uint8_t PIN_LAMP[6] = {13, 14, 47, 39, 40, 41}; // 38/48 dihindari: LED RGB onboard
// Nama lampu putih sesuai label channel di dashboard (V9 sampai V14).
const char* const LAMP_NAMES[6] = {"dapur 1", "ruang tengah", "kamar",
                                   "dapur 2", "garasi",       "depan"};

const uint8_t PIN_SOIL = 1;      // ADC1
const uint8_t PIN_PUMP = 2;
const uint8_t PIN_FEED_SERVO = 42;
const uint8_t PIN_COOP_LAMP = 21;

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
  B_PAKAN,
  B_STATUS_PAKAN,
  B_TANAH,
  B_POMPA,
  B_KANDANG,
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

/** Membatasi nilai ke rentang tertentu. */
float clampf(float value, float low, float high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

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

/** True bila waktu sudah tersinkron dan layak dipakai untuk jadwal. */
bool timeSynced() {
  return time(nullptr) > 1700000000;
}

/** Menit sejak tengah malam pada zona waktu perangkat, atau -1 bila belum sinkron. */
int minuteOfDay() {
  if (!timeSynced()) return -1;
  time_t now = time(nullptr) + TIMEZONE_OFFSET_SECONDS;
  return static_cast<int>((now % 86400L) / 60L);
}

/** Hari ke-berapa sejak epoch, untuk penanda jadwal harian. */
int dayIndex() {
  if (!timeSynced()) return -1;
  time_t now = time(nullptr) + TIMEZONE_OFFSET_SECONDS;
  return static_cast<int>(now / 86400L);
}

/**
 * Mengurai jam "HH:MM" menjadi menit sejak tengah malam.
 *
 * @param text - teks jam.
 * @param out  - keluaran menit.
 * @returns true bila bentuknya sah.
 */
bool parseClock(const String& text, int& out) {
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

/** True bila nowMinute berada di dalam jendela [start, end) yang boleh melewati tengah malam. */
bool insideWindow(int nowMinute, int startMinute, int endMinute) {
  if (startMinute == endMinute) return false;
  if (startMinute < endMinute) return nowMinute >= startMinute && nowMinute < endMinute;
  return nowMinute >= startMinute || nowMinute < endMinute;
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

/** Menambahkan satu sampel ke akumulator channel angka. */
void addNumber(uint8_t index, float value) {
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
// BAGIAN 8 — SEKTOR RUMAH
// ============================================================

DHT dht(PIN_DHT, DHT22);
ServoOut servoDoor;
ServoOut servoGarage;

bool fireActive = false;
bool quakeActive = false;
bool quakeReportPending = false;
bool buzzerManual = false;
bool ledManual = false;
bool tempAlarmActive = false;
bool fanAuto = false;
bool fanManual = false;
bool doorOpen = false;
bool garageOpen = false;
bool haveTemperature = false;
bool haveDistance = false;
float lastTemperature = 0;
float lastDistance = -1.0f;
bool blinkOn = false;
int lampScheduleOn[6];
int lampScheduleOff[6];
uint32_t fanOverrideUntil = 0;
uint32_t garageManualUntil = 0;
uint32_t garageOpenedAt = 0;
uint32_t garageBlockedUntil = 0;
uint32_t lampOverrideUntil[6];
bool lampManual[6];
uint32_t blinkAt = 0;
uint32_t rumahLastFast = 0;
uint32_t rumahLastSlow = 0;

/** Membaca jarak HC-SR04 dalam cm; -1 bila tidak ada pantulan. */
float readDistanceCm() {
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
void applyDoorOutputs() {
  servoDoor.write(doorOpen ? DOOR_OPEN_DEG : DOOR_CLOSED_DEG);
  servoGarage.write(garageOpen ? GARAGE_OPEN_DEG : GARAGE_CLOSED_DEG);
}

/**
 * Menyalakan atau mematikan satu lampu putih.
 *
 * Saat gempa aktif seluruh lampu dipaksa menyala, tetapi api (fireActive)
 * selalu menang dan memadamkan seluruh lampu putih.
 */
void applyLamp(uint8_t lampIndex) {
  bool desired;
  if (heldUntil(lampOverrideUntil[lampIndex])) {
    desired = lampManual[lampIndex];
  } else {
    int nowMinute = minuteOfDay();
    if (nowMinute < 0) {
      // Waktu belum sinkron: lampu dibiarkan padam agar tidak menyala acak.
      desired = false;
    } else {
      int offFrom =
          lampScheduleOn[lampIndex] >= 0 ? lampScheduleOn[lampIndex] : LAMP_OFF_FROM_MINUTE;
      int offUntil =
          lampScheduleOff[lampIndex] >= 0 ? lampScheduleOff[lampIndex] : LAMP_OFF_UNTIL_MINUTE;
      desired = !insideWindow(nowMinute, offFrom, offUntil);
    }
  }
  bool physical = (desired || quakeActive) && !fireActive;
  static bool lastPhysical[6] = {false, false, false, false, false, false};
  if (physical != lastPhysical[lampIndex]) {
    lastPhysical[lampIndex] = physical;
    LOGF("[LED-WHITE] lampu %s %s\n", LAMP_NAMES[lampIndex],
         physical ? "menyala" : "mati");
  }
  writeOutput(PIN_LAMP[lampIndex], LAMP_ACTIVE_LEVEL, physical);
  setBool(R_LAMPU_1 + lampIndex, physical);
}

/** Menyelaraskan buzzer dan LED alarm dengan api, gempa, dan override manual. */
void applyAlarmOutputs() {
  bool alarmActive = fireActive || quakeActive;
  bool buzzer = buzzerManual || alarmActive;
  bool led = ledManual || alarmActive;
  writeOutput(PIN_BUZZER, BUZZER_ACTIVE_LEVEL, buzzer);

  static bool patternLogged = false;
  if (alarmActive && led) {
    if (!patternLogged) {
      patternLogged = true;
      LOGF("[LED-ALARM] pola kedip aktif (%lu ms)\n",
           static_cast<unsigned long>(ALARM_BLINK_MS));
    }
    if (millis() - blinkAt >= ALARM_BLINK_MS) {
      blinkAt = millis();
      blinkOn = !blinkOn;
    }
    writeOutput(PIN_ALARM_LED, ALARM_LED_ACTIVE_LEVEL, blinkOn);
  } else {
    patternLogged = false;
    blinkOn = led;
    writeOutput(PIN_ALARM_LED, ALARM_LED_ACTIVE_LEVEL, led);
  }

  static bool lastBuzzer = false;
  static bool lastLed = false;
  if (buzzer != lastBuzzer) {
    lastBuzzer = buzzer;
    LOGF("[HW-508] buzzer %s\n", buzzer ? "menyala" : "mati");
  }
  if (led != lastLed) {
    lastLed = led;
    LOGF("[LED-ALARM] LED alarm %s\n", led ? "menyala" : "mati");
  }

  setBool(R_BUZZER, buzzer);
  setBool(R_LED_ALARM, led);
}

/** Otomasi kipas berdasarkan suhu dengan histeresis. */
void applyFan() {
  if (haveTemperature) {
    if (lastTemperature >= FAN_ON_C) {
      fanAuto = true;
    } else if (lastTemperature < FAN_OFF_C) {
      fanAuto = false;
    }
  }
  bool manual = fanManual && heldUntil(fanOverrideUntil);
  bool physical = manual ? fanManual : fanAuto;
  static bool lastPhysical = false;
  if (physical != lastPhysical) {
    lastPhysical = physical;
    if (haveTemperature) {
      LOGF("[kipas] %s (%s, suhu %.1f C)\n", physical ? "menyala" : "mati",
           manual ? "manual" : "otomatis", static_cast<double>(lastTemperature));
    } else {
      LOGF("[kipas] %s (%s)\n", physical ? "menyala" : "mati", manual ? "manual" : "otomatis");
    }
  }
  writeOutput(PIN_FAN, FAN_ACTIVE_LEVEL, physical);
  setBool(R_KIPAS, physical);
}

/** Otomasi buka dan tutup garasi. */
void applyGarage() {
  static bool obstacleLogged = false;
  if (haveDistance && lastDistance < GARAGE_SAFE_CM) {
    garageBlockedUntil = millis() + GARAGE_BLOCK_HOLD_MS;
    if (!obstacleLogged) {
      obstacleLogged = true;
      LOGF("[HC-SR04] halangan %.1f cm, penutupan garasi ditahan\n",
           static_cast<double>(lastDistance));
    }
  } else {
    obstacleLogged = false;
  }

  if (heldUntil(garageManualUntil)) return;

  if (GARAGE_AUTO_OPEN && !garageOpen && haveDistance && lastDistance < GARAGE_OPEN_CM) {
    garageOpen = true;
    garageOpenedAt = millis();
    applyDoorOutputs();
    setBool(R_GARASI, true);
    LOGF("[SG-90R] pintu garasi terbuka (mobil terdeteksi %.1f cm)\n",
         static_cast<double>(lastDistance));
    return;
  }

  if (!garageOpen) return;
  bool allowClose = millis() - garageOpenedAt >= GARAGE_CLOSE_DELAY_MS;
  if (allowClose && !heldUntil(garageBlockedUntil)) {
    garageOpen = false;
    applyDoorOutputs();
    setBool(R_GARASI, false);
    LOGF("[SG-90R] pintu garasi tertutup otomatis setelah %lu detik\n",
         static_cast<unsigned long>(GARAGE_CLOSE_DELAY_MS / 1000));
  }
}

/** Menyiapkan pin dan nilai awal Sektor Rumah. */
void rumahBegin() {
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_FLAME, INPUT_PULLUP);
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
  LOGF("[SG-90R] pintu depan tertutup, pintu garasi tertutup (awal)\n");

  writeOutput(PIN_BUZZER, BUZZER_ACTIVE_LEVEL, false);
  writeOutput(PIN_ALARM_LED, ALARM_LED_ACTIVE_LEVEL, false);
  writeOutput(PIN_FAN, FAN_ACTIVE_LEVEL, false);

  // Uji kedip LED alarm saat boot supaya wiring mudah diperiksa dari Serial
  // Monitor: tiga kedipan singkat menandakan GPIO 11 benar-benar menggerakkan LED.
  for (uint8_t i = 0; i < 3; i++) {
    writeOutput(PIN_ALARM_LED, ALARM_LED_ACTIVE_LEVEL, true);
    delay(200);
    writeOutput(PIN_ALARM_LED, ALARM_LED_ACTIVE_LEVEL, false);
    delay(200);
  }
  LOGF("[LED-ALARM] uji kedip 3 kali saat boot (GPIO %u)\n", PIN_ALARM_LED);

  setStatus(R_API, "aman");
  setBool(R_PINTU, false);
  setBool(R_GARASI, false);
  setBool(R_BUZZER, false);
  setBool(R_LED_ALARM, false);
  setBool(R_KIPAS, false);
}

/** Membaca sensor Sektor Rumah sesuai jadwal samplingnya. */
void rumahSample() {
  uint32_t now = millis();

  if (now - rumahLastFast >= SAMPLE_FAST_MS) {
    rumahLastFast = now;

    float distance = readDistanceCm();
    static bool distanceLostLogged = false;
    if (distance > 0) {
      distanceLostLogged = false;
      addNumber(R_JARAK, distance);
      lastDistance = distance;
      haveDistance = true;
      LOGF("[HC-SR04] jarak %.1f cm\n", static_cast<double>(distance));
    } else if (!distanceLostLogged) {
      distanceLostLogged = true;
      LOGF("[HC-SR04] tidak ada pantulan\n");
    }

    bool flame = (digitalRead(PIN_FLAME) == LOW) == FLAME_ACTIVE_LOW;
    if (flame != fireActive) {
      fireActive = flame;
      setStatus(R_API, flame ? "bahaya" : "aman");
      LOGF("[KY-026] api %s\n", flame ? "terdeteksi" : "tidak terdeteksi");
      applyAlarmOutputs();
      for (uint8_t i = 0; i < 6; i++) applyLamp(i);
      flushTelemetry();
    }
  }

  if (now - rumahLastSlow >= SAMPLE_SLOW_MS) {
    rumahLastSlow = now;
    float temperature = dht.readTemperature();
    float humidity = dht.readHumidity();
    static bool dhtFailLogged = false;

    if (!isnan(temperature) && !isnan(humidity)) {
      dhtFailLogged = false;
      LOGF("[DHT22] suhu %.1f C | kelembapan %.1f %%\n", static_cast<double>(temperature),
           static_cast<double>(humidity));
    } else if (!dhtFailLogged) {
      dhtFailLogged = true;
      LOGF("[DHT22] gagal membaca sensor\n");
    }

    if (!isnan(temperature)) {
      addNumber(R_SUHU, temperature);
      lastTemperature = temperature;
      haveTemperature = true;

      if (temperature >= TEMP_REPORT_C && temperature < TEMP_ALARM_C) {
        LOGF("[DHT22] suhu tinggi %.1f C\n", static_cast<double>(temperature));
      }

      if (temperature >= TEMP_ALARM_C && !tempAlarmActive) {
        tempAlarmActive = true;
        buzzerManual = true;
        ledManual = true;
        LOGF("[DHT22] alarm suhu aktif pada %.1f C\n", static_cast<double>(temperature));
        applyAlarmOutputs();
      } else if (tempAlarmActive && temperature <= TEMP_ALARM_CLEAR_C) {
        tempAlarmActive = false;
        if (!fireActive) {
          buzzerManual = false;
          ledManual = false;
        }
        LOGF("[DHT22] alarm suhu normal pada %.1f C\n", static_cast<double>(temperature));
        applyAlarmOutputs();
      }
    }

    if (!isnan(humidity)) addNumber(R_KELEMBAPAN, humidity);
  }
}

/** Menjalankan otomasi Sektor Rumah. */
void rumahAutomate() {
  applyFan();
  applyGarage();
  applyAlarmOutputs();
  for (uint8_t i = 0; i < 6; i++) applyLamp(i);
}

/** Menerapkan perintah aktuator Sektor Rumah. */
bool rumahSetActuator(uint8_t local, bool on) {
  switch (local) {
    case R_PINTU:
      doorOpen = on;
      applyDoorOutputs();
      setBool(R_PINTU, on);
      LOGF("[SG-90R] pintu depan %s\n", on ? "terbuka" : "tertutup");
      return true;
    case R_GARASI:
      garageOpen = on;
      garageOpenedAt = millis();
      garageManualUntil = millis() + GARAGE_MANUAL_HOLD_MS;
      applyDoorOutputs();
      setBool(R_GARASI, on);
      LOGF("[SG-90R] pintu garasi %s (manual)\n", on ? "terbuka" : "tertutup");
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

/** Mereset alarm Sektor Rumah dari dashboard. */
void rumahAlarmReset() {
  fireActive = false;
  tempAlarmActive = false;
  buzzerManual = false;
  ledManual = false;
  clearStatusOverride(R_API);
  setStatus(R_API, "aman");
  applyAlarmOutputs();
  for (uint8_t i = 0; i < 6; i++) applyLamp(i);
  LOGF("[alarm] alarm rumah direset dari dashboard\n");
}

/** Menerapkan jadwal lampu putih dari dashboard. */
bool rumahSchedule(uint8_t local, const String& onAt, const String& offAt) {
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

// ============================================================
// BAGIAN 9 — SEKTOR BELAKANG
// ============================================================

ServoOut servoFeed;
enum FeedState : uint8_t { FEED_IDLE, FEED_PUSHING, FEED_RETURNING };
FeedState feedState = FEED_IDLE;
uint32_t feedStateAt = 0;
time_t lastFeedEpoch = 0;
int feedDay = -1;
uint8_t feedDoneMask = 0;
bool pumpOn = false;
bool pumpManual = false;
bool coopManual = false;
uint32_t pumpStartedAt = 0;
uint32_t pumpCooldownUntil = 0;
uint32_t coopOverrideUntil = 0;
uint32_t belakangLastFast = 0;
uint32_t belakangLastSlow = 0;

/** Memulai siklus pemberian pakan. */
void startFeed() {
  if (feedState != FEED_IDLE) return;
  feedState = FEED_PUSHING;
  feedStateAt = millis();
  servoFeed.write(FEED_PUSH_DEG);
  setStatus(B_STATUS_PAKAN, "memberi");
  LOGF("[SG-90R] dispenser pakan mendorong (%u derajat)\n", FEED_PUSH_DEG);
  LOGF("[pakan] mulai memberi pakan\n");
}

/** Menjalankan mesin status siklus pakan tanpa memblokir loop. */
void runFeed() {
  if (feedState == FEED_IDLE) return;
  uint32_t now = millis();

  if (feedState == FEED_PUSHING && now - feedStateAt >= FEED_PUSH_MS) {
    servoFeed.write(FEED_REST_DEG);
    feedState = FEED_RETURNING;
    feedStateAt = now;
    return;
  }

  if (feedState == FEED_RETURNING && now - feedStateAt >= FEED_RETURN_MS) {
    feedState = FEED_IDLE;
    lastFeedEpoch = time(nullptr);
    setStatus(B_STATUS_PAKAN, "selesai");
    setEvent(B_PAKAN, "feed");
    LOGF("[SG-90R] dispenser pakan kembali ke posisi diam (%u derajat)\n", FEED_REST_DEG);
    LOGF("[pakan] selesai memberi pakan\n");
    flushTelemetry();
  }
}

/** Menghitung kelembapan tanah dalam persen dari nilai ADC. */
float readSoilPercent() {
  int raw = analogRead(PIN_SOIL);
  float span = static_cast<float>(SOIL_RAW_DRY - SOIL_RAW_WET);
  if (span <= 0) return 0;
  float percent = (static_cast<float>(SOIL_RAW_DRY - raw) * 100.0f) / span;
  percent = clampf(percent, 0.0f, 100.0f);
  LOGF("[FC-28] kelembapan tanah %.1f %% (ADC %d)\n", static_cast<double>(percent), raw);
  return percent;
}

/** Otomasi penyiraman dengan ambang, batas durasi, dan jeda. */
void applyPump(float moisture) {
  uint32_t now = millis();

  if (pumpManual) {
    writeOutput(PIN_PUMP, PUMP_ACTIVE_LEVEL, pumpOn);
    setBool(B_POMPA, pumpOn);
    return;
  }

  if (pumpOn) {
    bool done = moisture >= SOIL_WET_PERCENT || now - pumpStartedAt >= PUMP_MAX_RUN_MS;
    if (done) {
      pumpOn = false;
      pumpCooldownUntil = now + PUMP_COOLDOWN_MS;
      writeOutput(PIN_PUMP, PUMP_ACTIVE_LEVEL, false);
      setBool(B_POMPA, false);
      LOGF("[pompa] berhenti (tanah %.1f %%, jeda %lu menit)\n", static_cast<double>(moisture),
           static_cast<unsigned long>(PUMP_COOLDOWN_MS / 60000));
    }
    return;
  }

  if (moisture < SOIL_DRY_PERCENT && !heldUntil(pumpCooldownUntil)) {
    pumpOn = true;
    pumpStartedAt = now;
    writeOutput(PIN_PUMP, PUMP_ACTIVE_LEVEL, true);
    setBool(B_POMPA, true);
    LOGF("[pompa] menyala (tanah %.1f %%)\n", static_cast<double>(moisture));
  }
}

/** Menyelaraskan lampu kandang dengan jadwal atau override manual. */
void applyCoopLamp() {
  bool desired;
  if (heldUntil(coopOverrideUntil)) {
    desired = coopManual;
  } else {
    int nowMinute = minuteOfDay();
    desired = nowMinute < 0 ? false : insideWindow(nowMinute, COOP_ON_MINUTE, COOP_OFF_MINUTE);
  }
  writeOutput(PIN_COOP_LAMP, COOP_LAMP_ACTIVE_LEVEL, desired);
  static bool lastDesired = false;
  if (desired != lastDesired) {
    lastDesired = desired;
    LOGF("[LED-WHITE] lampu kandang %s\n", desired ? "menyala" : "mati");
  }
  setBool(B_KANDANG, desired);
}

/** True bila jadwal pakan ke-n sudah waktunya dan belum dijalankan hari ini. */
bool feedDue(uint8_t index, int nowMinute) {
  int start = FEED_SCHEDULE_MINUTE[index];
  if (nowMinute < start || nowMinute >= start + FEED_WINDOW_MINUTES) return false;
  if (feedDoneMask & (1u << index)) return false;

  if (lastFeedEpoch != 0 &&
      time(nullptr) - lastFeedEpoch < static_cast<time_t>(FEED_SKIP_WINDOW_SEC)) {
    LOGF("[pakan] jadwal %u dilewati, sudah diberi dalam %lu menit terakhir\n", index + 1,
         static_cast<unsigned long>(FEED_SKIP_WINDOW_SEC / 60));
    feedDoneMask |= (1u << index);
    return false;
  }
  return true;
}

/** Menyiapkan pin dan nilai awal Sektor Belakang. */
void belakangBegin() {
  pinMode(PIN_SOIL, INPUT);
  pinMode(PIN_PUMP, OUTPUT);
  pinMode(PIN_COOP_LAMP, OUTPUT);

  // FC-28 mengeluarkan 0 sampai 3,3 V; atenuasi 11 dB memberi rentang penuh.
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_SOIL, ADC_11db);

  servoFeed.attach(PIN_FEED_SERVO);
  servoFeed.write(FEED_REST_DEG);
  LOGF("[SG-90R] dispenser pakan di posisi diam (%u derajat)\n", FEED_REST_DEG);

  writeOutput(PIN_PUMP, PUMP_ACTIVE_LEVEL, false);
  writeOutput(PIN_COOP_LAMP, COOP_LAMP_ACTIVE_LEVEL, false);

  setStatus(B_STATUS_PAKAN, "siap");
  setBool(B_POMPA, false);
  setBool(B_KANDANG, false);
}

/** Membaca sensor dan menjalankan siklus pakan Sektor Belakang. */
void belakangSample() {
  uint32_t now = millis();

  if (now - belakangLastSlow >= SAMPLE_SLOW_MS) {
    belakangLastSlow = now;
    addNumber(B_TANAH, readSoilPercent());
  }

  if (now - belakangLastFast >= SAMPLE_FAST_MS) {
    belakangLastFast = now;
    runFeed();
  }
}

/** Menjalankan otomasi Sektor Belakang. */
void belakangAutomate() {
  float moisture = slots[B_TANAH].last;
  applyPump(moisture);
  applyCoopLamp();

  int nowMinute = minuteOfDay();
  if (nowMinute < 0) return;

  int today = dayIndex();
  if (today != feedDay) {
    feedDay = today;
    feedDoneMask = 0;
  }

  for (uint8_t i = 0; i < FEED_SCHEDULE_COUNT; i++) {
    if (!feedDue(i, nowMinute)) continue;
    feedDoneMask |= (1u << i);
    startFeed();
  }
}

/** Menerapkan perintah aktuator Sektor Belakang. */
bool belakangSetActuator(uint8_t local, bool on) {
  switch (local) {
    case B_POMPA:
      pumpManual = true;
      pumpOn = on;
      if (!on) pumpCooldownUntil = millis() + PUMP_COOLDOWN_MS;
      writeOutput(PIN_PUMP, PUMP_ACTIVE_LEVEL, on);
      setBool(B_POMPA, on);
      LOGF("[pompa] %s (manual dashboard)\n", on ? "menyala" : "mati");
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

/** Menerapkan tombol "beri pakan" dari dashboard. */
bool belakangPress(uint8_t local) {
  if (local != B_PAKAN) return false;
  if (feedState != FEED_IDLE) return false;
  startFeed();
  return true;
}

/** Mereset status pakan dan pompa. */
void belakangAlarmReset() {
  pumpManual = false;
  pumpOn = false;
  pumpCooldownUntil = 0;
  writeOutput(PIN_PUMP, PUMP_ACTIVE_LEVEL, false);
  setBool(B_POMPA, false);
  clearStatusOverride(B_STATUS_PAKAN);
  setStatus(B_STATUS_PAKAN, "siap");
  LOGF("[alarm] status pakan dan pompa direset\n");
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
 * Meneruskan perintah ke modul sektor yang memiliki channel tersebut.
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
    bool applied = false;
    if (index < 15) {
      applied = rumahSetActuator(static_cast<uint8_t>(index), value);
    } else {
      applied = belakangSetActuator(static_cast<uint8_t>(index), value);
    }
    LOGF("[cmd] %s %s = %s -> %s\n", command.type.c_str(), command.channel.c_str(),
         value ? "true" : "false", applied ? "diterapkan" : "ditolak");
    return applied;
  }

  if (command.type == "button.press") {
    int index = findSlot(command.channel);
    if (index < 0) return false;
    bool applied = belakangPress(static_cast<uint8_t>(index));
    LOGF("[cmd] button.press %s -> %s\n", command.channel.c_str(),
         applied ? "diterapkan" : "ditolak");
    return applied;
  }

  if (command.type == "status.set") {
    int index = findSlot(command.channel);
    if (index < 0) {
      LOGF("[cmd] channel %s tidak dikenal\n", command.channel.c_str());
      return false;
    }
    if (slots[index].kind != SLOT_STATUS) {
      LOGF("[cmd] channel %s bukan status\n", command.channel.c_str());
      return false;
    }

    bool valid = false;
    if (index == R_API) {
      valid = command.valueText == "aman" || command.valueText == "bahaya";
    } else if (index == B_STATUS_PAKAN) {
      valid = command.valueText == "siap" || command.valueText == "memberi" ||
              command.valueText == "selesai" || command.valueText == "gagal";
    } else {
      LOGF("[cmd] status.set %s tidak didukung\n", command.channel.c_str());
      return false;
    }

    if (!valid) {
      LOGF("[cmd] status.set %s nilai %s tidak dikenal\n", command.channel.c_str(),
           command.valueText.c_str());
      return false;
    }

    forceStatus(static_cast<uint8_t>(index), command.valueText.c_str(), OVERRIDE_HOLD_MS);
    LOGF("[cmd] status.set %s = %s -> override %lu menit\n", command.channel.c_str(),
         command.valueText.c_str(), static_cast<unsigned long>(OVERRIDE_HOLD_MS / 60000));
    return true;
  }

  if (command.type == "alarm.reset") {
    rumahAlarmReset();
    belakangAlarmReset();
    LOGF("[cmd] alarm.reset diterapkan\n");
    return true;
  }

  if (command.type == "schedule.set") {
    int index = findSlot(command.channel);
    if (index < 0) return false;
    bool applied = false;
    if (index < 15) {
      applied = rumahSchedule(static_cast<uint8_t>(index), command.onAt, command.offAt);
    }
    LOGF("[cmd] schedule.set %s -> %s\n", command.channel.c_str(),
         applied ? "diterapkan" : "ditolak");
    return applied;
  }

  LOGF("[cmd] tipe %s tidak didukung\n", command.type.c_str());
  return false;
}

/** Menangani isi respons telemetri: eksekusi perintah, flag gempa, lalu catat ack. */
void handleResponse(const String& body) {
  Command commands[MAX_COMMANDS];
  uint8_t count = parseCommands(body, commands, MAX_COMMANDS);
  if (count > 0) LOGF("[http] %u perintah diterima\n", count);
  for (uint8_t i = 0; i < count; i++) {
    if (applyCommand(commands[i])) queueAck(commands[i].id);
  }

  bool gempa = false;
  if (jsonGetBool(body, "gempa", gempa) && gempa != quakeActive) {
    quakeActive = gempa;
    quakeReportPending = true;
    if (quakeActive) {
      LOGF("[gempa] API: aktif, alarm + LED merah + semua lampu putih menyala\n");
    } else {
      LOGF("[gempa] API: aman, alarm dan lampu kembali normal\n");
    }
    applyAlarmOutputs();
    for (uint8_t i = 0; i < 6; i++) applyLamp(i);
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
  LOGF("\n=== Sentra — ESP32-S3 (dev_rumah) ===\n");
  LOGF("[boot] sektor: Rumah + Belakang\n");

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
  addSlot("V15", SLOT_EVENT);   // B_PAKAN
  addSlot("V16", SLOT_STATUS);  // B_STATUS_PAKAN
  addSlot("V17", SLOT_NUMBER);  // B_TANAH
  addSlot("V18", SLOT_BOOL);    // B_POMPA
  addSlot("V19", SLOT_BOOL);    // B_KANDANG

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

  rumahBegin();
  belakangBegin();

  windowStart = millis();
  lastAttemptAt = 0;
}

void loop() {
  ensureWifi();
  ensureTime();

  rumahSample();
  belakangSample();

  rumahAutomate();
  belakangAutomate();

  // Perubahan quakeActive dari respons API dikirim lebih cepat (setelah jeda
  // minimum antar POST) agar status aktuator di dashboard cepat menyusul.
  if (quakeReportPending && lastAttemptAt != 0 &&
      millis() - lastAttemptAt >= MIN_SEND_GAP_MS) {
    quakeReportPending = false;
    flushTelemetry();
  }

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
