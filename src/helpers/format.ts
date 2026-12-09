/** Menampilkan waktu ISO sebagai keterangan relatif berbahasa Indonesia. */
export const formatRelativeTime = (iso: string | null): string => {
  if (iso === null) return 'Belum pernah'

  const time = new Date(iso).getTime()

  if (Number.isNaN(time)) return '-'

  const seconds = Math.round((Date.now() - time) / 1000)

  if (seconds < 60) return 'Baru saja'

  const minutes = Math.round(seconds / 60)

  if (minutes < 60) return `${minutes} menit lalu`

  const hours = Math.round(minutes / 60)

  if (hours < 24) return `${hours} jam lalu`

  const days = Math.round(hours / 24)

  if (days < 30) return `${days} hari lalu`

  return new Date(iso).toLocaleDateString('id-ID', {
    day: 'numeric',
    month: 'short',
    year: 'numeric',
  })
}

/** Menampilkan waktu ISO dalam format tanggal-jam lokal perangkat. */
export const formatDateTime = (iso: string | null): string => {
  if (iso === null) return '-'

  const date = new Date(iso)

  if (Number.isNaN(date.getTime())) return '-'

  return date.toLocaleString('id-ID', {
    day: 'numeric',
    month: 'short',
    year: 'numeric',
    hour: '2-digit',
    minute: '2-digit',
  })
}

/** Mengambil label yang bisa dibaca dari nilai state JSONB. */
export const displayValue = (value: unknown): string => {
  if (value === null || value === undefined) return '—'
  if (typeof value === 'boolean') return value ? 'Nyala' : 'Mati'
  if (typeof value === 'number') return formatNumber(value)
  if (typeof value === 'string') return value

  return JSON.stringify(value)
}

/**
 * Memformat angka untuk tampilan: bilangan bulat tanpa desimal, selain itu
 * maksimal dua digit di belakang koma.
 *
 * @param value - angka yang diformat.
 * @param digits - jumlah digit desimal maksimum.
 * @returns teks angka berformat Indonesia.
 */
export const formatNumber = (value: number, digits = 2): string => {
  if (!Number.isFinite(value)) return '—'

  return value.toLocaleString('id-ID', {
    maximumFractionDigits: Number.isInteger(value) ? 0 : digits,
  })
}
