import * as DeviceService from '@/services/device'

import type { TelemetryPoint } from '@/@types/api'

/** Batas baris per request, sesuai batas maksimum validator backend. */
const PAGE_LIMIT = 1000

/** Batas jumlah request per pemuatan agar satu grafik tidak membanjiri server. */
const MAX_PAGES = 12

export type HistoryRange = {
  fromMs: number
  toMs: number
}

/**
 * Mengambil riwayat satu channel untuk rentang waktu tertentu.
 *
 * API membatasi maksimum 1000 baris per request dan mengembalikan data terbaru
 * lebih dulu. Untuk rentang panjang, fungsi ini meminta halaman berikutnya ke
 * arah waktu yang lebih lama sampai rentang terpenuhi, sehingga grafik tidak
 * diam-diam hanya menampilkan sebagian data.
 *
 * @param deviceId - ID perangkat.
 * @param channel - nama channel yang diminta.
 * @param range - rentang waktu dalam epoch milidetik.
 * @returns baris riwayat tanpa duplikat `seq`.
 */
export const loadHistoryRange = async (
  deviceId: string,
  channel: string,
  range: HistoryRange,
): Promise<TelemetryPoint[]> => {
  const collected: TelemetryPoint[] = []
  let cursor = range.toMs

  for (let page = 0; page < MAX_PAGES && cursor > range.fromMs; page += 1) {
    const batch = await DeviceService.telemetry(deviceId, {
      channel,
      from: new Date(range.fromMs).toISOString(),
      to: new Date(cursor).toISOString(),
      limit: PAGE_LIMIT,
    })

    if (batch.length === 0) break

    collected.push(...batch)

    const oldest = batch[batch.length - 1]
    const oldestMs = new Date(oldest.recorded_at).getTime()

    if (batch.length < PAGE_LIMIT || Number.isNaN(oldestMs) || oldestMs <= range.fromMs) break

    cursor = oldestMs - 1
  }

  const seen = new Set<number>()

  return collected.filter((point: TelemetryPoint): boolean => {
    if (seen.has(point.seq)) return false

    seen.add(point.seq)

    return true
  })
}
