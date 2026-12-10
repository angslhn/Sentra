/** Rentang waktu siap pakai untuk grafik riwayat. */
export type RangePreset = {
  id: string
  label: string
  durationMs: number
}

const MINUTE = 60_000
const HOUR = 60 * MINUTE
const DAY = 24 * HOUR

/** Pilihan rentang waktu yang ditawarkan ke pengguna. */
export const RANGE_PRESETS: readonly RangePreset[] = [
  { id: '15m', label: '15 menit', durationMs: 15 * MINUTE },
  { id: '1h', label: '1 jam', durationMs: HOUR },
  { id: '6h', label: '6 jam', durationMs: 6 * HOUR },
  { id: '24h', label: '24 jam', durationMs: DAY },
  { id: '7d', label: '7 hari', durationMs: 7 * DAY },
]

/** Rentang default saat halaman dibuka. */
export const DEFAULT_RANGE_ID = '1h'

/**
 * Mencari preset berdasarkan id, dengan cadangan preset default bila id tidak
 * dikenal (mis. dari state lama).
 *
 * @param id - id preset.
 * @returns preset yang cocok.
 */
export const findPreset = (id: string): RangePreset =>
  RANGE_PRESETS.find((preset: RangePreset): boolean => preset.id === id) ??
  RANGE_PRESETS.find((preset: RangePreset): boolean => preset.id === DEFAULT_RANGE_ID) ??
  RANGE_PRESETS[0]

/**
 * Menghitung rentang absolut dari sebuah preset, dihitung mundur dari `now`.
 *
 * @param preset - preset rentang.
 * @param now - waktu acuan dalam epoch milidetik.
 * @returns rentang `fromMs` sampai `toMs`.
 */
export const presetRange = (
  preset: RangePreset,
  now: number = Date.now(),
): { fromMs: number; toMs: number } => ({
  fromMs: now - preset.durationMs,
  toMs: now,
})
