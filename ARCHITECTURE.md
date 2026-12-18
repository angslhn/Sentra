# ARCHITECTURE.md — Arsitektur Sistem Sentra

Dokumen ini menjabarkan rencana teknis penerapan Sentra pada perangkat keras nyata:
pembagian sektor, daftar komponen, peta pin, peta channel `Vn`, kontrak telemetri
dan perintah, serta logika otomasi tiap sektor.

Sumber utama dokumen ini adalah `rancangan.txt` (daftar komponen dan logika yang
diinginkan). Dokumen pelengkap yang wajib dibaca bersama:

| Dokumen                     | Lokasi repositori        | Isi                                     |
| --------------------------- | ------------------------ | --------------------------------------- |
| `PRD.md`                    | `sentra-api/`            | Spesifikasi produk dan aturan bisnis    |
| `STRUCTURE.md`              | `sentra-api/`            | Struktur folder backend                 |
| `database/schema.sql`       | `sentra-api/`            | Skema database (sumber kebenaran data)  |
| `README.md`                 | `sentra/`                | Gambaran dashboard dan cara menjalankan |

## 0. Cara Membaca Dokumen

Setiap butir diberi penanda asal-usul:

- **[R]** berasal langsung dari `rancangan.txt` — sudah menjadi keputusan.
- **[P]** usulan arsitektur dari dokumen ini — **belum final**, perlu persetujuan.
- **[K]** keputusan yang masih terbuka — wajib diputuskan sebelum implementasi.

Angka ambang (jarak, suhu, persen kelembapan, durasi) yang ditandai **[P]** adalah
nilai awal untuk pengujian, bukan nilai baku.

---

## 1. Ringkasan Sistem

Sentra adalah sistem pemantauan dan pengendalian IoT dengan satu server terpusat.
Perangkat lapangan (ESP32) mengirim telemetri melalui HTTPS, server menyimpannya di
PostgreSQL, dan dashboard React menampilkan data serta mengirim perintah.

Sistem dibagi menjadi empat sektor yang dijalankan oleh **dua perangkat**:

| Sektor   | Fokus                                       | Board            | `device_id`  |
| -------- | ------------------------------------------- | ---------------- | ------------ |
| Rumah    | Pintu, garasi, suhu, lampu, alarm kebakaran | ESP32-S3         | `dev_rumah`  |
| Belakang | Pakan ikan, kelembapan tanah, kandang ayam  | ESP32-S3         | `dev_rumah`  |
| Jalan    | Lampu lalu lintas, palang pintu kompleks    | ESP32-DevKit V1  | `dev_jalan`  |
| Umum     | Deteksi getaran gempa                       | ESP32-DevKit V1  | `dev_jalan`  |

`rancangan.txt` menyebut dua tipe board (ESP32-DevKit V1 dan ESP32-S3) tanpa
menentukan sektor mana memakai board apa. Penempatan di atas adalah keputusan
pemilik proyek: **ESP32-S3 memegang Rumah + Belakang** karena jumlah pin dan
kapasitas memorinya lebih longgar, sekaligus menyediakan ruang bagi rencana fitur
perintah suara/AI dari dashboard; **ESP32-DevKit V1 memegang sisa sektor**
(Jalan + Umum) yang kebutuhan pinnya sedikit.

---

## 2. Prinsip Arsitektur

1. **Perangkat selalu menjadi pihak yang menghubungi server.** Server tidak pernah
   membuka koneksi masuk ke ESP32. Tidak ada port terbuka di sisi perangkat. **[R]**
2. **Satu POST telemetri membawa seluruh channel sekaligus.** Tidak ada satu request
   per sensor. **[R]**
3. **Otomasi berjalan di perangkat, bukan di server.** Server menyimpan, menampilkan,
   dan mengirim perintah; keputusan waktu-nyata (mis. kipas menyala saat suhu 32 °C)
   dieksekusi ESP32. Tujuannya agar sistem tetap berfungsi saat WiFi atau server mati.
   **[P]**
4. **Server adalah sumber kebenaran metadata.** Daftar channel `Vn`, jenis, widget,
   dan satuan ditentukan pengguna di menu Pengaturan; perangkat hanya mengirim nilai.
   **[R]**
5. **Keselamatan mengalahkan perintah manual.** Alarm kebakaran dan gempa selalu
   menang atas switch dashboard dan jadwal. **[R]**
6. **Idempoten.** Setiap paket telemetri memiliki `seq` unik per perangkat; paket
   duplikat tidak menambah baris (`UNIQUE (device_id, seq)`). **[R]**
7. **Tidak ada state tersembunyi.** Setiap aktuator memiliki nilai `desired` (yang
   diminta dashboard) dan `reported` (yang dilaporkan perangkat). **[R]**

---

## 3. Topologi dan Aktor

```text
        ┌──────────────┐
        │   ESP32 #1   │  Sektor Rumah      (HTTPS outbound)
        ├──────────────┤
        │   ESP32 #2   │  Sektor Belakang   (HTTPS outbound)
        ├──────────────┤
        │  ESP32-S3 #3 │  Sektor Jalan      (HTTPS outbound)
        ├──────────────┤
        │  ESP32-S3 #4 │  Sektor Umum       (HTTPS outbound)
        └──────┬───────┘
               │  POST /api/telemetry  (JSON + header kredensial)
               ▼
        ┌──────────────────────────────┐
        │      Server Sentra           │
        │  Express 5 + TypeScript      │
        │  REST + WebSocket (WSS)      │
        └──────┬────────────────┬──────┘
               │                │
               ▼                ▼
        ┌────────────┐   ┌─────────────────┐
        │ PostgreSQL │   │ Dashboard React │
        │ (JSONB)    │   │ (browser/mobile)│
        └────────────┘   └─────────────────┘
```

| Aktor        | Peran                                                       |
| ------------ | ----------------------------------------------------------- |
| Pengguna     | Membuka dashboard, memantau, menekan switch/tombol          |
| Dashboard    | REST untuk aksi, WebSocket untuk pembaruan real-time        |
| Server       | REST API, WebSocket, validasi, penyimpanan, antrean perintah |
| PostgreSQL   | Akun, zona, perangkat, channel, state, telemetri, command   |
| ESP32        | Sampling sensor, otomasi lokal, kirim telemetri, eksekusi perintah |

---

## 4. Pembagian Perangkat

### 4.1 Keputusan: 2 perangkat

Hanya tersedia **dua board** (satu ESP32-S3 dan satu ESP32-DevKit V1), sehingga
empat sektor digabung menjadi dua perangkat:

| `device_id`  | Board           | Sektor yang digabung | Channel          |
| ------------ | --------------- | -------------------- | ---------------- |
| `dev_rumah`  | ESP32-S3        | Rumah + Belakang     | `V0`–`V19` (20)  |
| `dev_jalan`  | ESP32-DevKit V1 | Jalan + Umum         | `V0`–`V4` (5)    |

Alasan penempatan:

1. Sektor Rumah + Belakang membutuhkan **19 pin** (15 untuk Rumah, 4 untuk
   Belakang). ESP32-S3 masih menyisakan banyak GPIO setelah kebutuhan itu, termasuk
   untuk rencana fitur suara/I2S di masa depan.
2. Sektor Jalan + Umum hanya membutuhkan **6 pin**, sehingga ESP32-DevKit V1 cukup
   tanpa memakai pin strapping yang berisiko.
3. Konsekuensi yang diterima: satu kegagalan board mematikan dua sektor sekaligus,
   dan kabel sensor dua sektor harus menuju satu titik.

### 4.2 Rencana Fitur Suara (belum diimplementasikan) **[K]**

Pemilik proyek berencana menambahkan perintah suara/AI dari dashboard, yaitu
perintah diucapkan di sisi dashboard lalu diterjemahkan menjadi perintah perangkat.
Ruang implementasinya disiapkan pada `dev_rumah` (ESP32-S3): GPIO 15–18 dibiarkan
bebas untuk I2S mikrofon/speaker, dan sisa kapasitas flash masih ada.

Yang **belum** diputuskan: apakah pengenalan suara berjalan di browser (Web Speech
API) lalu hanya mengirim perintah biasa, atau di perangkat (butuh model tambahan).
Sampai keputusan itu dibuat, firmware tidak memuat kode suara apa pun.

---

## 5. Spesifikasi Perangkat Keras per Sektor

### 5.1 Sektor Rumah **[R]**

| Komponen        | Jumlah | Peran                                     | Jenis data |
| --------------- | ------ | ----------------------------------------- | ---------- |
| Servo SG90      | 1      | Pintu depan (buka/tutup)                  | aktuator   |
| Servo SG90      | 1      | Gerbang garasi (buka/tutup)               | aktuator   |
| DHT22           | 1      | Suhu (dan kelembapan) ruang               | sensor     |
| Dinamo          | 1      | Kipas pendingin                          | aktuator   |
| KY-026          | 1      | Sensor api (flame)                        | status     |
| HW-508 Buzzer   | 1      | Alarm kebakaran (bunyi)                   | aktuator   |
| LED Merah       | 1      | Alarm kebakaran (berkedip)                | aktuator   |
| HC-SR04         | 1      | Deteksi mobil masuk garasi                | sensor     |
| LED Putih       | 6      | Dapur, ruang tengah, kamar, kamar mandi, garasi, depan | aktuator |

Catatan: penamaan enam LED putih **sudah diputuskan** — `V9` menjadi
`lampu_dapur` (dapur) dan `V12` menjadi `lampu_kamar_mandi` (kamar mandi),
sehingga tidak ada lagi dua titik bernama "dapur".

Catatan **[P]**: `Dinamo` adalah motor DC; wajib memakai driver (MOSFET atau modul
relay) dan dioda flyback. GPIO ESP32 tidak boleh menyalakan motor secara langsung.

### 5.2 Sektor Belakang **[R]**

| Komponen      | Jumlah | Peran                          | Jenis data |
| ------------- | ------ | ------------------------------ | ---------- |
| Servo SG90    | 1      | Pakan ikan (dispenser)         | event      |
| FC-28         | 1      | Kelembapan tanah               | sensor     |
| Pompa Air 5V  | 1      | Penyiraman tanah               | aktuator   |
| LED Putih     | 1      | Lampu kandang ayam             | aktuator   |

### 5.3 Sektor Jalan **[R]**

| Komponen                        | Jumlah | Peran                                  | Jenis data |
| ------------------------------- | ------ | -------------------------------------- | ---------- |
| Modul lampu lalu lintas 5 V 8 mm | 1     | Lampu lalu lintas (merah/kuning/hijau) | status     |
| Servo SG90    | 1      | Palang pintu kompleks                | aktuator   |
| KY-037        | 1      | Sensor tepuk tangan                  | event      |

Catatan: "Lampu RYG" adalah **satu modul lampu lalu lintas 5 V dengan tiga LED
8 mm** (merah, kuning, hijau) dalam satu papan, bukan tiga LED terpisah. Modul
hanya punya **4 pin: `R`, `Y`, `G`, dan `GND`** (common-cathode) — tidak ada pin
VCC, sehingga tidak ada kabel 5 V ke modul. Pin `GND` modul disatukan ke GND
ESP32, sedangkan `R`/`Y`/`G` dihubungkan ke GPIO 25/26/27. Resistor 220 Ω tidak
diperlukan karena modul sudah memuat resistor internal.

### 5.4 Sektor Umum **[R]**

| Komponen | Jumlah | Peran                  | Jenis data |
| -------- | ------ | ---------------------- | ---------- |
| SW-420   | 1      | Deteksi getaran gempa  | event      |

---

## 6. Peta Pin

Nilai di bawah adalah **[P]** — usulan agar tidak bertabrakan dengan pin khusus.
Angka pada tabel sudah dipakai sebagai konstanta di sketch masing-masing board, jadi
perubahan pin harus mengubah firmware juga.

### 6.1 Batasan GPIO ESP32-S3 (`dev_rumah`)

| GPIO           | Status       | Alasan                                              |
| -------------- | ------------ | --------------------------------------------------- |
| 26 – 32        | **Dilarang** | Flash SPI internal                                  |
| 33 – 37        | Hati-hati    | Dipakai PSRAM pada modul octal; verifikasi board    |
| 19, 20         | Hindari      | USB D-/D+ native                                    |
| 0, 3, 45, 46   | Hati-hati    | Strapping pin                                       |
| 1 – 10         | ADC1         | Aman untuk input analog saat WiFi aktif             |
| 11 – 20        | ADC2         | Tidak bisa dipakai sebagai analog saat WiFi aktif   |
| 39 – 42        | Hati-hati    | Pin JTAG; aman sebagai GPIO tanpa JTAG eksternal   |
| 38, 48         | **Hindari**  | LED RGB onboard (v1.1 = 38, v1.0 = 48)             |
| 47             | Bebas        | Dipakai dokumen ini untuk aktuator                  |

### 6.2 ESP32-S3 — Sektor Rumah

| Fungsi               | Komponen        | GPIO | Channel | Catatan                       |
| -------------------- | --------------- | ---- | ------- | ----------------------------- |
| Data suhu/kelembapan | DHT22 DATA      | 4    | `V0`,`V1` | Pull-up 10 kΩ ke 3V3        |
| Trig jarak mobil     | HC-SR04         | 5    | `V4`    | Output 3,3 V aman             |
| Echo jarak mobil     | HC-SR04         | 6    | `V4`    | Pakai pembagi 5V → 3,3 V      |
| Deteksi api          | KY-026 DO       | 7    | `V5`    | Aktif-HIGH, INPUT_PULLUP      |
| Pintu depan          | Servo SG90      | 8    | `V2`    | 5V dari catu eksternal        |
| Gerbang garasi       | Servo SG90      | 9    | `V3`    | 5V dari catu eksternal        |
| Buzzer alarm         | HW-508          | 10   | `V6`    | Transistor jika arus > 12 mA  |
| LED alarm merah      | LED merah       | 11   | `V7`    | Resistor 220 Ω                |
| Kipas                | Dinamo + driver | 12   | `V8`    | MOSFET + dioda flyback        |
| Lampu dapur          | LED putih       | 13   | `V9`    | Resistor 220 Ω                |
| Lampu ruang tengah   | LED putih       | 14   | `V10`   | Resistor 220 Ω                |
| Lampu kamar          | LED putih       | 47   | `V11`   | Resistor 220 Ω                |
| Lampu kamar mandi    | LED putih       | 39   | `V12`   | Resistor 220 Ω                |
| Lampu garasi         | LED putih       | 40   | `V13`   | Resistor 220 Ω                |
| Lampu depan          | LED putih       | 41   | `V14`   | Resistor 220 Ω                |

Jumlah pin terpakai: 15 (3 input: GPIO 4, 6, 7; 12 output: GPIO 5, 8–14, 39–41, 47).

### 6.3 ESP32-S3 — Sektor Belakang

| Fungsi             | Komponen         | GPIO | Channel | Catatan                                   |
| ------------------ | ---------------- | ---- | ------- | ----------------------------------------- |
| Kelembapan tanah   | FC-28 AO         | 1    | `V17`   | ADC1; kalibrasi kering/basah              |
| Pompa air          | Pompa 5V + relay | 2    | `V18`   | Modul relay, jangan langsung ke GPIO      |
| Servo pakan ikan   | Servo SG90       | 42   | `V15`   | 5V eksternal                              |
| Lampu kandang ayam | LED putih        | 21   | `V19`   | Resistor 220 Ω                            |

### 6.4 Pin yang disisakan pada ESP32-S3

| GPIO      | Rencana pemakaian                                  |
| --------- | -------------------------------------------------- |
| 15, 16, 17, 18 | I2S mikrofon/speaker untuk rencana fitur suara |
| 38, 48    | Dihindari karena terhubung ke LED RGB onboard (tergantung revisi board) |

### 6.5 Batasan GPIO ESP32-DevKit V1 (`dev_jalan`)

| GPIO                    | Status       | Alasan                                     |
| ----------------------- | ------------ | ------------------------------------------ |
| 6 – 11                  | **Dilarang** | Terhubung ke flash SPI internal            |
| 34, 35, 36, 39          | Input saja   | Tidak bisa dipakai sebagai output          |
| 0, 2, 5, 12, 15         | Hati-hati    | Strapping pin; menentukan mode boot        |
| 1, 3                    | Hindari      | UART0 untuk USB serial                     |
| 32, 33, 34, 35, 36, 39  | ADC1         | Satu-satunya ADC yang aman dipakai dengan WiFi |

### 6.6 ESP32-DevKit V1 — Sektor Jalan

| Fungsi             | Komponen   | GPIO | Channel | Catatan                |
| ------------------ | ---------- | ---- | ------- | ---------------------- |
| Servo palang pintu | Servo SG90 | 13   | `V1`    | 5V eksternal           |
| Sensor tepuk       | KY-037 DO  | 34   | `V2`    | Input-only; aktif-LOW (cek modul) |
| Modul RYG — `R` | Modul 5 V 8 mm | 25 | `V0` | Pin `R` modul; GND modul ke GND board |
| Modul RYG — `Y` | Modul 5 V 8 mm | 26 | `V0` | Pin `Y` modul; GND modul ke GND board |
| Modul RYG — `G` | Modul 5 V 8 mm | 27 | `V0` | Pin `G` modul; GND modul ke GND board |

### 6.7 ESP32-DevKit V1 — Sektor Umum

| Fungsi        | Komponen  | GPIO | Channel | Catatan                               |
| ------------- | --------- | ---- | ------- | ------------------------------------- |
| Getaran gempa | SW-420 DO | 35   | `V3`,`V4` | Input-only; modul punya potensiometer |

Jumlah pin terpakai pada `dev_jalan`: 6 (2 input: GPIO 34, 35; 4 output: GPIO 13,
25, 26, 27). Sisa pin bebas: 2, 4, 12, 16, 17, 18, 19, 21, 22, 23, 32, 33.

### 6.8 Catu Daya

- Servo SG90 dan pompa 5V memakai **catu 5V terpisah** dengan GND disatukan ke ESP32.
  Menarik arus servo dari pin 3V3/5V board menyebabkan reset acak. **[P]**
- LED putih 6 buah: gunakan resistor 220 Ω per LED, atau modul relay jika LED
  bertegangan rumah. **[P]**
- Modul lampu lalu lintas 5 V 8 mm hanya punya 4 pin (`R`, `Y`, `G`, `GND`) dan
  **tidak punya pin VCC**. `GND` modul disatukan ke GND board, sedangkan `R`, `Y`,
  `G` dihubungkan langsung ke GPIO 25, 26, 27. Resistor tidak diperlukan karena
  sudah ada di modul; arus kecil (hanya satu LED menyala) sehingga GPIO 3,3 V
  cukup. Untuk modul common-anode (pin VCC + R/Y/G), ubah `RYG_*_ACTIVE_LEVEL`
  menjadi `LOW`. **[P]**
- Modul relay aktif-LOW perlu diperhatikan saat boot agar tidak "menyala sesaat". **[P]**

---

## 7. Peta Channel `Vn`

Channel bersifat **per perangkat**, bukan global. `V1` milik `dev_rumah` berbeda
dengan `V1` milik `dev_jalan`. Nama `Vn` boleh sama antar perangkat.

Format tabel mengikuti metadata channel di `PRD.md` §9.6.

### 7.1 `dev_rumah` — Sektor Rumah + Belakang

Bagian Rumah (`V0`–`V14`) dan Belakang (`V15`–`V19`) dikirim dalam **satu** paket
telemetri karena berada pada board yang sama.

| Channel | `key`                | `kind`   | `data_type` | `widget`    | Satuan | Rentang | Sektor   | Label / Enum |
| ------- | -------------------- | -------- | ----------- | ----------- | ------ | ------- | -------- | ------------ |
| `V0`    | `suhu_ruang`         | sensor   | number      | line_chart  | °C     | 0–60    | Rumah    | —            |
| `V1`    | `kelembapan_ruang`   | sensor   | number      | line_chart  | %      | 0–100   | Rumah    | —            |
| `V2`    | `pintu_depan`        | actuator | boolean     | switch      | —      | —       | Rumah    | Terbuka/Tertutup |
| `V3`    | `gerbang_garasi`     | actuator | boolean     | switch      | —      | —       | Rumah    | Terbuka/Tertutup |
| `V4`    | `jarak_mobil`        | sensor   | number      | line_chart  | cm     | 2–400   | Rumah    | —            |
| `V5`    | `status_api`         | status   | string      | status      | —      | —       | Rumah    | `aman`, `bahaya` |
| `V6`    | `buzzer_alarm`       | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V7`    | `led_alarm`          | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V8`    | `kipas_ruang`        | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V9`    | `lampu_dapur`        | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V10`   | `lampu_ruang_tengah` | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V11`   | `lampu_kamar`        | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V12`   | `lampu_kamar_mandi`  | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V13`   | `lampu_garasi`       | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V14`   | `lampu_depan`        | actuator | boolean     | switch      | —      | —       | Rumah    | Nyala/Mati   |
| `V15`   | `beri_pakan`         | event    | boolean     | button      | —      | —       | Belakang | Arah `out`   |
| `V16`   | `status_pakan`       | status   | string      | status      | —      | —       | Belakang | `siap`, `memberi`, `selesai`, `gagal` |
| `V17`   | `kelembapan_tanah`   | sensor   | number      | gauge       | %      | 0–100   | Belakang | —            |
| `V18`   | `pompa_air`          | actuator | boolean     | switch      | —      | —       | Belakang | Nyala/Mati   |
| `V19`   | `lampu_kandang`      | actuator | boolean     | switch      | —      | —       | Belakang | Nyala/Mati   |

### 7.2 `dev_jalan` — Sektor Jalan + Umum

| Channel | `key`          | `kind`   | `data_type` | `widget` | Sektor | Label / Enum                     |
| ------- | -------------- | -------- | ----------- | -------- | ------ | -------------------------------- |
| `V0`    | `lampu_ryg`    | status   | string      | status   | Jalan  | `red`, `yellow`, `green`         |
| `V1`    | `palang_pintu` | actuator | boolean     | switch   | Jalan  | Terbuka/Tertutup                 |
| `V2`    | `tepuk_tangan` | event    | boolean     | button   | Jalan  | Arah `in`                        |
| `V3`    | `getaran_gempa`| event    | boolean     | button   | Umum   | Arah `in`                        |
| `V4`    | `status_gempa` | status   | string      | status   | Umum   | `aman`, `getar`                  |

### 7.3 Aturan Pemasangan Channel

1. Semua channel di atas **ditambahkan manual** di menu Pengaturan sebelum perangkat
   mengirim data. Channel yang dikirim tetapi belum terdaftar dilaporkan sebagai
   `unknown_channels` dan tidak ditampilkan; channel terdaftar yang nilainya tidak
   sah dilaporkan sebagai `invalid_channels`. Kedua field hanya muncul di respons
   bila daftarnya tidak kosong (diurutkan dengan `localeCompare`). **[R]**
2. Nilai `status` harus **persis** salah satu `enum_values` (peka huruf besar/kecil).
3. `direction` hanya diisi untuk `kind: event`; `enum_values` hanya untuk `kind: status`.
4. Untuk `actuator` bertipe boolean, `true` berarti **aktif/terbuka/nyala**.
5. Label tampilan nilai status diatur lewat `enum_labels` per channel (mis.
   `yellow` → `Kuning`). Bila kosong, dashboard memakai label bawaan lalu nilai
   mentah; payload perangkat tetap memakai nilai mentah `enum_values`.

---

## 8. Kontrak Telemetri

### 8.1 Siklus

| Tahap            | Perilaku                                                        |
| ---------------- | --------------------------------------------------------------- |
| Sampling         | Sensor dibaca setiap 1 detik (DHT22 mengikuti siklus ≥ 2 detik)  |
| Agregasi         | Setiap 10 detik, nilai jendela diringkas                         |
| Pengiriman       | Satu `POST /api/telemetry` berisi seluruh channel                |
| Event kritis     | Alarm api, gempa, dan status penting dikirim **segera** tanpa menunggu 10 detik |
| Ganti fase RYG   | Status `V0` dikirim **segera** tiap pergantian fase (fase kuning hanya 5 detik) |

### 8.2 Bentuk Payload

```json
{
  "device_id": "dev_rumah",
  "seq": 1204,
  "window_ms": 10000,
  "channels": {
    "V0": { "v": 28.4, "avg": 28.1, "min": 27.6, "max": 29.0, "n": 10 },
    "V1": { "v": 61.2, "avg": 60.8, "min": 60.1, "max": 61.5, "n": 10 },
    "V2": { "v": false },
    "V3": { "v": false },
    "V4": { "v": 182.0 },
    "V5": { "v": "aman" },
    "V8": { "v": true },
    "V14": { "v": true },
    "V15": { "event": "feed" },
    "V16": { "v": "selesai" },
    "V17": { "v": 42.5, "avg": 41.9, "min": 41.2, "max": 42.8, "n": 5 }
  },
  "acks": ["cmd_abc123"]
}
```

Aturan:

- `seq` naik monoton per perangkat dan menjadi kunci idempotensi.
- Sensor lambat (DHT22) mengirim `n` sesuai jumlah sampel nyata, bukan dipaksa 10.
- Nilai boolean selalu `true`/`false`, bukan `1`/`0` (perangkat boleh mengirim 1/0,
  server menormalkannya). **[R]**
- Channel `kind: event` **wajib** memakai bentuk `{ "event": "<teks>" }`, bukan
  `{ "v": ... }`. Teks 1–32 karakter; contoh di firmware: `feed`, `clap`, `getar`.
  Event hanya dikirim pada paket berikutnya setelah kejadian, lalu dihapus.
- `acks` berisi ID perintah yang sudah dieksekusi.

### 8.3 Header Autentikasi Perangkat

| Header            | Isi                                  |
| ----------------- | ------------------------------------ |
| `x-device-id`     | `device_id` perangkat                |
| `x-dashboard-id`  | `ID_DASHBOARD` pemilik akun          |
| `x-device-secret` | `DASHBOARD_SECRET_KEY` perangkat     |

Secret disimpan sebagai hash di server dan hanya ditampilkan sekali saat pembuatan
atau rotasi. Rotasi secret berarti firmware harus di-flash ulang. **[R]**

### 8.4 Respons

Respons `POST /api/telemetry` membawa `server_time`, daftar `commands`, dan flag
boolean `gempa`. `gempa` bernilai `true` bila ada channel ber-key `status_gempa`
milik pengguna yang melaporkan `getar` dalam 30 detik terakhir. Bila ada channel
belum terdaftar atau nilai tidak sah, respons menambahkan `unknown_channels`
dan/atau `invalid_channels` hanya untuk daftar yang tidak kosong; nilai channel
tersebut tidak disimpan. Perangkat tidak perlu polling terpisah. **[R]**

---

## 9. Kontrak Perintah

### 9.1 Tipe Perintah

| Tipe           | Parameter                  | Dipakai untuk                          |
| -------------- | -------------------------- | -------------------------------------- |
| `relay.set`    | `{ channel, value }`       | Semua switch/aktuator boolean          |
| `status.set`   | `{ channel, value }`       | Override channel status (`V0`/`V4` di `dev_jalan`, `V5`/`V16` di `dev_rumah`) |
| `button.press` | `{ channel }`              | Event sesaat (mis. beri pakan)         |

### 9.2 Pemetaan Perintah ke Perangkat

| Perangkat     | Channel    | Aksi fisik                                  |
| ------------- | ---------- | ------------------------------------------- |
| `dev_rumah`   | `V2`       | Servo pintu depan buka/tutup                |
| `dev_rumah`   | `V3`       | Servo gerbang garasi buka/tutup             |
| `dev_rumah`   | `V6`       | Buzzer alarm nyala/mati                     |
| `dev_rumah`   | `V7`       | LED alarm nyala/mati                        |
| `dev_rumah`   | `V8`       | Kipas nyala/mati                            |
| `dev_rumah`   | `V9`–`V14` | Lampu putih per titik nyala/mati            |
| `dev_rumah`   | `V15`      | `button.press` → servo memberi pakan        |
| `dev_rumah`   | `V5`       | `status.set` memaksa `status_api` (1 jam)   |
| `dev_rumah`   | `V16`      | `status.set` memaksa `status_pakan` (1 jam) |
| `dev_rumah`   | `V18`      | Pompa air nyala/mati                        |
| `dev_rumah`   | `V19`      | Lampu kandang nyala/mati                    |
| `dev_jalan`   | `V0`       | `status.set` memaksa fase lampu (60 detik)  |
| `dev_jalan`   | `V1`       | Servo palang pintu buka/tutup               |
| `dev_jalan`   | `V4`       | `status.set` memaksa `status_gempa` (60 detik) |

### 9.3 Siklus Hidup Perintah

```text
Dashboard ──POST /devices/:id/commands──► Server  (status: pending)
ESP32 ──POST /api/telemetry────────────► Server  (klaim → status: sent)
ESP32 ◄─respons {commands:[...]}──────── Server
ESP32 eksekusi aktuator
ESP32 ──POST /api/telemetry (acks)─────► Server  (status: done / failed)
Server ──WebSocket command update──────► Dashboard
```

Aturan:

- Perintah memiliki masa berlaku (`COMMAND_TTL_SECONDS`); perintah kedaluwarsa
  menjadi `expired` dan tidak dieksekusi. **[R]**
- Switch dashboard menampilkan `desired` selama menunggu ack, lalu kembali ke
  `reported` setelah perangkat mengonfirmasi. **[R]**
- Perangkat wajib mengirim `acks` pada paket telemetri berikutnya.

---

## 10. Logika Otomasi

### 10.1 Urutan Prioritas

Berlaku untuk seluruh sektor:

1. **Keselamatan** — alarm api, getaran gempa.
2. **Perintah manual dashboard** — selama tidak bertentangan dengan keselamatan.
3. **Otomasi terjadwal / berbasis ambang**.
4. **Kondisi diam** — nilai default (lampu mati, pompa mati).

Seluruh aturan di bagian ini sudah diterapkan di firmware
(`firmware/esp32-s3/esp32-s3.ino` dan `firmware/esp32-devkitv1/esp32-devkitv1.ino`).
Nilai ambang yang masih **[K]** memakai angka bawaan yang boleh diubah tanpa
menyentuh server; daftarnya ada di `firmware/README.md` §5.

### 10.2 Pintu Depan

| Aspek    | Aturan                                                        |
| -------- | ------------------------------------------------------------- |
| Masukan  | Switch `V2` dari dashboard **[R]**                            |
| Aksi     | Servo bergerak ke posisi buka (`0°`)/tutup (`90°`), laporan `V2` diperbarui |
| Tepi     | Tidak ada timeout gerak: tiap perintah langsung menulis posisi servo dan memperbarui `V2` **[P]** |

### 10.3 Gerbang Garasi

| Aspek    | Aturan                                                                 |
| -------- | ---------------------------------------------------------------------- |
| Masukan  | `V3` manual, `V4` jarak HC-SR04                                        |
| Deteksi  | Mobil terdeteksi HC-SR04 bila jarak < 100 cm **[P]**                    |
| Otomatis | `GARAGE_AUTO_OPEN = true`: deteksi mobil **membuka** garasi; garasi menutup 10 detik setelah terbuka **[P]** |
| Pengaman | Saat jarak < 20 cm, penutupan ditahan 3 detik sejak deteksi terakhir di bawah ambang **[P]** |
| Sensor pengaman | Belum ada sensor tambahan; `V4` dipakai sebagai pengaman cadangan **[P]** |
| Manual   | Switch dashboard menimpa otomatis selama 60 detik **[P]**              |

Keputusan firmware: deteksi mobil (< 100 cm) **membuka** garasi otomatis
(`GARAGE_AUTO_OPEN = true`), lalu garasi menutup 10 detik setelah terbuka;
jarak < 20 cm menahan penutupan. Bila hanya ingin mencegah penutupan, ubah
`GARAGE_AUTO_OPEN` menjadi `false` di Bagian 1 sketch.

### 10.4 Lampu Putih (6 Titik)

| Aspek    | Aturan                                                             |
| -------- | ------------------------------------------------------------------ |
| Jadwal   | 06.00–17.00 otomatis **mati**, di luar itu menyala; jadwal tiap lampu dapat diubah lewat `schedule.set` **[R]** |
| Override | Switch dashboard dapat menyalakan/mematikan kapan saja selama 1 jam, lalu kembali ke jadwal **[P]** |
| Interlock| Saat alarm api aktif, seluruh lampu putih **padam**; saat `gempa: true`, semua lampu putih dipaksa menyala kecuali api aktif **[P]** |

### 10.5 Suhu dan Kipas

| Kondisi              | Aksi                                                                 |
| -------------------- | -------------------------------------------------------------------- |
| Suhu < 31 °C         | Kipas mati (histeresis) **[P]**                                       |
| 31 °C ≤ suhu < 32 °C | Kipas mempertahankan keadaan sebelumnya **[P]**                       |
| 32 °C ≤ suhu < 40 °C | Kipas menyala **[R]**                                                 |
| 40 °C ≤ suhu < 50 °C | Laporan suhu tinggi hanya ke log serial (`[DHT22]`); `V5` dan kipas tidak diubah **[P]** |
| Suhu ≥ 50 °C         | Alarm suhu aktif: buzzer + LED alarm merah **[R]**                     |
| Suhu kembali ≤ 48 °C | Alarm suhu padam **[P]**                                              |

Override manual `V8` (kipas) berlaku 1 jam; selama override berlaku, nilai manual
menang atas otomasi. Alarm suhu tidak mengubah `V5` (`status_api` hanya mengikuti
sensor api dan `status.set`). Nilai ambang di atas sudah diterapkan di firmware
(lihat `firmware/README.md` §5.1).

### 10.6 Alarm Kebakaran

| Aspek    | Aturan                                                          |
| -------- | --------------------------------------------------------------- |
| Masukan  | KY-026 mendeteksi api **[R]**                                   |
| Aksi     | HW-508 buzzer berbunyi + LED merah berkedip **[R]**             |
| Laporan  | `V5` menjadi `bahaya`, dikirim **segera** (event kritis)        |
| Interlock| Seluruh lampu putih padam, termasuk saat gempa aktif **[R]**  |
| Prioritas| Menang atas semua switch dashboard dan respons gempa **[R]**   |
| Override | `status.set` pada `V5` memaksa `aman`/`bahaya` 1 jam tanpa mengubah buzzer/LED **[P]** |
| Pemulihan| Api hilang → `V5` menjadi `aman`, buzzer/LED mengikuti kondisi manual/otomatis **[P]** |

Switch manual `V6` (buzzer) dan `V7` (LED alarm) tidak memakai batas waktu override;
nilainya bertahan sampai diubah atau direset lewat `alarm.reset`. `alarm.reset`
pada `dev_rumah` mematikan api/alarm suhu, menghapus override `V5`, dan mengembalikan
status `V5` ke `aman`; pada `dev_jalan` perintah ini mereset status getaran.

### 10.7 Pakan Ikan

| Aspek    | Aturan                                                                 |
| -------- | ---------------------------------------------------------------------- |
| Jadwal   | 08.00, 13.00, 18.00 dengan toleransi 5 menit **[P]**                    |
| Manual   | Tombol `V15` di dashboard memberi pakan segera **[R]**                  |
| Pencegah | Bila sudah diberi dalam 60 menit terakhir, jadwal dilewati **[P]**     |
| Laporan  | `V16` berubah `memberi` → `selesai`; nilai `gagal` tersedia di enum/override **[P]** |
| Override | `status.set` pada `V16` memaksa `siap`/`memberi`/`selesai`/`gagal` 1 jam tanpa menggerakkan servo **[P]** |
| Servo    | Posisi diam 90°, dorong 0° selama 1500 ms, kembali ke 90° selama 1500 ms **[P]** |

Definisi "sudah diberi" dan durasi servo sudah diterapkan di firmware; porsi pakan
tidak diukur secara kuantitatif (hanya lewat durasi servo).

### 10.8 Kelembapan Tanah dan Penyiraman

| Aspek    | Aturan                                                              |
| -------- | ------------------------------------------------------------------- |
| Masukan  | FC-28 → `V17` (persen, hasil kalibrasi)                             |
| Kering   | Kelembapan < 30% dan tidak dalam jeda → pompa menyala **[P]**        |
| Basah    | Kelembapan ≥ 45% atau berjalan 60 detik → pompa mati; jeda 10 menit setelah berhenti **[P]** |
| Override | Switch `V18` di dashboard mengaktifkan mode manual **[R]**; mode manual bertahan sampai diubah/reset tanpa batas waktu override, dan mematikan manual memasang jeda 10 menit **[P]** |
| Laporan  | Perubahan nyala/mati pompa dilaporkan lewat telemetri `V18` **[P]**  |

**[K]** Proteksi pompa kering (dry-run) belum ada karena tidak ada sensor level air;
ambang kelembapan sudah dipakai di firmware.

### 10.9 Lampu Kandang Ayam

| Aspek    | Aturan                                                     |
| -------- | ---------------------------------------------------------- |
| Jadwal   | Menyala 17.00–06.00, padam 06.00–17.00 **[R]**               |
| Override | Switch `V19` di dashboard menimpa jadwal selama 1 jam, lalu jadwal mengambil alih **[P]** |

Catatan: jadwal 17.00–06.00 ditetapkan pengguna sebagai pengganti "sesuai jam di
rumah" yang sebelumnya belum jelas (usulan lama 18.00–06.00).

### 10.10 Lampu Lalu Lintas (RYG)

| Fase   | Durasi |
| ------ | ------ |
| Merah  | 15 detik **[R]** |
| Kuning | 5 detik **[R]**  |
| Hijau  | 15 detik **[R]** |

Perangkat kerasnya satu **modul lampu lalu lintas 5 V dengan tiga LED 8 mm**
dalam satu papan (bukan tiga LED terpisah) dengan 4 pin: `R`, `Y`, `G`, `GND`
(common-cathode, tanpa pin VCC). Firmware menganggap masukannya aktif-HIGH. Untuk
modul common-anode (yang punya VCC), ubah `RYG_*_ACTIVE_LEVEL` menjadi `LOW`. **[P]**

Siklus berulang otomatis; status `V0` (`red`/`yellow`/`green`) dilaporkan setiap
pergantian fase. Karena fase kuning hanya 5 detik (lebih pendek dari jeda kirim
10 detik), firmware mengirim paket segera setelah tiap pergantian fase agar
`yellow` tidak terlewat di dashboard. Dashboard dapat memaksa fase lewat command
`status.set` (`red`/`yellow`/`green`); override berlaku 60 detik lalu siklus
otomatis lanjut dengan durasi penuh. Tepukan tangan dari KY-037 (interrupt
`CHANGE` pada GPIO 34, tanpa konstanta polaritas) juga memaksa lampu langsung ke
fase merah dan membatalkan override yang sedang berlaku; debounce 1 detik dan
jeda minimum 10 detik antar paksa merah. **[P]**

### 10.11 Palang Pintu Kompleks

| Aspek           | Aturan                                                              |
| --------------- | ------------------------------------------------------------------- |
| Mengikuti lampu | Lampu hijau membuka palang; merah dan kuning menutup **[R]**        |
| Tepukan         | KY-037 mendeteksi tepukan → lampu dipaksa merah, palang turun, override fase dibatalkan **[R]** |
| Tepi            | Debounce 1 detik; maksimum satu paksa merah per 10 detik **[P]**    |
| Manual          | Buka/tutup dari dashboard (`V1`), berlaku 60 detik lalu palang kembali mengikuti lampu **[P]** |

### 10.12 Deteksi Gempa

| Aspek    | Aturan                                                     |
| -------- | ---------------------------------------------------------- |
| Masukan  | SW-420 mendeteksi getaran berlebih **[R]**                  |
| Deteksi  | `V3` event `getaran_gempa`, `V4` menjadi `getar`; laporan maksimum tiap 5 detik dan kembali `aman` setelah 10 detik tenang **[P]** |
| Laporan  | Dikirim segera ke dashboard **[R]**                         |
| Override | `status.set` pada `V4` memaksa `aman`/`getar` 60 detik **[P]** |
| Penerusan API | Respons `POST /api/telemetry` memuat `gempa: true` selama 30 detik sejak laporan `getar` terakhir **[P]** |
| Respons `dev_rumah` | Saat `gempa: true`, buzzer + LED alarm merah berkedip dan keenam lampu putih (`V9`-`V14`) dipaksa menyala **[P]** |
| Prioritas | Alarm api (KY-026) tetap menang: seluruh lampu putih padam walaupun `gempa: true` **[P]** |
| Pemulihan | Saat `gempa: false`, alarm dan lampu kembali mengikuti jadwal/override **[P]** |

**[K]** Sensitivitas SW-420 (potensiometer) dan ambang getaran aktual belum
ditetapkan di lapangan; refractory 5 detik dan waktu tenang 10 detik adalah nilai
bawaan firmware.

---

## 11. Alur Data

### 11.1 Telemetri

```text
Sensor ──1 dtk──► Agregasi ──10 dtk──► POST /api/telemetry ──► Validasi
                                                                 │
                     ┌───────────────────────────────────────────┤
                     ▼                                           ▼
              Simpan PostgreSQL                          Klaim perintah
              (channels JSONB)                           (pending → sent)
                     │                                           │
                     ▼                                           ▼
            WebSocket ke dashboard                     commands[] di respons
```

### 11.2 Perintah

```text
Dashboard ──POST /commands──► Server ──pending──► (menunggu telemetri berikutnya)
                                                       │
ESP32 ──POST /telemetry──► Server ──sent──────────────┘
                                                       │
ESP32 eksekusi ──acks pada POST berikutnya──► Server ──done──► WebSocket ──► Dashboard
```

### 11.3 Riwayat

Dashboard memakai `GET /api/devices/:id/telemetry` dengan filter `channel`, `from`,
`to`, dan `limit` (maksimum 1000 baris). Grafik riwayat meminta halaman berikutnya
untuk rentang panjang, sehingga data tidak terpotong diam-diam.

---

## 12. Ketahanan dan Kondisi Gagal

| Kondisi                     | Perilaku                                                      |
| --------------------------- | ------------------------------------------------------------- |
| WiFi putus                  | Otomasi tetap berjalan lokal; paket ditahan (tidak ada buffer antrean) dan akumulator jendela tidak dikosongkan sampai POST berhasil **[P]** |
| Server mati                 | Sama seperti WiFi putus; `seq` dikembalikan ke nilai sebelumnya agar percobaan ulang tetap idempoten **[P]** |
| Paket terkirim dua kali     | Diabaikan server karena `UNIQUE (device_id, seq)` **[R]**      |
| Laporan gempa terputus     | Status `getar` kedaluwarsa setelah 30 detik; API mengirim `gempa: false` dan `dev_rumah` kembali normal **[P]** |
| Perintah tidak dieksekusi   | Kedaluwarsa sesuai TTL, dashboard menampilkan `expired` **[R]** |
| Waktu belum sinkron (NTP)   | Fitur berbasis jadwal ditahan; perangkat melaporkan status waktu **[P]** |
| Sensor gagal / nilai aneh   | Channel tersebut tidak disimpan; server melaporkan `invalid_channels` (nilai tidak sah) atau `unknown_channels` (belum terdaftar) **[R]** |
| WebSocket ditolak proxy     | Dashboard turun ke polling REST 3–5 detik **[R]**              |

---

## 13. Keamanan dan Provisioning

1. Tiga kredensial per perangkat: `DEVICE_ID`, `ID_DASHBOARD`, `DASHBOARD_SECRET_KEY`. **[R]**
2. Secret hanya ditampilkan sekali; server menyimpan hash-nya. **[R]**
3. Rotasi secret berarti firmware harus di-flash ulang. **[R]**
4. Semua lalu lintas perangkat memakai HTTPS port 443; tidak ada MQTT/raw TCP. **[R]**
   Firmware memverifikasi sertifikat server dengan root CA yang ditanam di
   `config.h` (`SENTRA_ROOT_CA`) dan menyinkronkan NTP lebih dulu karena
   verifikasi membutuhkan jam yang benar. **[P]**
   Firmware tetap menyediakan mode HTTP polos untuk demo di jaringan lokal
   (`SENTRA_USE_TLS 0`), dan mode HTTPS tanpa verifikasi sertifikat
   (`SENTRA_TLS_INSECURE 1`) hanya untuk pengujian. **[P]**
5. Server memeriksa kepemilikan perangkat di lapisan service, bukan hanya di UI. **[R]**
6. Kredensial firmware tidak ditulis di repositori; disimpan di file konfigurasi lokal
   yang tidak di-commit. **[P]**
7. `DASHBOARD_SECRET_KEY` tidak boleh dicetak ke log serial pada firmware rilis. **[P]**
8. Log Serial Monitor memakai format `[konteks] pesan` dan mencakup kejadian
   penting: WiFi tersambung/terputus, NTP tersinkron, paket terkirim (`seq`,
   `window_ms`), perintah dashboard, serta setiap perubahan status aktuator dan
   sensor. Daftar konteks ada di `firmware/README.md` §4.3. **[P]**

---

## 14. Penyimpanan dan Retensi

| Data          | Tabel            | Keterangan                                    |
| ------------- | ---------------- | --------------------------------------------- |
| Akun          | `users`          | Satu tipe pengguna, tanpa peran admin          |
| Zona          | `zones`          | `room` / `area`                                |
| Perangkat     | `devices`        | `last_seq`, `last_seen_at`, status aktif       |
| Channel       | `device_channels`| Metadata `Vn` per perangkat                    |
| State         | `device_states`  | `desired` dan `reported` per channel stateful  |
| Telemetri     | `telemetry`      | Satu baris per paket, `channels` JSONB         |
| Perintah      | `commands`       | Status, masa berlaku, ack                      |

- Telemetri disimpan **7 hari**, dibersihkan job retensi. **[R]**
- Tidak memakai TimescaleDB pada tahap demo. **[R]**
- Riwayat per channel difilter di level database (`channels ? $n`), bukan di aplikasi.

---

## 15. Ringkasan Channel

| Perangkat    | Jumlah channel | Sensor | Aktuator | Event | Status |
| ------------ | -------------- | ------ | -------- | ----- | ------ |
| `dev_rumah`  | 20             | 4      | 13       | 1     | 2      |
| `dev_jalan`  | 5              | 0      | 1        | 2     | 2      |
| **Total**    | **25**         | **4**  | **14**   | **3** | **4**  |

---

## 16. Keputusan yang Masih Terbuka

| No | Pertanyaan                                                                | Dampak                          |
| -- | ------------------------------------------------------------------------- | ------------------------------- |
| 1  | Ambang sensitivitas SW-420 dan durasi getaran aktual?                     | Sensitivitas deteksi gempa      |
| 2  | Proteksi pompa kering (dry-run) dan sensor level air?                      | Keamanan pompa                  |
| 3  | Sensor pengaman tambahan untuk gerbang garasi (inframerah)?               | Daftar komponen                 |
| 4  | Porsi pakan aktual dan kalibrasi mekanik dispenser?                       | Porsi pakan                     |
| 5  | Fitur perintah suara/chatbot: STT di browser atau di perangkat?           | Board, library, ukuran firmware |

**Sudah diputuskan dan diterapkan di firmware:**

- Suhu 40–<50 °C hanya dicatat ke log serial; alarm suhu aktif ≥ 50 °C dan padam
  ≤ 48 °C. Suhu tinggi tidak mengubah `V5` (`status_api`).
- Override manual: lampu putih, kipas, lampu kandang, `V5`, dan `V16` berlaku
  1 jam; garasi dan override dashboard `dev_jalan` berlaku 60 detik; mode manual
  pompa bertahan sampai diubah/direset. Buzzer/LED alarm manual di `dev_rumah`
  bertahan sampai diubah/direset.
- Garasi: deteksi mobil < 100 cm membuka gerbang otomatis
  (`GARAGE_AUTO_OPEN = true`), menutup 10 detik setelah terbuka, dan menahan
  penutupan 3 detik bila jarak < 20 cm.
- Pakan: jadwal 08.00/13.00/18.00 dengan toleransi 5 menit; dilewati bila sudah
  diberi dalam 60 menit; servo diam 90°, dorong 0° selama 1500 ms, kembali
  90° selama 1500 ms; enum `V16` mencakup `siap`, `memberi`, `selesai`, `gagal`.
- Penyiraman: pompa menyala di bawah 30%, berhenti pada ≥ 45% atau setelah
  60 detik, lalu jeda 10 menit.
- Penamaan lampu putih: `V9` = `lampu_dapur`, `V12` = `lampu_kamar_mandi`;
  jadwal lampu kandang 17.00–06.00; lampu lalu lintas memakai satu modul 5 V
  8 mm (bukan tiga LED terpisah). Lihat §5.1, §5.3, §6.6, §10.9, dan §10.10.

Nilai bawaan lengkap tetap tercatat di `firmware/README.md` §5 dan dapat diubah
di Bagian 1 sketch tanpa menyentuh server.

---

## 17. Firmware Perangkat

Firmware berada di repositori dashboard sebagai **dua sketch terpisah**, satu
folder per board:

| Board           | Sketch                                   | `device_id` | Sektor           |
| --------------- | ---------------------------------------- | ----------- | ---------------- |
| ESP32-S3        | `firmware/esp32-s3/esp32-s3.ino`         | `dev_rumah` | Rumah + Belakang |
| ESP32-DevKit V1 | `firmware/esp32-devkitv1/esp32-devkitv1.ino` | `dev_jalan` | Jalan + Umum |

Nama berkas `.ino` harus sama dengan nama foldernya karena Arduino IDE dan
`arduino-cli` menolak sketch yang tidak sesuai. `config.h` bersifat lokal dan
tidak di-commit; contohnya `config.h.example` di masing-masing folder.

| Aspek              | Penerapan                                                  |
| ------------------ | ---------------------------------------------------------- |
| Pemilihan board    | Ditentukan oleh folder sketch; tidak ada lagi `DEVICE_ROLE` |
| Modul sektor       | Tiap sektor adalah blok fungsi `begin/sample/automate` di berkas yang sama |
| Sampling           | 1 detik untuk sensor cepat, 2 detik untuk DHT22 dan FC-28   |
| Pengiriman         | Satu POST tiap 10 detik, atau segera saat event kritis dan ganti fase RYG |
| Perintah           | Dibaca dari respons POST, dieksekusi, di-ack pada paket berikutnya |
| `seq`              | Disimpan ke NVS tiap 30 paket, ditambah lonjakan 40 saat boot agar tidak duplikat |
| Koneksi TLS        | `WiFiClientSecure`; mode tanpa verifikasi sertifikat hanya untuk demo |
| Servo              | LEDC bawaan core, bukan library `ESP32Servo` (lihat catatan di bawah) |

Catatan penting:

1. Library `ESP32Servo` versi 3.2.1 **tidak dapat dikompilasi** dengan ESP32 core
   4.0.0 karena masih memakai `driver/mcpwm.h` yang sudah dipindahkan. Firmware
   karena itu menggerakkan servo langsung lewat `ledcAttach`/`ledcWrite`.
2. Firmware **tidak** memakai ArduinoJson; pembentukan dan pembacaan JSON dilakukan
   manual agar tidak menambah dependensi.
3. Balasan HTTP 200 menandai paket diterima dan `seq` dipakai permanen. Bila respons
   hilang di jaringan, perintah yang sudah diklaim server tidak dikirim ulang oleh
   server, sehingga perintah itu gagal dieksekusi. Ini konsekuensi kontrak yang
   sekarang dan dicatat di `firmware/README.md`.

---

## 18. Referensi

- `rancangan.txt` — daftar komponen dan logika awal (berkas lokal, tidak di-commit).
- `firmware/README.md` — wiring, daftar channel, langkah flash, dan nilai ambang.
- `firmware/esp32-s3/esp32-s3.ino` — implementasi firmware `dev_rumah` (Rumah + Belakang).
- `firmware/esp32-devkitv1/esp32-devkitv1.ino` — implementasi firmware `dev_jalan` (Jalan + Umum).
- `PRD.md` — kontrak payload, channel, akun, dan aturan bisnis.
- `STRUCTURE.md` — struktur folder backend.
- `database/schema.sql` — skema database aktual.
- `README.md` (repositori dashboard) — cara menjalankan frontend.
