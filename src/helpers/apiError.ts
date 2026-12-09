import { ApiError } from '@/lib/http'

/**
 * Mengubah error tak dikenal menjadi pesan siap tampil. Pesan dari server
 * diprioritaskan karena sudah berbahasa Indonesia dan spesifik.
 *
 * @param error - error yang ditangkap.
 * @param fallback - pesan cadangan untuk kegagalan jaringan.
 * @returns pesan untuk pengguna.
 */
export const toErrorMessage = (error: unknown, fallback: string): string => {
  if (error instanceof ApiError) return error.message

  if (error instanceof TypeError && error.message.length > 0) {
    return 'Tidak dapat terhubung ke server. Periksa koneksi lalu coba lagi.'
  }

  if (error instanceof Error && error.message.length > 0) return error.message

  return fallback
}
