const rawApiBaseUrl = import.meta.env.VITE_API_URL

/**
 * Konfigurasi runtime frontend. Dibaca sekali saat modul dimuat; nilai kosong
 * memakai jalur `/api` agar proxy Vite menangani request saat development.
 */
export const env = {
  apiBaseUrl:
    typeof rawApiBaseUrl === 'string' && rawApiBaseUrl.trim().length > 0
      ? rawApiBaseUrl.trim().replace(/\/+$/, '')
      : '/api',
} as const
