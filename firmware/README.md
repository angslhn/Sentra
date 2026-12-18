# Firmware Sentra

Firmware untuk **dua perangkat** Sentra. Setiap board punya sketch sendiri agar
pin, konstanta, dan alur tiap sektor bisa diubah tanpa saling mengganggu.

| Board            | Sketch                                       | `device_id` | Sektor           |
| ---------------- | -------------------------------------------- | ----------- | ---------------- |
| ESP32-S3         | `esp32-s3/esp32-s3.ino`                      | `dev_rumah` | Rumah + Belakang |
| ESP32-DevKit V1  | `esp32-devkitv1/esp32-devkitv1.ino`          | `dev_jalan` | Jalan + Umum     |

Isi folder:

| Berkas                                | Fungsi                                                     |
| ------------------------------------- | ---------------------------------------------------------- |
| `esp32-s3/esp32-s3.ino`               | Seluruh firmware `dev_rumah`: koneksi, sampling, otomasi, perintah |
| `esp32-s3/config.h.example`           | Contoh konfigurasi `dev_rumah`; **disalin** menjadi `config.h` |
| `esp32-devkitv1/esp32-devkitv1.ino`   | Seluruh firmware `dev_jalan`: koneksi, sampling, otomasi, perintah |
| `esp32-devkitv1/config.h.example`     | Contoh konfigurasi `dev_jalan`; **disalin** menjadi `config.h` |
| `*/config.h`                          | Konfigurasi lokal (WiFi, kredensial). Tidak di-commit      |

> **Penting:** Arduino IDE dan `arduino-cli` mewajibkan nama berkas `.ino`
> **sama** dengan nama foldernya. Karena itu berkasnya bernama `esp32-s3.ino`
> dan `esp32-devkitv1.ino`, bukan `main.ino`. Jangan mengganti nama salah
> satunya tanpa mengganti nama foldernya juga.

---

## 1. Cara Kerja Singkat

1. Sensor dibaca tiap **1 detik**; DHT22 dan FC-28 dibaca tiap **2 detik** karena
   butuh waktu konversi.
2. Nilai jendela diringkas menjadi `v`, `avg`, `min`, `max`, `n`.
3. Setiap **10 detik** firmware mengirim **satu** `POST /api/telemetry` berisi semua
   channel perangkat itu.
4. Kejadian kritis (api, tepukan, getaran) dikirim **segera** tanpa menunggu 10 detik.
   Pergantian fase lampu lalu lintas juga dikirim segera karena fase kuning hanya
   5 detik.
5. Respons POST berisi `commands` dan flag `gempa` (boolean) dari API; firmware
   mengeksekusi perintah lalu mengirim `acks` pada paket berikutnya.
6. Pada `dev_rumah`, flag `gempa: true` menyalakan buzzer + LED alarm merah
   berkedip seperti alarm kebakaran sekaligus memaksa keenam lampu putih menyala.
   Bila sensor api juga aktif, kebakaran tetap menang dan lampu putih dipadamkan.
7. Semua otomasi berjalan di perangkat, jadi WiFi/server mati tidak mematikan
   otomasi.

Catatan: firmware **tidak** memakai ArduinoJson dan **tidak** memakai library
`ESP32Servo`. JSON disusun/dibaca manual, servo digerakkan lewat LEDC bawaan core
(alasan di §7).

### 1.1 Di mana nilai yang bisa diubah?

Setiap sketch dibagi menjadi beberapa bagian bernomor. Yang perlu dilihat saat
ingin mengubah perilaku:

| Bagian | Isi                                                                 |
| ------ | ------------------------------------------------------------------- |
| **1**  | `PENGATURAN` — semua konstanta yang wajar diubah (waktu, servo, level HIGH/LOW, ambang sensor, durasi) |
| **2**  | `PETA PIN` — nomor GPIO tiap komponen                                |
| 3–7    | Tipe data, utilitas, pengelola channel, pembaca JSON, koneksi        |
| 8–9    | Modul sektor (`begin`, `sample`, `automate`, `setActuator`)          |
| 10–12  | Eksekusi perintah, siklus pengiriman, `setup`/`loop`                 |

Cukup ubah nilai di **Bagian 1**, lalu upload ulang. Tidak ada perubahan yang
perlu dilakukan di server.

---

## 2. Wiring

Label pin tiap modul (DHT22, HC-SR04, KY-026, KY-037, SW-420, FC-28, HW-508,
relay, modul RYG) beserta polaritas keluarannya dirangkum di `GUIDE.md` §0.2
(arti label) dan §0.3 (pinout per modul).

### 2.1 ESP32-S3 (`dev_rumah`) — Rumah + Belakang

| Fungsi               | Komponen         | GPIO | Channel    |
| -------------------- | ---------------- | ---- | ---------- |
| Data suhu/kelembapan | DHT22 DATA       | 4    | `V0`, `V1` |
| Trig jarak           | HC-SR04 TRIG     | 5    | `V4`       |
| Echo jarak           | HC-SR04 ECHO     | 6    | `V4`       |
| Deteksi api          | KY-026 DO        | 7    | `V5`       |
| Pintu depan          | Servo SG90       | 8    | `V2`       |
| Gerbang garasi       | Servo SG90       | 9    | `V3`       |
| Buzzer alarm         | HW-508           | 10   | `V6`       |
| LED alarm merah      | LED + 220 Ω      | 11   | `V7`       |
| Kipas                | Dinamo + driver  | 12   | `V8`       |
| Lampu dapur          | LED + 220 Ω      | 13   | `V9`       |
| Lampu ruang tengah   | LED + 220 Ω      | 14   | `V10`      |
| Lampu kamar          | LED + 220 Ω      | 47   | `V11`      |
| Lampu kamar mandi    | LED + 220 Ω      | 39   | `V12`      |
| Lampu garasi         | LED + 220 Ω      | 40   | `V13`      |
| Lampu depan          | LED + 220 Ω      | 41   | `V14`      |
| Kelembapan tanah     | FC-28 AO         | 1    | `V17`      |
| Pompa air            | Relai + pompa 5V | 2    | `V18`      |
| Servo pakan          | Servo SG90       | 42   | `V15`      |
| Lampu kandang        | LED + 220 Ω      | 21   | `V19`      |

Disisakan untuk rencana fitur suara: **GPIO 15, 16, 17, 18**. GPIO 38 dan 48
dihindari karena terhubung ke LED RGB onboard (GPIO 38 pada board v1.1, GPIO 48
pada v1.0).

### 2.2 ESP32-DevKit V1 (`dev_jalan`) — Jalan + Umum

| Fungsi             | Komponen   | GPIO | Channel    |
| ------------------ | ---------- | ---- | ---------- |
| Servo palang       | Servo SG90 | 13   | `V1`       |
| Sensor tepuk       | KY-037 DO  | 34   | `V2`       |
| Modul RYG — `R`    | Modul 5 V 8 mm | 25 | `V0`   |
| Modul RYG — `Y`    | Modul 5 V 8 mm | 26 | `V0`   |
| Modul RYG — `G`    | Modul 5 V 8 mm | 27 | `V0`   |
| Getaran gempa      | SW-420 DO  | 35   | `V3`, `V4` |

### 2.3 Hal yang mudah salah

1. **Servo dan pompa memakai catu 5V terpisah**, GND disatukan dengan ESP32.
   Menarik arus servo dari pin board menyebabkan reset acak.
2. **HC-SR04 ECHO mengeluarkan 5V.** Pada ESP32-S3 tambahkan pembagi tegangan
   (mis. 1 kΩ + 2 kΩ) sebelum masuk GPIO 6.
3. **KY-026, KY-037, dan SW-420 punya dua jenis keluaran.** Firmware membaca
   keluaran digital (DO). KY-037 dipicu dari perubahan level DO (interrupt
   `CHANGE`), jadi tidak terpengaruh polaritas modul. Bawaan:
   `FLAME_ACTIVE_LOW = false` (aktif-HIGH, pin memakai `INPUT_PULLUP`) dan
   `VIBRATION_ACTIVE_LOW = false` (aktif-HIGH). Sesuaikan bila modul Bos
   kebalikannya.
4. **Lampu lalu lintas (RYG) adalah satu modul 5 V 8 mm** dengan 4 pin
   (`R`, `Y`, `G`, `GND`), bukan tiga LED terpisah dan tanpa pin VCC: `GND`
   modul ke GND board, `R`/`Y`/`G` ke GPIO 25/26/27. Resistor tambahan tidak
   diperlukan. Bila modul common-anode (punya VCC, aktif-LOW), ubah
   `RYG_*_ACTIVE_LEVEL` menjadi `LOW`.
5. **Relai aktif-LOW**: ubah konstanta `*_ACTIVE_LEVEL` yang bersangkutan di
   Bagian 1, mis. `PUMP_ACTIVE_LEVEL` menjadi `LOW`.
6. **GPIO 6–11 pada DevKit V1 tidak boleh dipakai** (flash internal). Firmware
   sudah menghindarinya.
7. **GPIO 38 dan 48 pada ESP32-S3 terhubung ke LED RGB onboard.** Lampu kamar
   dipindah ke GPIO 47 agar tidak mengganggu LED RGB. **GPIO 39–42 adalah pin
   JTAG**; aman sebagai GPIO selama JTAG eksternal tidak dipakai.

---

## 3. Channel yang harus dibuat di Pengaturan

Semua channel **ditambahkan manual** di menu Pengaturan sebelum perangkat mengirim
data. Nama channel harus persis `V0`, `V1`, dan seterusnya.

### 3.1 `dev_rumah`

| Channel | `key`                | `kind`   | `data_type` | `widget`   | Enum / catatan              |
| ------- | -------------------- | -------- | ----------- | ---------- | --------------------------- |
| `V0`    | `suhu_ruang`         | sensor   | number      | line_chart | °C                          |
| `V1`    | `kelembapan_ruang`   | sensor   | number      | line_chart | %                           |
| `V2`    | `pintu_depan`        | actuator | boolean     | switch     | —                           |
| `V3`    | `gerbang_garasi`     | actuator | boolean     | switch     | —                           |
| `V4`    | `jarak_mobil`        | sensor   | number      | line_chart | cm                          |
| `V5`    | `status_api`         | status   | string      | status     | `aman`, `bahaya`            |
| `V6`    | `buzzer_alarm`       | actuator | boolean     | switch     | —                           |
| `V7`    | `led_alarm`          | actuator | boolean     | switch     | —                           |
| `V8`    | `kipas_ruang`        | actuator | boolean     | switch     | —                           |
| `V9`    | `lampu_dapur`        | actuator | boolean     | switch     | —                           |
| `V10`   | `lampu_ruang_tengah` | actuator | boolean     | switch     | —                           |
| `V11`   | `lampu_kamar`        | actuator | boolean     | switch     | —                           |
| `V12`   | `lampu_kamar_mandi`  | actuator | boolean     | switch     | —                           |
| `V13`   | `lampu_garasi`       | actuator | boolean     | switch     | —                           |
| `V14`   | `lampu_depan`        | actuator | boolean     | switch     | —                           |
| `V15`   | `beri_pakan`         | event    | boolean     | button     | arah `out`                  |
| `V16`   | `status_pakan`       | status   | string      | status     | `siap`, `memberi`, `selesai`, `gagal` |
| `V17`   | `kelembapan_tanah`   | sensor   | number      | gauge      | %                           |
| `V18`   | `pompa_air`          | actuator | boolean     | switch     | —                           |
| `V19`   | `lampu_kandang`      | actuator | boolean     | switch     | —                           |

### 3.2 `dev_jalan`

| Channel | `key`           | `kind`   | `data_type` | `widget` | Enum / catatan      |
| ------- | --------------- | -------- | ----------- | -------- | ------------------- |
| `V0`    | `lampu_ryg`     | status   | string      | status   | `red`, `yellow`, `green` |
| `V1`    | `palang_pintu`  | actuator | boolean     | switch   | —                   |
| `V2`    | `tepuk_tangan`  | event    | boolean     | button   | arah `in`           |
| `V3`    | `getaran_gempa` | event    | boolean     | button   | arah `in`           |
| `V4`    | `status_gempa`  | status   | string      | status   | `aman`, `getar`     |

Nilai `status` harus **persis sama** dengan `enum_values` (peka huruf besar/kecil).
Channel yang dikirim tetapi belum terdaftar akan muncul sebagai `unknown_channels`
pada respons server dan tidak disimpan; channel terdaftar yang nilainya tidak sah
(termasuk status di luar enum) dilaporkan di `invalid_channels`. Kedua field hanya
ada di respons bila daftarnya tidak kosong.

---

## 4. Langkah Flash

### 4.0 Alternatif lewat `flash.bat` (Windows)

Bila Arduino IDE gagal dengan pesan `'C:\Users\...' is not recognized` (path
profil mengandung spasi), pakai skrip di folder `firmware/`:

```bat
firmware\flash.bat edit s3      rem buka config.h S3 di Notepad
firmware\flash.bat s3           rem compile saja
firmware\flash.bat s3 COM6      rem compile lalu upload ke COM6
firmware\flash.bat devkit COM6  rem compile lalu upload DevKit V1
```

Skrip memetakan direktori data Arduino ke drive `X:`/`Y:` sementara (bebas
spasi) lalu melepasnya setelah selesai. Pastikan Serial Monitor Arduino IDE
ditutup sebelum upload agar port tidak sibuk.

### 4.1 ESP32-S3 (`dev_rumah`)

1. Pastikan **Arduino IDE** terpasang dengan board manager ESP32 core
   (firmware diuji dengan core **4.0.0**) dan library **DHT_kxn 3.4.4**.
2. Salin `firmware/esp32-s3/config.h.example` menjadi
   `firmware/esp32-s3/config.h`.
3. Isi `config.h`: `WIFI_SSID`, `WIFI_PASSWORD`, `SENTRA_HOST`, `SENTRA_PORT`,
   `SENTRA_USE_TLS`, `SENTRA_TLS_INSECURE`, `DEVICE_ID`, `ID_DASHBOARD`,
   `DASHBOARD_SECRET_KEY`, serta `NTP_SERVER_1`/`NTP_SERVER_2`.
   Untuk server HTTPS, tambahkan juga `SENTRA_ROOT_CA` (root CA penerbit
   sertifikat; contoh Amazon Root CA 1 tersedia di `config.h.example`).
4. Buka `firmware/esp32-s3/esp32-s3.ino` di Arduino IDE.
5. Pilih board **ESP32S3 Dev Module** dan port yang benar.
6. Upload, lalu buka Serial Monitor **115200 baud** untuk melihat log.

### 4.2 ESP32-DevKit V1 (`dev_jalan`)

1. Salin `firmware/esp32-devkitv1/config.h.example` menjadi
   `firmware/esp32-devkitv1/config.h`.
2. Isi `config.h` dengan WiFi, alamat server, kredensial `dev_jalan`, dan
   `NTP_SERVER_1`/`NTP_SERVER_2`. Untuk server HTTPS, tambahkan `SENTRA_ROOT_CA`
   seperti pada board S3.
3. Buka `firmware/esp32-devkitv1/esp32-devkitv1.ino` di Arduino IDE.
4. Pilih board **ESP32 Dev Module** dan port yang benar.
5. Upload, lalu buka Serial Monitor **115200 baud**.

### 4.3 Setelah upload

Pastikan dashboard menerima data dalam ±10 detik setelah perangkat tersambung.
Semua log memakai format `[konteks] pesan`. Contoh alur log saat boot dan
pengiriman normal:

```text
=== Sentra — ESP32-DevKit V1 (dev_jalan) ===
[boot] sektor: Jalan + Umum
[boot] jumlah channel: 5
[boot] seq mulai dari 40
[tls] verifikasi sertifikat aktif
[wifi] menyambung ke <nama-wifi>
[wifi] tersambung, IP 192.168.1.50
[waktu] meminta sinkronisasi NTP
[waktu] NTP tersinkron (epoch 1766000000)
[http] terkirim seq 41, jendela 1000 ms
[LED-RYG] lampu merah menyala
[LED-RYG] lampu kuning menyala
[http] terkirim seq 42, jendela 5000 ms
[LED-RYG] lampu hijau menyala
[SG-90R] palang naik (lampu hijau)
[KY-037] tepukan terdeteksi, lampu dipaksa merah
[LED-RYG] lampu merah menyala
[SG-90R] palang turun (lampu merah)
[http] terkirim seq 43, jendela 5000 ms
[LED-RYG] lampu dipaksa hijau dari dashboard (60 detik)
[SG-90R] palang naik (lampu hijau)
[LED-RYG] override dashboard selesai, siklus otomatis lanjut
[SW-420] getaran terdeteksi
[SW-420] getaran mereda, kondisi aman
```

Contoh log sensor pada `dev_rumah` (ESP32-S3):

```text
[DHT22] suhu 20.5 C | kelembapan 87.0 %
[HC-SR04] jarak 45.3 cm
[KY-026] api terdeteksi
[KY-026] api tidak terdeteksi
[FC-28] kelembapan tanah 42.5 % (ADC 1800)
[SG-90R] pintu garasi terbuka (mobil terdeteksi 45.3 cm)
[HW-508] buzzer menyala
[LED-ALARM] LED alarm menyala
[LED-WHITE] lampu dapur menyala
[gempa] API: aktif, alarm + LED merah + semua lampu putih menyala
[gempa] API: aman, alarm dan lampu kembali normal
[SG-90R] dispenser pakan mendorong (0 derajat)
[pakan] mulai memberi pakan
[pakan] selesai memberi pakan
[SG-90R] dispenser pakan kembali ke posisi diam (90 derajat)
```

Konteks yang dipakai di kedua sketch:

| Konteks       | Isi log                                                                 |
| ------------- | ----------------------------------------------------------------------- |
| `[boot]`      | Identitas board, sektor, jumlah channel, `seq` awal                      |
| `[tls]`       | Mode verifikasi sertifikat (aktif atau dimatikan)                        |
| `[wifi]`      | Mulai menyambung, berhasil (dengan IP), terputus                         |
| `[waktu]`     | Meminta NTP, NTP tersinkron                                              |
| `[http]`      | Paket terkirim (`seq`, `window_ms`), jumlah perintah, gagal + kode       |
| `[cmd]`       | Perintah dari dashboard: channel, nilai, diterapkan atau ditolak         |
| `[DHT22]`     | `suhu <x> C \| kelembapan <y> %`, gagal baca, suhu tinggi, alarm suhu    |
| `[HC-SR04]`   | Jarak mobil (cm), tidak ada pantulan, halangan di bawah palang garasi    |
| `[FC-28]`     | Kelembapan tanah (%) beserta nilai ADC mentah                           |
| `[KY-026]`    | Api terdeteksi atau tidak terdeteksi                                    |
| `[KY-037]`    | Tepukan terdeteksi (memaksa lampu langsung merah)                        |
| `[SW-420]`    | Getaran terdeteksi, mereda, reset dari dashboard, status gempa dipaksa dari dashboard |
| `[SG-90R]`    | Gerak servo: pintu depan, garasi, palang, dispenser pakan                |
| `[LED-WHITE]` | Lampu putih (dapur, ruang tengah, kamar, kamar mandi, garasi, depan, kandang) |
| `[LED-ALARM]` | LED alarm menyala atau mati                                              |
| `[LED-RYG]`   | Lampu lalu lintas: merah, kuning, hijau menyala; override fase dari dashboard |
| `[HW-508]`    | Buzzer alarm menyala atau mati                                           |
| `[kipas]`     | Kipas menyala atau mati beserta pemicu (manual/otomatis, suhu)           |
| `[jadwal]`    | Jadwal lampu dari dashboard diterapkan                                   |
| `[pakan]`     | Mulai memberi pakan, selesai, jadwal dilewati                            |
| `[pompa]`     | Pompa menyala atau berhenti (dengan kelembapan tanah dan jeda)           |
| `[alarm]`     | Reset alarm dari dashboard                                               |
| `[gempa]`     | Flag `gempa` dari API berubah: respons alarm/lampu aktif atau kembali normal |

Catatan: `WIFI_PASSWORD`, `DASHBOARD_SECRET_KEY`, dan `ID_DASHBOARD` **tidak
pernah** dicetak ke Serial Monitor.

`config.h` tidak di-commit (lihat `.gitignore`). Bila `config.h` belum ada,
kompilasi sengaja dihentikan oleh `#error` dengan pesan yang jelas.

### 4.4 Mode HTTPS

Saat `SENTRA_USE_TLS 1` dan `SENTRA_TLS_INSECURE 0`, firmware memverifikasi
sertifikat server memakai `SENTRA_ROOT_CA` yang ditanam di `config.h`. Contoh:

```c
#define SENTRA_HOST "3000-xxxx.instabox.tech"
#define SENTRA_PORT 443
#define SENTRA_USE_TLS 1
#define SENTRA_TLS_INSECURE 0
```

- `SENTRA_ROOT_CA` wajib berisi **root CA penerbit** (bukan sertifikat leaf).
  Untuk `*.instabox.tech`, root-nya adalah Amazon Root CA 1 (contoh tersedia
  dalam keadaan komentar di `config.h.example`).
- Verifikasi sertifikat membutuhkan jam yang benar, sehingga firmware meminta
  sinkronisasi NTP (`NTP_SERVER_1`, `NTP_SERVER_2`) dan menahan pengiriman
  sampai waktu tersinkron. Log menampilkan `[waktu] meminta sinkronisasi NTP`
  dan `[tls] verifikasi sertifikat aktif`.
- Bila `SENTRA_TLS_INSECURE 0` tetapi `SENTRA_ROOT_CA` tidak didefinisikan,
  kompilasi dihentikan dengan `#error`.

Catatan verifikasi: kedua sketch **sudah dikompilasi** dengan `arduino-cli`
(`esp32:esp32:esp32s3` dan `esp32:esp32:esp32`, ESP32 core 4.0.0) tanpa error.
Yang belum dilakukan: pengujian pada board fisik, jadi wiring dan kalibrasi sensor
tetap harus diuji sendiri.

---

## 5. Nilai Ambang Bawaan

Nilai ini dipakai selama keputusan di `ARCHITECTURE.md` §16 belum diambil. Semua
berada di **Bagian 1 — PENGATURAN** pada sketch masing-masing dan bisa diubah
tanpa menyentuh server.

### 5.1 `dev_rumah` — ESP32-S3

| Bagian              | Nilai bawaan                                                        |
| ------------------- | ------------------------------------------------------------------- |
| Kipas               | nyala pada ≥ 32 °C, mati pada < 31 °C (histeresis); override manual 1 jam |
| Laporan suhu tinggi | 40 °C ≤ suhu < 50 °C (hanya log serial, tanpa mengubah `V5`/kipas)  |
| Alarm suhu          | ≥ 50 °C bunyikan buzzer + LED; padam ≤ 48 °C                        |
| Lampu putih         | padam 06.00–17.00, menyala di luar jendela itu; override dashboard 1 jam |
| Garasi              | buka otomatis < 100 cm, tutup 10 detik setelah terbuka; tahan tutup 3 detik bila < 20 cm; override manual 60 detik |
| Override manual     | 1 jam untuk lampu putih, kipas, lampu kandang, `V5`, dan `V16`; garasi 60 detik |
| Override status     | `status.set` pada `V5`/`V16` berlaku 1 jam, hanya mengubah nilai status, tidak mengubah buzzer/LED/lampu |
| Respons gempa       | Flag `gempa: true` dari API: buzzer + LED alarm merah berkedip, keenam lampu putih menyala; api tetap memadamkan lampu |
| Pakan               | 08.00, 13.00, 18.00 (toleransi 5 menit); dilewati bila sudah diberi dalam 60 menit |
| Servo pakan         | posisi diam 90°, dorong 0° selama 1500 ms, lalu kembali ke 90° selama 1500 ms |
| Penyiraman          | pompa nyala < 30%, mati ≥ 45% atau setelah 60 detik, jeda 10 menit; mode manual bertahan sampai diubah/reset, mematikan manual memasang jeda 10 menit |
| Lampu kandang       | menyala 17.00–06.00; override dashboard 1 jam                       |
| Kalibrasi FC-28     | ADC 3200 = kering, ADC 1200 = basah (sesuaikan dengan tanah asli)   |
| Servo pintu depan   | tertutup 90°, terbuka 0°                                             |
| Servo garasi        | tertutup 0°, terbuka 90°                                             |

### 5.2 `dev_jalan` — ESP32-DevKit V1

| Bagian         | Nilai bawaan                                                     |
| -------------- | ---------------------------------------------------------------- |
| Lalu lintas    | merah 15 detik, kuning 5 detik, hijau 15 detik; paket dikirim segera tiap ganti fase |
| Palang pintu   | tertutup 0°, terbuka 90°; naik saat lampu hijau, turun saat merah/kuning |
| Tepukan        | memaksa lampu langsung merah; debounce 1 detik, jeda minimum 10 detik antar paksa merah |
| Override dashboard | fase lampu (`status.set` V0), status gempa (`status.set` V4), atau palang (`relay.set`/`door.set` V1) berlaku 60 detik, lalu otomasi mengambil alih |
| Getaran        | laporan maksimum tiap 5 detik, kembali `aman` setelah 10 detik tenang; status `getar` diteruskan API sebagai `gempa: true` ke `dev_rumah` |

---

## 6. Batasan yang Perlu Diketahui

1. **Tidak ada buffer antrean.** Bila POST gagal, akumulator jendela tidak
   dikosongkan dan `seq` dikembalikan, sehingga data tetap terkirim utuh pada
   percobaan berikutnya. Namun rentang waktunya bisa melebihi 10 detik dan
   `window_ms` menyesuaikan.
2. **Ack bisa hilang.** Server menandai perintah `sent` saat diklaim. Bila respons
   HTTP hilang di jaringan, perintah itu tidak dikirim ulang sehingga tidak pernah
   dieksekusi. Perintah akan kedaluwarsa sendiri sesuai TTL.
3. **`seq` disimpan tiap 30 paket** ditambah lonjakan 40 saat boot. Tujuannya agar
   reboot tidak memakai nomor yang sudah pernah dipakai; data yang hilang saat listrik
   mati maksimal 30 paket.
4. **Jam.** Otomasi berbasis jadwal (`dev_rumah`) baru aktif setelah NTP tersinkron.
   Sebelum itu lampu dan pompa berada pada kondisi aman (mati). `dev_jalan` tidak
   memakai jam untuk otomasi, tetapi tetap menyinkronkan NTP untuk verifikasi TLS.
5. **Satu `DHT22` dibaca tiap 2 detik.** Membaca lebih cepat menghasilkan `NaN`
   dan channel suhu tidak dikirim pada jendela itu.
6. **Fitur suara/AI belum ada.** GPIO 15–18 disisakan, tetapi belum ada kode suara
   atau perintah suara di firmware.
7. **Penggunaan flash cukup tinggi.** Hasil kompilasi terakhir: `dev_rumah`
   1.120.402 byte (85% dari 1,3 MB) dan `dev_jalan` 1.116.031 byte (85%). Penyebab
   utamanya WiFi + TLS. Bila nanti menambah fitur (misalnya suara), pilih skema
   partisi **Huge APP (3MB No OTA)** di Arduino IDE agar tidak kehabisan ruang
   aplikasi.
8. **Perintah yang tidak relevan ditolak.** `dev_jalan` hanya menerima `relay.set`,
   `door.set` (khusus channel `V1`), `status.set` (khusus `V0` lampu dan `V4`
   status gempa), dan `alarm.reset`. `button.press` dan `schedule.set` tidak
   didukung karena tidak ada channel event arah `out` atau jadwal di board ini.
   `dev_rumah` menerima `status.set` khusus `V5` (`status_api`) dan `V16`
   (`status_pakan`).
9. **Respons gempa `dev_rumah` bergantung pada API.** Status `getar` dari
   `dev_jalan` diteruskan API sebagai flag `gempa: true` selama 30 detik sejak
   laporan terakhir. `dev_rumah` membaca flag itu saat POST telemetri, sehingga
   reaksi fisik dapat tertunda sampai sekitar 10 detik (satu jendela kirim).
   Bila laporan `getar` berhenti lebih dari 30 detik, API mengirim `gempa: false`
   dan alarm serta lampu kembali normal.

---

## 7. Mengapa Servo Tidak Memakai Library `ESP32Servo`

Library `ESP32Servo` 3.2.1 yang terpasang masih menyertakan `driver/mcpwm.h` untuk
target ESP32-S3. Header itu sudah dipindahkan pada ESP-IDF 5.x yang dipakai ESP32
core 4.0.0, sehingga kompilasi gagal dengan:

```text
ESP32PWM.h:52:10: fatal error: driver/mcpwm.h: No such file or directory
```

Firmware karena itu memakai penggerak servo kecil di atas LEDC 50 Hz 14 bit
(`ledcAttach` + `ledcWrite`) dengan pulsa 500–2400 mikrodetik. Tidak ada library
tambahan yang perlu dipasang, dan cara ini berjalan di kedua board.
