import { request } from '@/lib/http'

import type { Zone, ZoneKind } from '@/@types/api'

/** Ambil seluruh zona milik pengguna. */
export const list = (): Promise<Zone[]> => request('/zones')

/** Buat zona baru. */
export const create = (input: { name: string; kind: ZoneKind }): Promise<Zone> =>
  request('/zones', { method: 'POST', body: input })

/** Ubah nama dan/atau jenis zona. */
export const update = (id: string, input: { name?: string; kind?: ZoneKind }): Promise<Zone> =>
  request(`/zones/${id}`, { method: 'PATCH', body: input })

/** Hapus zona; perangkat di dalamnya tidak ikut terhapus. */
export const remove = (id: string): Promise<void> =>
  request(`/zones/${id}`, { method: 'DELETE' })
