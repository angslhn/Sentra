import type {
  ChannelDataType,
  ChannelDirection,
  ChannelKind,
  ChannelWidget,
  CommandStatus,
  CommandType,
  ZoneKind,
} from '@/@types/api'

/** Label jenis zona. */
export const zoneKindLabel: Record<ZoneKind, string> = {
  room: 'Ruangan',
  area: 'Area',
}

/** Label jenis channel. */
export const channelKindLabel: Record<ChannelKind, string> = {
  sensor: 'Sensor',
  actuator: 'Aktuator',
  event: 'Event',
  status: 'Status',
}

const CHANNEL_WORD_ALIASES: Record<string, string> = {
  api: 'API',
  led: 'LED',
  ryg: 'RYG',
}

// Nama tampilan khusus yang tidak bisa dibentuk dari pecahan key.
const CHANNEL_NAME_OVERRIDES: Record<string, string> = {
  lampu_ryg: 'Lampu Lalu Lintas',
}

// Terjemahan nilai status per key channel; nilai yang tidak terdaftar
// ditampilkan apa adanya.
const CHANNEL_VALUE_LABELS: Record<string, Record<string, string>> = {
  lampu_ryg: {
    red: 'Merah',
    yellow: 'Kuning',
    green: 'Hijau',
  },
  status_gempa: {
    aman: 'Sedang Aman',
    getar: 'Terjadi Gempa',
  },
  status_pakan: {
    siap: 'Siap',
    memberi: 'Sedang Memberi Pakan',
    selesai: 'Pakan Selesai',
    gagal: 'Gagal',
  },
}

/**
 * Mengubah key internal channel menjadi nama tampilan yang mudah dibaca.
 * Kata terakhir `ruang` ditulis `Ruangan` agar frasa seperti `suhu_ruang`
 * dan `kelembapan_ruang` terdengar alami, sedangkan singkatan umum tetap
 * memakai huruf kapital.
 *
 * @param key - key internal berformat snake_case.
 * @returns nama tampilan dalam Title Case.
 */
export const formatChannelName = (key: string): string => {
  const override = CHANNEL_NAME_OVERRIDES[key.trim().toLowerCase()]
  if (override !== undefined) return override

  const words = key
    .split('_')
    .map((word: string): string => word.trim())
    .filter((word: string): boolean => word.length > 0)

  if (words.length === 0) return key

  return words
    .map((word: string, index: number): string => {
      const lower = word.toLowerCase()
      const alias = CHANNEL_WORD_ALIASES[lower]
      if (alias !== undefined) return alias
      if (lower === 'ruang' && index === words.length - 1) return 'Ruangan'
      return lower.charAt(0).toUpperCase() + lower.slice(1)
    })
    .join(' ')
}

/**
 * Menerjemahkan nilai status channel menjadi label tampilan yang lebih jelas.
 * Nilai yang tidak memiliki pemetaan dikembalikan apa adanya.
 *
 * @param key - key internal channel.
 * @param value - nilai status mentah dari perangkat.
 * @returns label tampilan untuk nilai tersebut.
 */
export const formatChannelValueLabel = (key: string, value: string): string => {
  const labels = CHANNEL_VALUE_LABELS[key.trim().toLowerCase()]
  return labels?.[value] ?? value
}

/** Label tipe data channel. */
export const channelDataTypeLabel: Record<ChannelDataType, string> = {
  number: 'Angka',
  boolean: 'Boolean',
  string: 'Teks',
}

/** Label widget dashboard. */
export const channelWidgetLabel: Record<ChannelWidget, string> = {
  line_chart: 'Grafik garis',
  gauge: 'Gauge',
  switch: 'Saklar',
  button: 'Tombol',
  status: 'Status',
}

/** Label arah interaksi channel event. */
export const channelDirectionLabel: Record<ChannelDirection, string> = {
  in: 'Masuk saja',
  out: 'Keluar saja',
  both: 'Dua arah',
}

/** Label status command. */
export const commandStatusLabel: Record<CommandStatus, string> = {
  pending: 'Menunggu',
  sent: 'Terkirim',
  done: 'Selesai',
  failed: 'Gagal',
  expired: 'Kedaluwarsa',
}

/** Label tipe command. */
export const commandTypeLabel: Record<CommandType, string> = {
  'relay.set': 'Atur relay',
  'door.set': 'Atur pintu',
  'status.set': 'Atur status',
  'button.press': 'Tekan tombol',
  'alarm.reset': 'Reset alarm',
  'schedule.set': 'Atur jadwal',
}

/**
 * Key channel status yang boleh dipaksa nilainya dari dashboard lewat
 * command `status.set`. Sengaja dibatasi karena tidak semua status mewakili
 * aktuator; status sensor seperti `status_gempa` hanya untuk dipantau.
 */
const OVERRIDABLE_STATUS_KEYS: readonly string[] = ['lampu_ryg']

/**
 * Memeriksa apakah sebuah channel status boleh dioverride dari dashboard.
 *
 * @param key - key internal channel.
 * @returns true bila channel menerima command `status.set`.
 */
export const isOverridableStatusKey = (key: string): boolean =>
  OVERRIDABLE_STATUS_KEYS.includes(key.trim().toLowerCase())
