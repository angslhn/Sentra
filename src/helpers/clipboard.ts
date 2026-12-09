/**
 * Menyalin teks ke clipboard. Kegagalan (izin ditolak, konteks tidak aman)
 * dikembalikan sebagai `false` supaya UI dapat memberi tahu pengguna.
 *
 * @param text - teks yang akan disalin.
 * @returns `true` bila berhasil.
 */
export const copyText = async (text: string): Promise<boolean> => {
  try {
    await navigator.clipboard.writeText(text)

    return true
  } catch {
    return false
  }
}
