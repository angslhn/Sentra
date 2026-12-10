import type { ChannelPayload, TelemetryPoint } from '@/@types/api'

/** Titik deret grafik: waktu (epoch ms) dan nilai. */
export type SeriesPoint = {
  t: number
  v: number
}

/**
 * Mengambil nilai efektif dari satu entri channel telemetri. Perangkat mengirim
 * objek, bukan skalar: sensor `{ v, avg?, min?, max?, n? }`, aktuator
 * `{ v: boolean }`, event `{ event: string }`, status `{ v: string }`.
 * Nilai skalar diterima apa adanya supaya data lama tetap terbaca.
 *
 * @param raw - entri channel dari payload telemetri.
 * @returns nilai `v`, nilai `event`, atau `undefined`.
 */
export const readChannelValue = (raw: unknown): unknown => {
  if (raw === null || raw === undefined) return undefined

  if (typeof raw === 'object') {
    const record = raw as ChannelPayload

    if (record.v !== undefined) return record.v
    if (record.event !== undefined) return record.event

    return undefined
  }

  return raw
}

/**
 * Mengambil nilai numerik channel, mis. untuk grafik. Nilai non-angka
 * dikembalikan `undefined` agar tidak merusak skala grafik.
 *
 * @param raw - entri channel dari payload telemetri.
 * @returns angka, atau `undefined`.
 */
export const readChannelNumber = (raw: unknown): number | undefined => {
  const value = readChannelValue(raw)

  return typeof value === 'number' && Number.isFinite(value) ? value : undefined
}

/**
 * Mengubah riwayat telemetri menjadi deret angka yang siap digambar.
 *
 * Mendukung dua bentuk response: tanpa filter channel (`channels` berisi semua
 * channel) dan dengan filter channel (`value` berisi channel yang diminta).
 * Titik tanpa nilai numerik dilewati, lalu hasil diurutkan naik menurut waktu.
 *
 * @param points - baris riwayat dari API, terbaru lebih dulu.
 * @param channel - nama channel, mis. `V0`.
 * @returns deret titik terurut waktu.
 */
export const toSeries = (points: TelemetryPoint[], channel: string): SeriesPoint[] => {
  const series: SeriesPoint[] = []

  for (const point of points) {
    const raw = point.channels?.[channel] ?? point.value
    const value = readChannelNumber(raw)

    if (value === undefined) continue

    const time = new Date(point.recorded_at).getTime()

    if (Number.isNaN(time)) continue

    series.push({ t: time, v: value })
  }

  series.sort((a: SeriesPoint, b: SeriesPoint): number => a.t - b.t)

  return series
}

/**
 * Meringkas deret angka: nilai terakhir, minimum, maksimum, dan rata-rata.
 *
 * @param series - deret titik terurut waktu.
 * @returns ringkasan, atau `null` bila deret kosong.
 */
export const summarizeSeries = (
  series: SeriesPoint[],
): { last: number; min: number; max: number; avg: number } | null => {
  if (series.length === 0) return null

  let min = Number.POSITIVE_INFINITY
  let max = Number.NEGATIVE_INFINITY
  let total = 0

  for (const point of series) {
    if (point.v < min) min = point.v
    if (point.v > max) max = point.v
    total += point.v
  }

  return {
    last: series[series.length - 1].v,
    min,
    max,
    avg: total / series.length,
  }
}
