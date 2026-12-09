const STORAGE_KEY = 'sentra.token'

/**
 * Penyimpanan token akses di perangkat. Dibungkus try/catch karena localStorage
 * bisa diblokir (mode privat/izin browser); kegagalan tidak boleh menjatuhkan UI.
 */
export const tokenStorage = {
  get(): string | null {
    try {
      return window.localStorage.getItem(STORAGE_KEY)
    } catch {
      return null
    }
  },

  set(token: string): void {
    try {
      window.localStorage.setItem(STORAGE_KEY, token)
    } catch {
      // Abaikan: sesi tetap berjalan di memori sampai halaman dimuat ulang.
    }
  },

  clear(): void {
    try {
      window.localStorage.removeItem(STORAGE_KEY)
    } catch {
      // Abaikan.
    }
  },
}
