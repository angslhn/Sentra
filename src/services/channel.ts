import { request } from '@/lib/http'

import type { Channel, CreateChannelInput, UpdateChannelInput } from '@/@types/api'

/** Ambil seluruh channel milik satu perangkat. */
export const list = (deviceId: string): Promise<Channel[]> =>
  request(`/devices/${deviceId}/channels`)

/** Ambil satu channel berdasarkan nama `Vn`. */
export const get = (deviceId: string, channel: string): Promise<Channel> =>
  request(`/devices/${deviceId}/channels/${channel}`)

/** Daftarkan channel baru pada perangkat. */
export const create = (deviceId: string, input: CreateChannelInput): Promise<Channel> =>
  request(`/devices/${deviceId}/channels`, { method: 'POST', body: input })

/** Ubah konfigurasi channel; kirim seluruh field agar konsisten. */
export const update = (
  deviceId: string,
  channel: string,
  input: UpdateChannelInput,
): Promise<Channel> =>
  request(`/devices/${deviceId}/channels/${channel}`, { method: 'PATCH', body: input })

/** Hapus channel beserta state yang terkait. */
export const remove = (deviceId: string, channel: string): Promise<void> =>
  request(`/devices/${deviceId}/channels/${channel}`, { method: 'DELETE' })
