# Changelog

Semua perubahan penting pada proyek ini dicatat di berkas ini. Format mengikuti
[Keep a Changelog](https://keepachangelog.com/id/1.1.0/), dan versi mengikuti
[Semantic Versioning](https://semver.org/lang/id/).

## [Belum Dirilis]

### Ditambahkan

- Firmware perangkat `firmware/main/main.ino` untuk dua board: ESP32-S3
  (`dev_rumah`, sektor Rumah + Belakang) dan ESP32-DevKit V1 (`dev_jalan`, sektor
  Jalan + Umum). Peran dipilih lewat `DEVICE_ROLE` di `config.h`, sehingga satu
  berkas dipakai untuk kedua perangkat.
- Alur telemetri perangkat: sampling 1 detik (2 detik untuk DHT22 dan FC-28),
  agregasi `v`/`avg`/`min`/`max`/`n`, lalu satu `POST /api/telemetry` tiap 10 detik
  beserta pengiriman segera untuk kejadian kritis (api dan getaran).
- Penanganan perintah dari respons telemetri (`relay.set`, `door.set`,
  `button.press`, `alarm.reset`, `schedule.set`) lengkap dengan antrean `acks`.
- Otomasi lokal: alarm api dengan interlock lampu, kipas berbasis suhu dengan
  histeresis, garasi otomatis dengan pengaman jarak, jadwal lampu, pakan terjadiwal
  dengan pencegah pakan ganda, penyiraman berbasis kelembapan tanah dengan batas
  durasi dan jeda, lampu kandang, lampu lalu lintas, palang pintu dengan sensor
  tepuk, serta deteksi getaran.
- Penyimpanan `seq` ke NVS tiap 30 paket ditambah lonjakan 40 saat boot agar nomor
  paket tidak dipakai ulang setelah reboot.
- `firmware/README.md`: tabel wiring kedua board, daftar channel yang harus dibuat
  di menu Pengaturan, langkah flash, nilai ambang bawaan, dan batasan yang diketahui.
- `firmware/main/config.h.example` sebagai contoh konfigurasi lokal.
- `ARCHITECTURE.md`: dokumen arsitektur perangkat keras (pembagian sektor, peta pin,
  peta channel, kontrak telemetri dan perintah, logika otomasi, serta keputusan yang
  masih terbuka).

### Diubah

- Pembagian perangkat menjadi **dua** board agar sesuai dengan perangkat yang
  tersedia: ESP32-S3 memegang Rumah + Belakang, ESP32-DevKit V1 memegang Jalan +
  Umum. Sebelumnya dokumen merencanakan empat perangkat.
- Peta channel mengikuti penggabungan tersebut: channel Sektor Belakang menjadi
  `V15`–`V19` pada `dev_rumah`, dan channel Sektor Umum menjadi `V3`–`V4` pada
  `dev_jalan`.
- Penggerak servo memakai LEDC bawaan ESP32 core, bukan library `ESP32Servo`, karena
  versi 3.2.1 library tersebut gagal dikompilasi pada ESP32 core 4.0.0
  (`driver/mcpwm.h` sudah dipindahkan).
- `.gitignore` mengecualikan `firmware/main/config.h` agar kredensial perangkat tidak
  ikut ter-commit.

### Diperbaiki

- Format payload channel `kind: event` pada dokumen arsitektur memakai bentuk
  `{"event":"<teks>"}` sesuai validasi server, bukan `{"v": ...}`.
