const rawApiBaseUrl = import.meta.env.VITE_API_URL

/**
 * Menormalkan base URL API. Nilai boleh berupa origin saja
 * (`https://api.contoh.id`) atau sudah lengkap dengan prefix (`.../api`).
 * Origin tanpa path diberi akhiran `/api` agar seluruh service yang memanggil
 * `/auth/...` dan `/devices/...` tetap mengarah ke router API.
 *
 * @param raw - nilai mentah `VITE_API_URL`.
 * @returns base URL tanpa garis miring di ujung, atau `/api` bila kosong.
 */
const normalizeApiBaseUrl = (raw: unknown): string => {
  if (typeof raw !== 'string' || raw.trim().length === 0) return '/api'

  const trimmed = raw.trim().replace(/\/+$/, '')

  try {
    const parsed = new URL(trimmed)
    const path = parsed.pathname.replace(/\/+$/, '')

    if (path.length === 0) {
      parsed.pathname = '/api'

      return parsed.toString().replace(/\/+$/, '')
    }

    return trimmed
  } catch {
    return trimmed
  }
}

/**
 * Konfigurasi runtime frontend. Dibaca sekali saat modul dimuat; nilai kosong
 * memakai jalur `/api` agar proxy Vite menangani request saat development.
 */
export const env = {
  apiBaseUrl: normalizeApiBaseUrl(rawApiBaseUrl),
} as const
