import type { ChannelPayload } from '@/@types/api'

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
