# GUIDE.md — Panduan Pemasangan per Zona dan Channel `Vn`

Panduan ini disusun **per zona** (Rumah, Belakang, Jalan, Umum). Tiap zona memuat
langkah memasang sensor/aktuator ke ESP32, lalu channel `Vn` yang harus dibuat di
dashboard untuk komponen zona itu.

Pembagian zona ke board:

| Zona        | Board            | Sketch                                       | Device ID (dari dashboard) |
| ----------- | ---------------- | -------------------------------------------- | -------------------------- |
| **Rumah**   | ESP32-S3         | `firmware/esp32-s3/esp32-s3.ino`             | sama untuk Rumah + Belakang |
| **Belakang**| ESP32-S3         | idem                                         | idem                       |
| **Jalan**   | ESP32-DevKit V1  | `firmware/esp32-devkitv1/esp32-devkitv1.ino` | sama untuk Jalan + Umum    |
| **Umum**    | ESP32-DevKit V1  | idem                                         | idem                       |

> Satu board merangkap **dua zona**, jadi di dashboard cukup **satu perangkat per
> board**. Channel `Vn` milik perangkat, bukan milik zona — pengelompokan zona di
> sini hanya untuk memandu pemasangan.

Referensi lain: `ARCHITECTURE.md` §5–§7 dan `firmware/README.md`.

---

## 0. Persiapan Umum (Berlaku untuk Semua Zona)

### 0.1 Yang perlu disiapkan

- Kabel jumper, terminal block/titik solder untuk "akar" catu daya, tang kupas.
- Resistor: **220 Ω** (LED), **1 kΩ + 2 kΩ** (pembagi HC-SR04), **10 kΩ** (pull-up
  DHT22 telanjang, jika belum ada di modul).
- Kapasitor elektrolit **470–1000 µF** untuk rel 5 V servo.
- Catu daya **5 V terpisah** minimal 1 A (DevKit, 1 servo) atau 3 A (S3, 3 servo +
  pompa).
- Sumber listrik board: USB dari laptop/charger.

### 0.2 Membaca label pin — jangan menebak dari posisi

Modul dari produsen berbeda bisa berbeda urutan pin. **Jangan menebak dari posisi** —
baca tulisan di PCB dekat pin. Banyak label mirip tetapi artinya berbeda.

**Daya (power)**

| Label                                     | Arti                                                  | Sambungkan ke / catatan                                            |
| ----------------------------------------- | ----------------------------------------------------- | ------------------------------------------------------------------ |
| `VCC`, `VDD`, `V+`, `+`, `3V3`, `5V`      | Catu positif modul                                    | Rel `3V3` atau `5V` (lihat langkah zona)                           |
| `VIN`                                     | Tegangan input utama **papan mikrokontroler** (sebelum regulator) | Bukan pin catu modul. Jangan diberi 5 V eksternal saat USB terpasang (§0.4) |
| `GND`, `VSS`, `-`                         | Ground / kutub negatif (0 V)                          | Rel `GND`; wajib tersambung bersama semua komponen                 |
| `JD-VCC` (khusus modul relay)             | Catu kumparan relay, terpisah dari sisi logika        | Pada modul ber-jumper `JD-VCC`–`VCC`, biarkan jumper terpasang dan beri 5 V di `VCC` |

**Sinyal**

| Label                                     | Arti                                                  | Sambungkan ke / catatan                                            |
| ----------------------------------------- | ----------------------------------------------------- | ------------------------------------------------------------------ |
| `IN`, `IN1`, `IN2`, …                     | Masukan perintah ke modul aktuator (relay/driver)     | GPIO sesuai zona                                                   |
| `DO`, `D0`, `OUT`, `S`                    | Keluaran digital sensor (HIGH/LOW)                    | GPIO sesuai zona. **`D0` di sini DO, bukan GPIO0**                 |
| `AO`, `A0`                                | Keluaran analog sensor (tegangan halus)               | Hanya FC-28 yang memakai (GPIO 1, ADC1)                            |
| `DATA`, `DQ`, `OUT`, `S`                  | Jalur data satu kabel (mis. DHT22)                    | GPIO sesuai zona                                                   |
| `TRIG`, `ECHO`                            | Pemicu & gema HC-SR04                                 | GPIO 5 dan GPIO 6 (ECHO lewat pembagi)                             |
| `SIG`, `S`                                | Sinyal PWM servo/driver                               | GPIO sesuai zona                                                   |
| `EN`, `RST`                               | Enable / reset chip                                   | Biarkan kosong                                                     |
| `INT`                                     | Pemicu interrupt dari sensor                          | Tidak dipakai firmware; biarkan kosong                             |
| `SDA`, `SCL`                              | Komunikasi I2C                                        | Tidak dipakai proyek ini                                           |
| `TX`, `RX`                                | Komunikasi UART serial                                | Tidak dipakai proyek ini (`TX0`/`RX0` dipakai USB)                 |
| `MOSI`, `MISO`, `SCK`, `CS`/`SS`          | Komunikasi SPI                                        | Tidak dipakai proyek ini                                           |
| `PWM`, `~`                                | Pin/keluaran ber-PWM                                  | Servo memakai LEDC di GPIO sesuai zona                             |
| `R`, `Y`, `G` (khusus modul RYG)          | Merah, kuning, hijau                                  | GPIO 25/26/27 — **`G` di sini Green, bukan Ground**                |
| `NC`                                      | Tidak tersambung di dalam modul sensor                | Biarkan kosong                                                     |

**Terminal beban modul relay 5 V (baut biru/hijau)**

| Label | Arti                                                | Sambungkan ke                  |
| ----- | --------------------------------------------------- | ------------------------------ |
| `COM` | Common — jalur utama/tengah                         | Positif catu 5 V eksternal     |
| `NO`  | Normally Open — tersambung saat relay aktif         | Positif pompa                  |
| `NC`  | Normally Closed — tersambung saat relay mati        | Tidak dipakai                  |

**Jangan tertukar**

1. `G` di modul sensor umumnya **Ground**, tetapi di modul RYG `G` berarti
   **Green** (hijau); ground modul RYG ditulis `GND`.
2. `DO`/`D0` di modul sensor = digital output, sedangkan `D0`, `D1`, `D23` di
   silkscreen papan ESP32 = nomor GPIO (`GPIO0`, `GPIO1`, `GPIO23`). Dokumen ini
   selalu memakai nomor GPIO, bukan label `Dn`.
3. `NC` di modul sensor = tidak tersambung, tetapi `NC` di terminal relay =
   Normally Closed.
4. `IN` = masukan sinyal, bukan catu daya; `VIN` = masukan daya papan, bukan pin
   sinyal.
5. `S` berarti *Signal* — isinya mengikuti modulnya (digital output, data, atau
   PWM).
6. `VCC`/`V+`/`+` = positif, `GND`/`VSS`/`-` = negatif. Salah tukar dapat merusak
   modul.

Aturan aman:

1. Sensor logika (DHT22, KY-026, KY-037, SW-420, FC-28) diberi catu **3,3 V** karena
   GPIO ESP32 hanya tahan 3,3 V.
2. Pin yang tidak disebut firmware dibiarkan kosong.
3. Kerjakan wiring saat board **tidak** tersambung USB/catu daya.
4. Salah tukar `VCC`/`GND` dapat merusak modul.

### 0.3 Pinout modul yang dipakai

Hasil penelusuran datasheet/penjual untuk tiap modul di proyek ini. **Urutan pin
fisik bisa berbeda antar batch** — yang penting nama labelnya, bukan posisinya.

| Modul | Jumlah pin | Label pin (arti) | Keluaran saat mendeteksi |
| ----- | ---------- | ---------------- | ------------------------ |
| **DHT22 / AM2302** (telanjang) | 4 | 1 `VCC`, 2 `DATA`, 3 `NC`, 4 `GND` | — (data digital) |
| **DHT22 modul** | 3 | `VCC`/`+`, `OUT`, `GND`/`−` | — (pull-up 10 kΩ sudah ada di modul) |
| **HC-SR04** | 4 | `VCC`, `TRIG`, `ECHO`, `GND` | — (`ECHO` keluaran 5 V) |
| **KY-026** (api) | 4 | `A0` (analog), `G` (ground), `+`/`VCC`, `D0` (digital) | `DO` **LOW** saat ada api (mayoritas clone) |
| **KY-037** (suara) | 4 | `A0`, `G`, `+`/`VCC`, `D0` | `DO` berubah saat suara melewati ambang (polaritas beda antar clone) |
| **SW-420** (getaran) | 3 | `DO`, `GND`, `VCC` | `DO` **HIGH** saat bergetar |
| **FC-28 / YL-69** (tanah) | 4 | `VCC`, `GND`, `DO`, `AO` | `DO` HIGH saat kering; `AO` tinggi saat kering, rendah saat basah |
| **HW-508** (buzzer) | 3 | versi **aktif**: `VCC`, `GND`, `I/O`; versi **pasif** (KY-006): `S`, tengah `NC`, `−` | — |
| **Relay 1 kanal 5 V** | kontrol 3 + beban 3 | kontrol `VCC`, `GND`, `IN` (+ jumper `JD-VCC`); beban `NO`, `COM`, `NC` | `IN` **LOW** = relay aktif |
| **Modul RYG 8 mm** | 4 | `GND`, `R`, `Y`, `G` | masukan **HIGH** = LED menyala |

Catatan per modul:

1. **DHT22 telanjang** butuh pull-up 10 kΩ antara `DATA` dan `VCC`; versi modul
   3 pin sudah memuatnya. Pin 3 `NC` dibiarkan kosong.
2. **HC-SR04** bekerja di 5 V; `ECHO` mengeluarkan 5 V sehingga wajib lewat pembagi
   tegangan sebelum masuk GPIO ESP32 (lihat Zona Rumah).
3. **KY-026** dan **KY-037** memakai komparator LM393: `D0` hanya berubah saat
   melewati ambang potensiometer, `A0` selalu mengikuti intensitas. Polaritas `D0`
   berbeda antar clone. **KY-026** (api, `dev_rumah`) dibaca sebagai level dengan
   bawaan `FLAME_ACTIVE_LOW = false` (aktif-HIGH) dan `INPUT_PULLUP`; sesuaikan
   konstanta itu bila modul Bos aktif-LOW. **KY-037** (suara, `dev_jalan`) dipicu
   lewat interrupt `CHANGE` pada GPIO 34, sehingga tidak bergantung polaritas dan
   tidak punya konstanta `CLAP_ACTIVE_LOW`; cek LED indikator modul bila ingin
   memastikan sinyalnya. Sebagian clone KY-026 hanya boleh diberi 5 V; bila ragu,
   pakai 3,3 V dulu dan pastikan modul tidak panas.
4. **SW-420**: sumber menyebut `DO` HIGH saat bergetar, cocok dengan
   `VIBRATION_ACTIVE_LOW = false` di firmware. Bila modul Bos kebalikannya, ubah
   konstanta itu menjadi `true`.
5. **FC-28**: firmware membaca `AO` (GPIO 1, ADC1); `DO` tidak dipakai. Beri catu
   3,3 V agar `AO` tidak melebihi batas ADC ESP32.
6. **HW-508** dijual dalam dua jenis: **aktif** (3 pin `VCC`/`GND`/`I/O`, berbunyi
   dengan level statis) dan **pasif** (3 pin `S`, tengah `NC`, `−`, butuh sinyal
   kotak seperti `tone()`). Firmware saat ini menulis buzzer sebagai level statis,
   jadi hanya versi **aktif** yang berbunyi penuh; versi pasif hanya berbunyi
   "klik". Pastikan jenis modul sebelum memesan.
7. **Relay**: jumper `JD-VCC`–`VCC` dibiarkan terpasang dan modul diberi 5 V di
   `VCC`. Mayoritas modul relay ber-opto aktif-LOW, sedangkan bawaan firmware
   `PUMP_ACTIVE_LEVEL = HIGH` — ubah ke `LOW` bila pompa justru menyala saat
   seharusnya mati. Sisi beban memakai `COM` dan `NO`, `NC` dibiarkan kosong.
8. **Modul RYG**: 4 pin `GND`/`R`/`Y`/`G`, common-cathode, resistor pembatas sudah
   ada di modul, dan bekerja pada 3,3 V (sedikit lebih redup). Tidak ada pin VCC.

### 0.4 Pola catu daya "akar"

Semua pin `VCC` komponen tersambung **paralel** ke satu rel, jadi cukup satu pin
board per rel. Kabel dari pin board menuju satu titik kumpul (terminal/akar), lalu
bercabang ke tiap komponen.

| Rel | Sumber | Dipakai untuk | Perkiraan arus |
| --- | ------ | ------------- | -------------- |
| **3V3** | pin `3V3` ESP32 | DHT22, KY-026, FC-28 (S3); KY-037, SW-420 (DevKit) | total < 100 mA |
| **5V sensor** | pin `5V` ESP32 (dari USB) | HC-SR04, HW-508, modul relay (khusus S3) | ± 115 mA |
| **5V aktuator** | catu 5 V **eksternal** | servo (3 di S3, 1 di DevKit) + pompa 5 V (S3) | sampai beberapa ampere |
| **GND** | pin `GND` ESP32 + `GND` catu eksternal | semua komponen | — |

```text
ESP32 3V3 ──●── DHT22 VCC
            ├── KY-026 VCC
            ├── FC-28 VCC
            └── (DevKit: KY-037 VCC, SW-420 VCC)

ESP32 5V  ──●── HC-SR04 VCC
            ├── HW-508 VCC
            └── Relay VCC

Catu 5V   ──●── Servo ×3 VCC
eksternal   ├── Pompa 5V (lewat relay)
            └── kapasitor 470–1000 µF ke GND

ESP32 GND ──●── semua GND sensor
            ├── semua GND servo/pompa/driver
            └── GND catu 5V eksternal
```

Hal wajib diperhatikan:

- Servo dan pompa **jangan** diberi daya dari pin 5V/3V3 ESP32; lonjakan arusnya
  menyebabkan ESP32 reset atau board rusak.
- **Jangan** menyambungkan keluaran 5 V catu eksternal ke pin `5V`/`VIN` ESP32
  selama USB tersambung. Hubungan catu eksternal dengan ESP32 cukup lewat GND.
- Titik temu GND dibuat satu (dekat catu), kabel ground motor lebih tebal (20–22
  AWG), dan jangan lewatkan ground motor melalui jalur ground sensor.
- Bila servo berputar berlawanan arah, jangan balik kabel: ubah konstanta derajat
  (`*_DEG`) di **Bagian 1 — PENGATURAN** sketch.
- Bila komponen nyala saat seharusnya mati (relay/buzzer/sensor), ubah konstanta
  `*_ACTIVE_LEVEL`/`*_ACTIVE_LOW` di Bagian 1 — bukan tukar kabel atau channel.

### 0.5 Channel `Vn` di dashboard — aturan umum

1. Jalankan backend (`sentra-api`, port 3000) dan dashboard (`npm run dev`, 5173),
   lalu masuk.
2. Buka **Pengaturan → Perangkat → Daftarkan perangkat** untuk tiap board:
   - ESP32-S3: satu perangkat (mis. nama "Node Rumah + Belakang", zona `Rumah`).
   - ESP32-DevKit V1: satu perangkat (mis. "Node Jalan + Umum", zona `Jalan`).
   - Panel **Kredensial perangkat** menampilkan **Device ID** (`dev_` + 16 heksadesimal
     acak, **bukan** tulisan `dev_rumah`), **ID Dashboard**, dan **Dashboard Secret
     Key** yang hanya tampil **sekali**. Salin ke `config.h`:
     `DEVICE_ID`, `ID_DASHBOARD`, `DASHBOARD_SECRET_KEY`. Bila secret hilang, pakai
     **Rotasi secret** di halaman **Kelola** lalu flash ulang.
3. Isi juga `WIFI_SSID`, `WIFI_PASSWORD`, `SENTRA_HOST`, `SENTRA_PORT`,
   `SENTRA_USE_TLS`, `SENTRA_TLS_INSECURE`, `SENTRA_PATH "/api/telemetry"`.
   Salin `config.h.example` → `config.h` di folder sketch yang sama. `config.h` tidak
   di-commit.
   - **Server HTTPS (produksi, mis. InstaBox):** `SENTRA_HOST` berisi host tanpa
     `https://` (mis. `3000-xxxx.instabox.tech`), `SENTRA_PORT 443`,
     `SENTRA_USE_TLS 1`, `SENTRA_TLS_INSECURE 0`, dan `SENTRA_ROOT_CA` diisi root CA
     penerbit sertifikat (contoh Amazon Root CA 1 tersedia di `config.h.example`).
     Firmware menyinkronkan NTP dulu sebelum mengirim karena verifikasi sertifikat
     membutuhkan jam yang benar.
   - **Uji LAN (HTTP polos):** `SENTRA_HOST` berisi IP backend, `SENTRA_PORT 3000`,
     `SENTRA_USE_TLS 0`. Mode `SENTRA_TLS_INSECURE 1` hanya untuk uji lokal.
4. Flash sesuai board (ESP32S3 Dev Module / ESP32 Dev Module), buka Serial Monitor
   115200, cek `[boot] sektor: ...` dan `[boot] jumlah channel: 20` (S3) atau `5`
   (DevKit).
5. Buka **Pengaturan → Perangkat → Kelola** pada perangkat → isi form **Tambah
   channel** untuk setiap `Vn` di tabel zona:
   - **Nama channel**: `V` + angka, mis. `V0`; tidak bisa diubah setelah disimpan.
   - **Key internal**: huruf kecil/angka/garis bawah, diawali huruf (mis.
     `suhu_ruang`); hanya label internal.
   - **Jenis channel**: Sensor (Angka; widget Grafik garis/Gauge; isi Satuan,
     Min/Max) · Aktuator (Boolean; Saklar; isi Label nyala/mati) · Status (Teks;
     Status; isi **Nilai status** 2–20 nilai dipisah koma, peka huruf besar/kecil;
     opsional isi **Label** tiap nilai, mis. `yellow` → `Kuning`) ·
     Event (Boolean; Tombol; pilih **Arah interaksi** wajib: Masuk saja `in` / Keluar
     saja `out` / Dua arah).
   - Urutan penambahan bebas; nama `Vn` dan jenisnya harus cocok dengan tabel zona.
6. Status perangkat menjadi **Online** setelah telemetri pertama diterima (± 10
   detik setelah WiFi tersambung). **Buka kontrol** untuk melihat widget.

---

## 1. Zona Rumah — ESP32-S3

Sumber: sensor/aktuator di area rumah. Semua dipasang ke board ESP32-S3 yang sama
dengan Zona Belakang.

### 1.1 Daftar pin

| Komponen              | Pin komponen yang dipakai                      | GPIO ESP32-S3 | Channel |
| --------------------- | ---------------------------------------------- | ------------- | ------- |
| DHT22                 | `VCC`→3V3, `GND`→GND, `DATA`                   | 4             | `V0`, `V1` |
| HC-SR04               | `VCC`→5V, `GND`→GND, `TRIG`; `ECHO` via pembagi | 5 (`TRIG`), 6 (`ECHO`) | `V4` |
| KY-026                | `VCC`→3V3, `GND`→GND, `DO`; `AO` kosong        | 7             | `V5`    |
| Servo pintu           | `SIG`; `VCC`→5V eksternal; `GND`→GND           | 8             | `V2`    |
| Servo garasi          | `SIG`; `VCC`→5V eksternal; `GND`→GND           | 9             | `V3`    |
| HW-508 buzzer         | `VCC`→5V, `GND`→GND, `I/O` (versi aktif; lihat §0.3) | 10            | `V6`    |
| LED alarm merah       | anoda via 220 Ω; katoda→GND                    | 11            | `V7`    |
| Driver kipas          | `SIG`; daya motor dari catu terpisah; GND bersama | 12         | `V8`    |
| LED lampu putih       | anoda via 220 Ω; katoda→GND                    | 13, 14, 47, 39, 40, 41 | `V9`–`V14` |

Catatan pin: GPIO 38 dan 48 tidak dipakai karena terhubung ke LED RGB onboard
(GPIO 38 pada board v1.1, GPIO 48 pada v1.0). GPIO 39–42 dipakai sebagai GPIO
biasa; jangan pakai JTAG eksternal di pin tersebut saat wiring terpasang.

### 1.2 Langkah pemasangan

Kerjakan berurutan; board belum disambungkan ke USB.

1. **DHT22 → GPIO 4**
   - Modul 3 pin: `VCC` → akar 3V3, `GND` → akar GND, `OUT`/`DATA` → GPIO 4.
   - Komponen 4 kaki: `VCC` → 3V3, `DATA` → GPIO 4, `NC` kosong, `GND` → GND.
     Tambahkan resistor 10 kΩ antara `DATA` dan `3V3`.
2. **HC-SR04 → GPIO 5 dan 6**
   - `VCC` → akar 5V, `GND` → akar GND, `TRIG` → GPIO 5.
   - `ECHO` → pembagi tegangan: `ECHO` — 1 kΩ — titik tengah → GPIO 6, dan titik
     tengah — 2 kΩ → GND. Jangan sambung `ECHO` langsung ke GPIO 6 (keluarannya 5 V).
3. **KY-026 → GPIO 7**
   - `VCC` → akar 3V3, `GND` → akar GND, `DO` → GPIO 7, `AO` biarkan kosong.
   - Bawaan firmware `FLAME_ACTIVE_LOW = false` (aktif-HIGH) dengan `INPUT_PULLUP`,
     jadi saat sensor belum tercolok atau idle statusnya `aman`. Bila modul Bos
     memberi LOW saat ada api, ubah menjadi `true`. Potensiometer mengatur
     sensitivitas.
4. **Servo pintu → GPIO 8**
   - `SIG` (oranye/kuning) → GPIO 8.
   - `VCC` (merah) → rel 5 V **eksternal** (bukan pin 5V ESP32).
   - `GND` (cokelat/hitam) → titik temu GND.
5. **Servo garasi → GPIO 9**
   - Sama seperti servo pintu, `SIG` → GPIO 9, `VCC` → 5 V eksternal, `GND` → GND.
   - Pasang kapasitor 470–1000 µF di rel 5 V dekat kedua servo.
6. **HW-508 buzzer → GPIO 10**
   - Versi aktif (3 pin): `VCC` → akar 5V, `GND` → akar GND, `I/O` (kadang `S`) → GPIO 10.
   - `I/O` adalah masukan modul, jadi sinyal 3,3 V dari GPIO aman.
   - Versi pasif (pin `S`, tengah `NC`, `−`): hanya butuh `S` → GPIO 10 dan `−` → GND,
     tetapi firmware menulis buzzer sebagai level statis sehingga bunyinya hanya
     "klik". Lihat §0.3 catatan 6.
7. **LED alarm merah → GPIO 11**
   - Kaki panjang (anoda) → resistor 220 Ω → GPIO 11; kaki pendek (katoda) → GND.
8. **Driver kipas → GPIO 12**
   - `SIG` driver (MOSFET/modul relay) → GPIO 12; motor TIDAK langsung ke GPIO.
   - Daya motor dari catu terpisah; GND motor/driver ke titik temu GND. Tambahkan
     dioda flyback pada motor.
9. **Enam LED lampu putih**

   | Lampu               | GPIO |
   | ------------------- | ---- |
   | dapur (`V9`)        | 13   |
   | ruang tengah (`V10`)| 14   |
   | kamar (`V11`)       | 47   |
   | kamar mandi (`V12`) | 39   |
   | garasi (`V13`)      | 40   |
   | depan (`V14`)       | 41   |

   Semua LED: anoda → resistor 220 Ω → GPIO, katoda → GND.

10. **Penyelesaian**: cek ulang semua jalur 3V3/5V/GND, baru sambungkan USB, flash
    firmware S3 (setelah `config.h` diisi), lalu buka Serial Monitor 115200.

### 1.3 Channel `Vn` Zona Rumah

Tambahkan lewat **Pengaturan → Perangkat → Kelola → Tambah channel**:

| Channel | Key internal         | Jenis    | Widget       | Satuan / Rentang | Nilai status / Arah / Label | Terhubung ke |
| ------- | -------------------- | -------- | ------------ | ---------------- | --------------------------- | ------------ |
| `V0`    | `suhu_ruang`         | Sensor   | Grafik garis | °C, 0–60         | —                           | DHT22 (4)    |
| `V1`    | `kelembapan_ruang`   | Sensor   | Grafik garis | %, 0–100         | —                           | DHT22 (4)    |
| `V2`    | `pintu_depan`        | Aktuator | Saklar       | —                | Terbuka / Tertutup          | Servo pintu (8) |
| `V3`    | `gerbang_garasi`     | Aktuator | Saklar       | —                | Terbuka / Tertutup          | Servo garasi (9) |
| `V4`    | `jarak_mobil`        | Sensor   | Grafik garis | cm, 2–400        | —                           | HC-SR04 (5, 6) |
| `V5`    | `status_api`         | Status   | Status       | —                | `aman`, `bahaya`            | KY-026 (7)   |
| `V6`    | `buzzer_alarm`       | Aktuator | Saklar       | —                | Nyala / Mati                | HW-508 (10)  |
| `V7`    | `led_alarm`          | Aktuator | Saklar       | —                | Nyala / Mati                | LED alarm (11) |
| `V8`    | `kipas_ruang`        | Aktuator | Saklar       | —                | Nyala / Mati                | Driver kipas (12) |
| `V9`    | `lampu_dapur`        | Aktuator | Saklar       | —                | Nyala / Mati                | LED (13)     |
| `V10`   | `lampu_ruang_tengah` | Aktuator | Saklar       | —                | Nyala / Mati                | LED (14)     |
| `V11`   | `lampu_kamar`        | Aktuator | Saklar       | -                | Nyala / Mati                | LED (47)     |
| `V12`   | `lampu_kamar_mandi`  | Aktuator | Saklar       | —                | Nyala / Mati                | LED (39)     |
| `V13`   | `lampu_garasi`       | Aktuator | Saklar       | —                | Nyala / Mati                | LED (40)     |
| `V14`   | `lampu_depan`        | Aktuator | Saklar       | —                | Nyala / Mati                | LED (41)     |

Uji Zona Rumah: `V0`/`V1` terisi suhu dan kelembapan; `V4` berubah saat tangan
didekatkan ke HC-SR04; `V5` menjadi `bahaya` saat api dideteksi dan buzzer + LED
alarm bereaksi; tekankan tombol `V2`/`V3`/`V6`/`V8`–`V14` di dashboard dan lihat
reaksi fisiknya. Tombol **Aman**/**Bahaya** pada kartu `V5` memaksa status selama
1 jam tanpa mengubah bunyi buzzer atau LED alarm.

Uji respons gempa: kirim status `getar` ke `V4` (`status_gempa`) lewat tombol
**Terjadi Gempa** di kartu `V4` Zona Umum. Dalam satu jendela telemetri
(maksimal sekitar 10 detik), `dev_rumah` menerima flag `gempa: true` dari API:
buzzer berbunyi, LED alarm merah berkedip, dan keenam lampu putih `V9`-`V14`
menyala walaupun di luar jadwal. Bila KY-026 mendeteksi api saat yang sama,
seluruh lampu putih padam karena prioritas kebakaran. Setelah `V4` kembali
`aman` (atau override 60 detik berakhir), alarm dan lampu kembali normal.

---

## 2. Zona Belakang — ESP32-S3

Dipasang di board ESP32-S3 yang sama dengan Zona Rumah (pin tidak bertabrakan).

### 2.1 Daftar pin

| Komponen             | Pin komponen yang dipakai                              | GPIO ESP32-S3 | Channel |
| -------------------- | ------------------------------------------------------ | ------------- | ------- |
| FC-28                | modul: `VCC`→3V3, `GND`→GND, `AO`; `DO` kosong; probe A/B | 1 (ADC1)  | `V17`   |
| Modul relay + pompa  | kontrol: `VCC`→5V, `GND`→GND, `IN`; beban: `COM`, `NO` | 2             | `V18`   |
| Servo pakan          | `SIG`; `VCC`→5V eksternal; `GND`→GND                   | 42            | `V15`, `V16` |
| LED kandang          | anoda via 220 Ω; katoda→GND                            | 21            | `V19`   |

### 2.2 Langkah pemasangan

1. **FC-28 → GPIO 1**
   - Modul: `VCC` → akar 3V3, `GND` → akar GND, `AO` → GPIO 1, `DO` biarkan kosong.
   - Sambungkan probe 2 kabel (`A`, `B`) ke pin probe modul, lalu tancapkan probe
     ke tanah.
   - Modul diberi 3,3 V agar `AO` tidak melebihi batas ADC ESP32. Bila memakai catu
     5 V, `AO` wajib diturunkan dengan pembagi sebelum masuk GPIO 1.
2. **Modul relay + pompa 5V → GPIO 2**
   - Kontrol: `VCC` → akar 5V, `GND` → akar GND, `IN` → GPIO 2.
   - Beban: positif catu 5 V eksternal → `COM`; `NO` → positif pompa; negatif pompa
     → GND catu eksternal. Jangan memberi daya pompa dari pin ESP32.
   - Umumnya relay aktif-LOW; bila pompa terbalik logikanya, ubah
     `PUMP_ACTIVE_LEVEL` menjadi `LOW` di Bagian 1.
3. **Servo pakan → GPIO 42**
   - `SIG` → GPIO 42, `VCC` → rel 5 V eksternal, `GND` → titik temu GND.
   - Servo ini tidak punya saklar di dashboard; gerakannya dipicu tombol `V15`.
4. **LED kandang → GPIO 21**
   - Anoda → resistor 220 Ω → GPIO 21; katoda → GND.
5. Cek ulang jalur, nyalakan board, lalu lanjut ke channel di bawah.

### 2.3 Channel `Vn` Zona Belakang

| Channel | Key internal     | Jenis    | Widget | Satuan / Rentang | Nilai status / Arah / Label           | Terhubung ke |
| ------- | ---------------- | -------- | ------ | ---------------- | ------------------------------------- | ------------ |
| `V15`   | `beri_pakan`     | Event    | Tombol | —                | Arah: **Keluar saja** (`out`)         | Servo pakan (42) |
| `V16`   | `status_pakan`   | Status   | Status | —                | `siap`, `memberi`, `selesai`, `gagal` | Servo pakan (42) |
| `V17`   | `kelembapan_tanah` | Sensor | Gauge  | %, 0–100         | —                                     | FC-28 (1)    |
| `V18`   | `pompa_air`      | Aktuator | Saklar | —                | Nyala / Mati                          | Relay (2)    |
| `V19`   | `lampu_kandang`  | Aktuator | Saklar | —                | Nyala / Mati                          | LED kandang (21) |

Catatan: `V15` tidak punya umpan balik boolean; menekannya mengirim `button.press`
yang memicu siklus pakan. Status siklus tampil di `V16`.

Kalibrasi FC-28: baca nilai `kelembapan_tanah` saat tanah kering dan saat basah,
lalu sesuaikan `SOIL_RAW_DRY` dan `SOIL_RAW_WET` di **Bagian 1 — PENGATURAN**
`firmware/esp32-s3/esp32-s3.ino`.

Uji Zona Belakang: `V17` menampilkan persen kelembapan; `V18` menyalakan pompa;
`V19` menyalakan lampu kandang (otomatis juga menyala 17.00–06.00; saklar
dashboard menjadi override 1 jam); tombol `V15` menggerakkan servo pakan dan
`V16` berubah `memberi` → `selesai`. Tombol **Siap**/**Sedang Memberi
Pakan**/**Pakan Selesai**/**Gagal** pada kartu `V16` memaksa status pakan
selama 1 jam.

---

## 3. Zona Jalan — ESP32-DevKit V1

Satu board ESP32-DevKit V1 dipakai bersama Zona Umum.

### 3.1 Daftar pin

| Komponen            | Pin komponen yang dipakai                    | GPIO ESP32 | Channel |
| ------------------- | --------------------------------------------- | ---------- | ------- |
| Servo palang        | `SIG`; `VCC`→5V eksternal; `GND`→GND          | 13         | `V1`    |
| KY-037              | `VCC`→3V3, `GND`→GND, `DO`; `AO` kosong       | 34         | `V2`    |
| Modul RYG — `R`      | pin `R`; `GND` modul→GND board                | 25         | `V0`    |
| Modul RYG — `Y`      | pin `Y`; `GND` modul→GND board                | 26         | `V0`    |
| Modul RYG — `G`      | pin `G`; `GND` modul→GND board                | 27         | `V0`    |

### 3.2 Langkah pemasangan

1. **Servo palang → GPIO 13**
   - `SIG` → GPIO 13, `VCC` → rel 5 V eksternal (catu 5 V minimal 1 A), `GND` →
     titik temu GND.
   - Pasang kapasitor 470 µF di rel 5 V dekat servo.
2. **KY-037 → GPIO 34**
   - `VCC` → akar 3V3, `GND` → akar GND, `DO` → GPIO 34, `AO` kosong.
   - GPIO 34 adalah pin input-only; jangan diberi resistor pull-up eksternal.
   - Firmware memicu KY-037 dari interrupt `CHANGE` pada `DO` (tanpa konstanta
     polaritas), lalu menerapkan debounce 1 detik dan jeda minimum 10 detik antar
     paksa merah. Potensiometer mengatur sensitivitas tepukan.
3. **Modul lampu lalu lintas 5 V 8 mm (RYG)**
   - Modul ini satu papan berisi tiga LED 8 mm (merah, kuning, hijau), bukan
     tiga LED terpisah.
   - Modul hanya punya **4 pin: `R`, `Y`, `G`, `GND`** (common-cathode). Tidak
     ada pin VCC, jadi tidak ada kabel 5 V ke modul.
   - `GND` modul → GND board (titik temu GND yang sama dengan servo).
   - `R` → GPIO 25, `Y` → GPIO 26, `G` → GPIO 27.
   - Resistor 220 Ω tidak diperlukan karena sudah ada di modul. Bila nanti
     memakai modul common-anode (yang punya VCC), ubah `RYG_*_ACTIVE_LEVEL`
     menjadi `LOW`.
4. Cek ulang jalur (ingat: GPIO 6–11 pada DevKit V1 tidak boleh dipakai), nyalakan
   board, flash firmware DevKit.

### 3.3 Channel `Vn` Zona Jalan

| Channel | Key internal   | Jenis    | Widget | Nilai status / Arah / Label | Terhubung ke |
| ------- | -------------- | -------- | ------ | --------------------------- | ------------ |
| `V0`    | `lampu_ryg`    | Status   | Status | `red`, `yellow`, `green`    | Modul RYG (25/26/27) |
| `V1`    | `palang_pintu` | Aktuator | Saklar | Terbuka / Tertutup          | Servo palang (13) |
| `V2`    | `tepuk_tangan` | Event    | Tombol | Arah: **Masuk saja** (`in`) | KY-037 (34)  |

Catatan: `V0` berganti otomatis merah 15 detik → kuning 5 detik → hijau 15 detik.
Palang mengikuti fase lampu: hijau membuka, merah/kuning menutup. Tepukan tangan
memaksa lampu langsung merah dan menutup palang. `V0` dan `V1` dapat dioverride
dari dashboard (command `status.set` dan `relay.set`/`door.set`); override berlaku
60 detik lalu otomasi mengambil alih. `V2` hanya menampilkan kejadian tepukan
(dashboard tidak mengirim perintah ke channel ini).

Uji Zona Jalan: lampu RYG bergantian dan palang naik saat hijau; tepuk tangan
memaksa lampu merah dan palang turun; tombol Merah/Kuning/Hijau di kartu `V0`
serta tombol `V1` di dashboard mengoverride lampu/palang; tombol `V2` mencatat
kejadian.

---

## 4. Zona Umum — ESP32-DevKit V1

Dipasang di board ESP32-DevKit V1 yang sama dengan Zona Jalan.

### 4.1 Daftar pin

| Komponen | Pin komponen yang dipakai           | GPIO ESP32 | Channel    |
| -------- | ------------------------------------ | ---------- | ---------- |
| SW-420   | `VCC`→3V3, `GND`→GND, `DO`           | 35         | `V3`, `V4` |

### 4.2 Langkah pemasangan

1. **SW-420 → GPIO 35**
   - `VCC` → akar 3V3, `GND` → akar GND, `DO` → GPIO 35.
   - GPIO 35 adalah pin input-only.
   - Bawaan firmware membaca `DO = HIGH` saat bergetar (`VIBRATION_ACTIVE_LOW =
     false`); bila modul memberi LOW saat bergetar, ubah konstanta itu di **Bagian 1
     — PENGATURAN** `firmware/esp32-devkitv1/esp32-devkitv1.ino`.
   - Potensiometer mengatur sensitivitas getaran.
2. Cek ulang jalur, nyalakan board.

### 4.3 Channel `Vn` Zona Umum

| Channel | Key internal    | Jenis  | Widget | Nilai status / Arah / Label | Terhubung ke |
| ------- | --------------- | ------ | ------ | --------------------------- | ------------ |
| `V3`    | `getaran_gempa` | Event  | Tombol | Arah: **Masuk saja** (`in`) | SW-420 (35)  |
| `V4`    | `status_gempa`  | Status | Status | `aman`, `getar`             | SW-420 (35)  |

Uji Zona Umum: goyangkan modul SW-420 → `V3` mencatat kejadian `getar`, `V4` menjadi
`getar`, lalu kembali `aman` setelah 10 detik tenang. Tombol **Sedang Aman**/**Terjadi
Gempa** pada kartu `V4` memaksa status gempa selama 60 detik. Status `getar` dari
`V4` juga diteruskan API sebagai flag `gempa: true` ke `dev_rumah` (ESP32-S3),
sehingga alarm, LED merah, dan seluruh lampu putih rumah ikut bereaksi.

---

## 5. Urutan Pengerjaan dan Daftar Periksa

Selesaikan satu board sampai datanya tampil sebelum pindah board.

1. **ESP32-DevKit V1** (paling sedikit komponen): pasang Zona Jalan (§3) → flash →
   buat `V0`–`V2` → uji; lanjut Zona Umum (§4) → buat `V3`–`V4` → uji.
2. **ESP32-S3**: pasang Zona Rumah (§1) → flash → buat `V0`–`V14` → uji; lanjut
   Zona Belakang (§2) → buat `V15`–`V19` → uji.

Daftar periksa:

- [ ] Semua modul 4 pin dikenali dari label silkscreen, bukan urutan posisi.
- [ ] Sensor logika (DHT22, KY-026, KY-037, SW-420, FC-28) mendapat **3,3 V**.
- [ ] HC-SR04 mendapat 5 V dan `ECHO` melewati pembagi 1 kΩ/2 kΩ.
- [ ] Pin `AO`/`DO` yang tidak dipakai dibiarkan kosong.
- [ ] Servo dan pompa memakai catu 5 V eksternal; GND bertemu di satu titik; pin 5V
      ESP32 tidak dijumper ke catu eksternal.
- [ ] Setiap LED memakai resistor 220 Ω; buzzer dan motor memakai modul/driver.
      Pengecualian: modul lampu lalu lintas 5 V 8 mm sudah memuat resistor sendiri.
- [ ] `config.h` memakai Device ID hasil pendaftaran (bukan `dev_rumah`) dan tidak
      di-commit.
- [ ] Semua channel `Vn` zona sudah dibuat dengan jenis, widget, arah event, dan
      `enum_values` yang persis; perangkat **Online** di dashboard.
- [ ] Bila komponen terbalik logikanya, yang diubah konstanta di Bagian 1, bukan
      kabel atau nama channel.

---

## 6. Kalau Data Tidak Muncul

| Gejala | Periksa |
| ------ | ------- |
| Perangkat tetap **Offline** | Serial Monitor 115200: ada `[wifi]` tersambung? `[http] gagal, kode ...`? Cocokkan `SENTRA_HOST`/port, `DEVICE_ID`, `ID_DASHBOARD`, `DASHBOARD_SECRET_KEY` dengan panel kredensial. Untuk HTTPS, pastikan `SENTRA_PORT 443`, `SENTRA_USE_TLS 1`, `SENTRA_ROOT_CA` cocok dengan penerbit sertifikat server, dan NTP sudah tersinkron. |
| Ingin memastikan data terkirim | Semua log berformat `[konteks] pesan`; cari `[http] terkirim seq ...` (daftar konteks lengkap di `firmware/README.md` §4.3). |
| Gagal TLS (`setCACert`/sertifikat tidak valid) | `SENTRA_ROOT_CA` harus berisi root CA penerbit (bukan sertifikat leaf). Cek jam perangkat lewat log `[waktu]`; bila jam belum sinkron, firmware menahan pengiriman sampai NTP berhasil. |
| Online, tetapi widget kosong | Nama channel harus persis `V0`…`Vn` (huruf `V` besar); jenis channel harus cocok dengan isi firmware; nilai status harus ada di `enum_values`. Channel yang belum terdaftar diabaikan server dan dilaporkan di `unknown_channels`; channel terdaftar dengan nilai tidak sah dilaporkan di `invalid_channels`. Kedua field hanya muncul bila daftarnya tidak kosong. |
| Nilai status tidak berubah | Pastikan daftar `Nilai status` di form persis (peka huruf besar/kecil), mis. `aman, bahaya` atau `red, yellow, green`. |
| Label status tidak sesuai keinginan | Ubah channel di **Pengaturan → Perangkat → Kelola** lalu isi **Label** untuk tiap nilai status (mis. `yellow` → `Kuning`). Nilai yang dikirim perangkat tetap nilai mentah `enum_values`. |
| Sensor angka tidak terisi | Cek wiring `DATA`/`AO`/`TRIG`/`ECHO`, rel 3V3/5V, dan pembagi HC-SR04. DHT22 dibaca tiap 2 detik; tunggu ≥ 2 siklus kirim. |
| Aktuator tidak bergerak | Cek kabel `SIG`, catu 5 V eksternal, GND bersama, dan level aktif (`*_ACTIVE_LEVEL`). Lihat status perintah di halaman perangkat. |
| Nilai terbalik (nyala saat harus mati) | Ubah konstanta `*_ACTIVE_LEVEL` atau `*_ACTIVE_LOW` di Bagian 1 sketch, lalu upload ulang. |
| ESP32 reset saat servo bergerak | Servo menarik arus dari pin 5V ESP32 atau GND kurang baik. Pindahkan servo ke catu 5 V eksternal, perbesar kabel GND, tambahkan kapasitor 470–1000 µF. |
