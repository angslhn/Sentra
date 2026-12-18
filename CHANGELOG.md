# Changelog

Semua perubahan penting pada proyek ini dicatat di berkas ini. Format mengikuti
[Keep a Changelog](https://keepachangelog.com/id/1.1.0/), dan versi mengikuti
[Semantic Versioning](https://semver.org/lang/id/).

## [Belum Dirilis]

### Ditambahkan

- Hapus riwayat percakapan asisten: tombol tempat sampah pada tiap item riwayat
  menghapus satu percakapan, dan tombol **Hapus semua** menghapus seluruh
  riwayat. Keduanya meminta konfirmasi lewat dialog sebelum memanggil endpoint
  hapus; percakapan aktif yang dihapus langsung direset ke percakapan baru.
- Widget **Asisten Suara** global di kanan bawah `AppLayout`: input suara
  lewat Web Speech API dengan cadangan input teks, riwayat percakapan di dalam
  panel, dan kartu konfirmasi aksi. Setiap aksi aktuator hasil balasan AI
  menampilkan perangkat, channel, dan nilai, lalu baru dikirim sebagai command
  setelah pengguna menekan **Konfirmasi & Kirim** (atau dibatalkan lewat
  **Batal**). Bila tidak ada aksi yang cocok, balasan hanya berisi teks tanpa
  kartu aksi. Widget juga menampilkan status aksi (menunggu, terkirim, batal,
  gagal) beserta pesan error API yang aman.
- Respons `POST /api/telemetry` membawa flag `gempa` (boolean) dari API. Saat
  `gempa` bernilai `true`, firmware `dev_rumah` (ESP32-S3) menyalakan buzzer dan
  LED alarm merah berkedip seperti alarm kebakaran serta memaksa keenam lampu
  putih (`V9`-`V14`) menyala agar jalur keluar tetap terang. Kebakaran tetap
  menjadi prioritas dan memadamkan seluruh lampu putih; saat `gempa` kembali
  `false`, alarm dan lampu kembali mengikuti jadwal/override. Firmware
  `dev_jalan` tidak berubah.
- Tombol override pada setiap kartu channel berjenis **status**. Dashboard
  mengirim command `status.set` dengan nilai enum mentah (`red`, `aman`,
  `memberi`, dan seterusnya), tetapi tombol menampilkan label Indonesia
  (`Merah`, `Aman`, `Sedang Memberi Pakan`, dan seterusnya). API memvalidasi
  bahwa channel bertipe `status` dan `value` termasuk `enum_values` channel
  tersebut. Firmware `dev_rumah` menerima `status.set` untuk `V5` (`status_api`)
  dan `V16` (`status_pakan`) dengan override 1 jam; `dev_jalan` menerima untuk
  `V0` (`lampu_ryg`) dan `V4` (`status_gempa`) dengan override 60 detik.
  `alarm.reset` membersihkan override status.
- Label tampilan nilai channel status dapat dikustomisasi per channel lewat
  form **Pengaturan → Perangkat → Kelola** (`enum_labels`, mis. `yellow` →
  `Kuning`). API menyimpan pemetaan ke database dan memvalidasi key terhadap
  `enum_values`; dashboard memakai label kustom lebih dulu, lalu label bawaan,
  lalu nilai mentah. Payload perangkat tetap memakai nilai enum mentah.
- Firmware perangkat sebagai **dua sketch terpisah**: `firmware/esp32-s3/esp32-s3.ino`
  untuk `dev_rumah` (sektor Rumah + Belakang) dan
  `firmware/esp32-devkitv1/esp32-devkitv1.ino` untuk `dev_jalan` (sektor Jalan +
  Umum).
- Alur telemetri perangkat: sampling 1 detik (2 detik untuk DHT22 dan FC-28),
  agregasi `v`/`avg`/`min`/`max`/`n`, lalu satu `POST /api/telemetry` tiap 10 detik
  beserta pengiriman segera untuk kejadian kritis (api dan getaran).
- Tombol **Reset alarm** di halaman kontrol perangkat yang mengirim command
  `alarm.reset` setelah konfirmasi. Kedua firmware menerima perintah ini lewat
  respons telemetri berikutnya, dan desired state seluruh aktuator dibersihkan di
  API agar saklar tidak menampilkan status menunggu yang basi.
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
- `firmware/*/config.h.example` sebagai contoh konfigurasi lokal tiap board.
- Verifikasi sertifikat TLS pada kedua firmware: `SENTRA_ROOT_CA` ditanam di
  `config.h`, `SENTRA_TLS_INSECURE 0` mengaktifkan verifikasi, dan firmware
  menyinkronkan NTP lebih dulu karena sertifikat membutuhkan jam yang benar.
  `config.h.example` kini memuat contoh Amazon Root CA 1 untuk server InstaBox.
- `ARCHITECTURE.md`: dokumen arsitektur perangkat keras (pembagian sektor, peta pin,
  peta channel, kontrak telemetri dan perintah, logika otomasi, serta keputusan yang
  masih terbuka).

### Diubah

- Widget asisten di kanan bawah kini berlabel **Asisten** (sebelumnya **Asisten
  Suara**), dengan sapaan pembuka baku untuk pesan seperti "Hai"/"Halo" dan
  jawaban langsung ke inti untuk pertanyaan perangkat.
- Sidebar dashboard tidak lagi menampilkan ID dashboard (`dash_...`) di bawah
  nama pengguna; chip pengguna kini hanya menampilkan avatar dan username.
  ID dashboard tetap tersedia di halaman Pengaturan akun dan panel kredensial
  perangkat.
- Padding bawah area konten ditambah agar tombol mengambang asisten suara
  tidak menutupi elemen terakhir halaman di desktop maupun layar kecil.
- Firmware `dev_rumah` disesuaikan dengan penamaan channel lampu putih terbaru:
  `V9` (`lampu_dapur`) dicatat sebagai lampu dapur dan `V12`
  (`lampu_kamar_mandi`) sebagai lampu kamar mandi pada Serial Monitor. Jadwal
  otomatis lampu kandang `V19` diubah menjadi menyala pukul **17.00–06.00**
  (sebelumnya 18.00–06.00) agar menyala lebih awal saat sore. Dokumentasi
  `firmware/README.md`, `ARCHITECTURE.md`, dan `GUIDE.md` ikut diperbarui.
- Sensor tepuk KY-037 pada `dev_jalan` kini dibaca lewat interrupt perubahan
  level DO (`attachInterrupt` mode `CHANGE`) di GPIO34, bukan polling 1 detik.
  Pulsa tepukan yang singkat tidak lagi terlewat dan polaritas modul (aktif-HIGH
  maupun aktif-LOW) tidak berpengaruh; konstanta `CLAP_ACTIVE_LOW` dihapus.
- Logika Zona Jalan `dev_jalan` diubah: palang mengikuti fase lampu (hijau
  membuka, merah/kuning menutup) dan tepukan KY-037 memaksa lampu langsung ke fase
  merah lalu menutup palang, bukan lagi membuka palang. Timer tutup otomatis 10
  detik dihapus. Override manual palang (`V1`) dan fase lampu (`V0` lewat command
  `status.set`) masing-masing berlaku 60 detik; setelah itu otomasi mengambil alih
  lagi. Perintah manual tetap bisa membuka palang walaupun lampu sedang merah.
- Arah dan durasi servo dispenser pakan `dev_rumah` disesuaikan dengan hasil uji
  fisik: `FEED_REST_DEG` menjadi 90 dan `FEED_PUSH_DEG` menjadi 0 (sebelumnya
  sebaliknya) karena arah putar servo terpasang terbalik, sedangkan
  `FEED_PUSH_MS` dan `FEED_RETURN_MS` dinaikkan dari 700 ms menjadi 1500 ms agar
  pakan sempat jatuh sebelum lengan kembali.
- Kartu **Perintah terakhir** di halaman detail perangkat tidak lagi memakai tabel
  empat kolom (lebar minimum 640 px) yang memaksa scroll horizontal di kolom
  kanan. Daftar kini berupa kartu bertumpuk berisi tipe, status, waktu relatif,
  dan parameter (maksimal dua baris), dengan tinggi maksimum 320 px dan scroll
  vertikal agar halaman tidak memanjang saat perintah menumpuk.
- Posisi servo pintu depan `dev_rumah` disesuaikan dengan hasil uji fisik:
  `DOOR_CLOSED_DEG` menjadi 90 dan `DOOR_OPEN_DEG` menjadi 0 (sebelumnya
  sebaliknya), karena arah putar servo terpasang terbalik.
- LED alarm merah pada `dev_rumah` (GPIO 11) diuji kedip tiga kali saat boot
  agar wiring mudah diperiksa lewat Serial Monitor, dan log
  `[LED-ALARM] pola kedip aktif (300 ms)` ditambahkan saat alarm api aktif.
  Logika kedip (`ALARM_BLINK_MS = 300`) sendiri sudah ada sejak awal.
- Log Serial Monitor kedua sketch disusun ulang dengan konteks nama modul untuk
  debugging lapangan: `[DHT22]` (suhu dan kelembapan tiap 2 detik), `[HC-SR04]`
  (jarak dan halangan), `[FC-28]` (kelembapan tanah dan ADC), `[KY-026]` (api),
  `[KY-037]` (tepukan), `[SW-420]` (getaran), `[SG-90R]` (gerak servo pintu,
  garasi, palang, dispenser pakan), `[LED-WHITE]` (lampu putih per nama ruang),
  `[LED-ALARM]`, `[LED-RYG]`, `[HW-508]` (buzzer), `[kipas]`, `[pakan]`, dan
  `[pompa]`. Perubahan hanya pada `LOGF` (Serial Monitor), tidak mengubah
  payload telemetri maupun perilaku otomasi. `firmware/README.md` §4.3
  disesuaikan dengan contoh dan tabel konteks baru.
- Skrip `firmware/flash.bat` ditambahkan untuk compile dan upload di Windows
  tanpa terkena error path berspasi (`C:\Users\Aang Solihin`): direktori data
  Arduino dipetakan sementara ke drive bebas spasi lalu dilepas lagi. Mendukung
  `flash.bat s3 [COMx]`, `flash.bat devkit [COMx]`, dan `flash.bat edit s3`
  untuk membuka `config.h`.
- Alarm api pada `dev_rumah` (`ESP32-S3`) tidak lagi terpicu palsu saat sensor
  KY-026 belum tercolok: `FLAME_ACTIVE_LOW` diubah menjadi `false` (aktif-HIGH)
  dan pin GPIO 7 memakai `INPUT_PULLUP`, sehingga kondisi idle terbaca `aman`.
  Dokumentasi `GUIDE.md`, `ARCHITECTURE.md`, dan `firmware/README.md` ikut
  disesuaikan.
- Log Serial Monitor dilengkapi di kedua sketch dengan format seragam
  `[konteks] pesan`: WiFi tersambung (dengan IP) dan terputus, NTP tersinkron,
  paket terkirim (`seq`, `window_ms`), fase lampu lalu lintas, serta setiap
  perubahan status aktuator (pintu, garasi manual, kipas, lampu putih, lampu
  kandang, pompa manual). `firmware/README.md` §4.3 memuat contoh alur log dan
  tabel daftar konteks; `ARCHITECTURE.md` §13 butir 8 mencatat kebijakan ini.
- Dokumentasi perangkat keras lampu lalu lintas dikoreksi: perangkatnya adalah
  **satu modul 5 V 8 mm** berisi tiga LED (merah, kuning, hijau) dengan 4 pin
  `R`/`Y`/`G`/`GND` (common-cathode, tanpa pin VCC), bukan tiga LED terpisah.
  Resistor 220 Ω per LED tidak lagi dicantumkan karena modul sudah memuat
  resistor internal, dan tabel §16 `ARCHITECTURE.md` yang rusak diperbaiki.
- `GUIDE.md` §0.2 diperluas menjadi tabel arti label pin (daya, sinyal, terminal
  beban relay) lengkap dengan daftar label yang mudah tertukar (`G` Ground vs
  Green, `D0` digital output vs GPIO0, `NC` modul vs relay, `VIN` vs `IN`), dan
  ditambah §0.3 berisi pinout tiap modul yang dipakai beserta polaritas
  keluarannya. Subbagian setelahnya bergeser menjadi §0.4 dan §0.5.
- Firmware `dev_jalan` (DevKit V1) mengirim telemetri segera setelah tiap
  pergantian fase lampu lalu lintas. Sebelumnya fase kuning (5 detik) bisa
  terlewat karena jeda kirim rutin 10 detik, sehingga dashboard hanya melihat
  `red` lalu `green`. Konstanta `OVERRIDE_HOLD_MS` yang tidak terpakai di sketch
  DevKit juga dihapus. `ARCHITECTURE.md` §8.1 dan §17 ikut menyebut pemicu kirim
  segera untuk pergantian fase RYG.
- Pembagian perangkat menjadi **dua** board agar sesuai dengan perangkat yang
  tersedia: ESP32-S3 memegang Rumah + Belakang, ESP32-DevKit V1 memegang Jalan +
  Umum. Sebelumnya dokumen merencanakan empat perangkat.
- Peta channel mengikuti penggabungan tersebut: channel Sektor Belakang menjadi
  `V15`–`V19` pada `dev_rumah`, dan channel Sektor Umum menjadi `V3`–`V4` pada
  `dev_jalan`.
- Penggerak servo memakai LEDC bawaan ESP32 core, bukan library `ESP32Servo`, karena
  versi 3.2.1 library tersebut gagal dikompilasi pada ESP32 core 4.0.0
  (`driver/mcpwm.h` sudah dipindahkan).
- `.gitignore` mengecualikan `firmware/**/config.h` agar kredensial perangkat tidak
  ikut ter-commit.

- Firmware dipecah dari satu berkas `firmware/main/main.ino` menjadi satu sketch per
  board. Arduino IDE dan `arduino-cli` mewajibkan nama berkas `.ino` sama dengan
  nama foldernya, sehingga berkasnya menjadi `esp32-s3.ino` dan
  `esp32-devkitv1.ino`. Pemilihan peran lewat `DEVICE_ROLE` dihapus karena board
  sudah ditentukan oleh folder.

- Seluruh konstanta yang wajar diubah (derajat servo, ambang suhu, level HIGH/LOW
  keluaran dan sensor, durasi lampu lalu lintas, jeda palang, ambang getaran)
  dikumpulkan di blok **Bagian 1 — PENGATURAN** pada tiap sketch, terpisah dari peta
  pin dan logika. Level aktif keluaran kini diatur per aktuator, menggantikan
  `OUTPUT_ACTIVE_LOW` yang berlaku untuk semua pin sekaligus.

- Komentar dan dokumentasi di dalam sketch ditulis dalam Bahasa Indonesia, sedangkan
  nama variabel, fungsi, dan konstanta tetap Bahasa Inggris.
- Lampu kamar (`V11`) pada `dev_rumah` dipindah dari GPIO 38 ke GPIO 47. GPIO 38
  dan 48 terhubung ke LED RGB onboard tergantung revisi board ESP32-S3-DevKitC-1
  (v1.1 = 38, v1.0 = 48), sehingga keduanya dihindari. GPIO 39–42 tetap dipakai
  sebagai GPIO biasa dengan catatan pin JTAG.
- Seluruh kotak pilihan native `<select>` di dashboard diganti komponen
  `Select` berbasis `@headlessui/react` `Listbox` dengan gaya kolom form Sentra.
  Daftar opsi kini dapat dinavigasi dengan keyboard dan tidak terpotong kontainer,
  serta lebarnya mengikuti tombol pemicu di mobile maupun desktop.
- Scrollbar bawaan browser diganti scrollbar ramping bertema gelap yang serasi
  dengan aksen Sentra, berlaku untuk halaman utama, panel modal, tabel, tab
  pengaturan, dan daftar opsi `Select` di Chromium/WebKit maupun Firefox.
- Label dan placeholder input halaman masuk dan daftar diperhalus: "Username"
  menjadi "Nama Pengguna" dengan contoh `Mis. admin123`, sedangkan placeholder
  kata sandi kini menjelaskan tindakan yang diminta.
- Kepala navigasi mobile ditata ulang menjadi dua baris: merek dan tombol
  "Keluar" sejajar di atas, lalu "Dashboard" dan "Pengaturan" sebagai tab
  selebar penuh di bawahnya, sehingga tombol keluar tidak lagi terlipat
  sendirian ke baris baru pada layar 390 px.
- Judul channel pada kartu kontrol dan pilihan channel di panel riwayat kini
  menampilkan nama yang mudah dibaca, misalnya `V0 - Suhu Ruangan`,
  `V1 - Kelembapan Ruangan`, dan `V0 - Lampu Lalu Lintas`, menggantikan key
  internal snake_case. Pemetaan berasal dari key channel sehingga tetap
  berlaku untuk channel buatan pengguna.
- Nilai status channel diterjemahkan menjadi label yang lebih jelas:
  `lampu_ryg` menampilkan `Merah`, `Kuning`, dan `Hijau`; `status_gempa`
  menampilkan `Sedang Aman` dan `Terjadi Gempa`; `status_pakan` menampilkan
  `Siap`, `Sedang Memberi Pakan`, `Pakan Selesai`, dan `Gagal`.
- Saklar aktuator di kartu channel kini berupa toggle geser kiri/kanan yang
  ringkas dengan label status di sampingnya, bukan tombol selebar kartu.
  Tombol aksi pada kartu channel selalu menempel di bagian bawah kartu sehingga
  sejajar antar-kartu dalam satu baris.
- Judul panel "Command terakhir" diganti menjadi "Perintah terakhir" beserta
  teks terkait di dashboard, dan format tanggal-jam kini `15-Desember-2026 21:41`.
- Tabel "Perintah terakhir" dibuat lebih lebar dengan lebar minimum tetap dan
  sel satu baris, sehingga kolom tidak terhimpit dan dapat digeser horizontal di
  dalam panel.
- Pemisah informasi perangkat pada kepala halaman kontrol diganti dari `·`
  menjadi `-`, mis. `Rumah - terakhir terlihat ... - paket #...`.
- Channel `jarak_mobil` (Jarak Mobil) tidak ditampilkan lagi di pilihan channel
  **Riwayat telemetri** karena nilainya hanya dipakai untuk otomasi gerbang.

### Diperbaiki

- Login dashboard gagal dengan pesan "Endpoint tidak ditemukan" ketika
  `VITE_API_URL` diisi origin tanpa akhiran `/api`. `src/config/env.ts` kini
  menormalkan nilai tersebut (origin saja otomatis ditambah `/api`), dan
  `.env.example` serta `README.md` menjelaskan syaratnya.
- Format payload channel `kind: event` pada dokumen arsitektur memakai bentuk
  `{"event":"<teks>"}` sesuai validasi server, bukan `{"v": ...}`.
- Label waktu di bawah grafik riwayat telemetri tidak lagi menumpuk dengan kartu
  ringkasan Terakhir dan Rata-rata; tinggi wadah grafik kini mengikuti tinggi SVG
  ditambah sumbu waktu, dan label sumbu dapat membungkus baris dengan rapi.
