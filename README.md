# Sentra — Dashboard IoT

Antarmuka web untuk memantau telemetri dan mengendalikan perangkat IoT Sentra.
Aplikasi ini hanya untuk melihat dan mengendalikan; seluruh manajemen (zona,
perangkat, channel, akun) berada di menu **Pengaturan**.

Dokumen produk dan kontrak API ada di repositori backend
[`angslhn/Sentra-API`](https://github.com/angslhn/Sentra-API) (`PRD.md`,
`schema.sql`, `STRUCTURE.md`). Repositori ini adalah dashboard-nya:
[`angslhn/Sentra`](https://github.com/angslhn/Sentra).

Panduan wiring sensor (termasuk pola catu daya "akar") dan pendaftaran channel `Vn`
di dashboard ada di [`GUIDE.md`](GUIDE.md).

## Teknologi

- React 19 + TypeScript
- Vite 8 (build & dev server)
- React Router 7 (routing deklaratif)
- CSS murni dengan token tema di `src/styles/index.css`
- `fetch` bawaan browser (tanpa axios)

## Menjalankan

```bash
npm install
npm run dev
```

Dev server berjalan di `http://localhost:5173` dan mem-proxy `/api` ke
`http://localhost:3000` (backend). Pastikan backend sudah berjalan.

## Variabel Lingkungan

Salin `.env.example` menjadi `.env.local` lalu sesuaikan bila perlu.

| Variabel       | Wajib | Keterangan                                                                                                                          |
| -------------- | ----- | ----------------------------------------------------------------------------------------------------------------------------------- |
| `VITE_API_URL` | Tidak | URL absolut API, sertakan akhiran `/api` (mis. `https://api.contoh.id/api`). Kosongkan saat development agar memakai proxy Vite (`/api`). Bila hanya berisi origin, `/api` ditambahkan otomatis. |

## Perintah

| Perintah          | Kegunaan                            |
| ----------------- | ----------------------------------- |
| `npm run dev`     | Dev server dengan HMR               |
| `npm run build`   | Type-check lalu build ke `dist/`    |
| `npm run preview` | Menyajikan hasil build secara lokal |
| `npm run lint`    | Menjalankan oxlint                  |

## Struktur

```
src/
├── @types/            Tipe global TypeScript (kontrak API)
├── components/
│   ├── element/       Gabungan kecil beberapa ui (ikon)
│   ├── layout/        Kerangka halaman (AppLayout, AuthLayout)
│   ├── shared/        Komponen lintas fitur yang mengenal domain
│   └── ui/            Primitif tanpa konteks bisnis
├── config/            Konfigurasi runtime (env)
├── helpers/           Fungsi murni yang mengenal domain
├── hooks/             Custom React hooks
├── lib/               Klien HTTP dan penyimpanan token
├── pages/
│   ├── auth/          Masuk dan daftar
│   ├── dashboard/     Ringkasan perangkat
│   ├── device/        Kontrol dan pemantauan perangkat
│   └── settings/      Zona, perangkat, channel, akun
├── providers/         React Context (sesi)
├── services/          Pemanggilan endpoint API per domain
└── styles/            Gaya global dan token tema
```

Aturan penamaan mengikuti panduan `Prompt/STRUCTURE_NEXTJS.md`: komponen
PascalCase dengan default export, `lib`/`hooks`/`services` camelCase, impor
absolut memakai alias `@/`.

## Alur Sesi

1. Token akses disimpan di `localStorage` (`sentra.token`).
2. Saat halaman dimuat, profil diverifikasi ulang lewat `GET /api/auth/me`.
3. Respons 401 menghapus sesi dan mengarahkan ke `/masuk`.
4. Token berlaku 12 jam tanpa refresh token; setelah kedaluwarsa pengguna
   diminta masuk kembali.
