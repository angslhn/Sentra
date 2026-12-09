import { request } from '@/lib/http'

import type {
  Command,
  CreateCommandInput,
  CreateDeviceResult,
  Device,
  DeviceCredentials,
  DeviceState,
  TelemetryPoint,
} from '@/@types/api'

/** Ambil seluruh perangkat milik pengguna. */
export const list = (): Promise<Device[]> => request('/devices')

/** Ambil satu perangkat. */
export const get = (deviceId: string): Promise<Device> => request(`/devices/${deviceId}`)

/** Daftarkan perangkat baru; kredensial firmware hanya tampil sekali. */
export const create = (input: {
  name: string
  zone_id?: string | null
}): Promise<CreateDeviceResult> => request('/devices', { method: 'POST', body: input })

/** Ubah nama, zona, atau status aktif perangkat. */
export const update = (
  deviceId: string,
  input: { name?: string; zone_id?: string | null; is_active?: boolean },
): Promise<Device> => request(`/devices/${deviceId}`, { method: 'PATCH', body: input })

/** Hapus perangkat beserta channel, state, telemetri, dan command-nya. */
export const remove = (deviceId: string): Promise<void> =>
  request(`/devices/${deviceId}`, { method: 'DELETE' })

/** Rotasi secret perangkat; secret lama langsung tidak berlaku. */
export const rotateSecret = (deviceId: string): Promise<DeviceCredentials> =>
  request(`/devices/${deviceId}/rotate-secret`, { method: 'POST' })

/** State terakhir channel stateful. */
export const states = (deviceId: string): Promise<DeviceState[]> =>
  request(`/devices/${deviceId}/states`)

/** Riwayat telemetri, terbaru lebih dulu. */
export const telemetry = (
  deviceId: string,
  query: { channel?: string; from?: string; to?: string; limit?: number } = {},
): Promise<TelemetryPoint[]> => {
  const params = new URLSearchParams()

  if (query.channel !== undefined) params.set('channel', query.channel)
  if (query.from !== undefined) params.set('from', query.from)
  if (query.to !== undefined) params.set('to', query.to)
  if (query.limit !== undefined) params.set('limit', String(query.limit))

  const suffix = params.toString()

  return request(`/devices/${deviceId}/telemetry${suffix.length > 0 ? `?${suffix}` : ''}`)
}

/** Buat command untuk perangkat. */
export const createCommand = (deviceId: string, input: CreateCommandInput): Promise<Command> =>
  request(`/devices/${deviceId}/commands`, { method: 'POST', body: input })

/** Daftar command perangkat, opsional difilter status. */
export const commands = (deviceId: string, status?: string): Promise<Command[]> => {
  const suffix = status === undefined ? '' : `?status=${encodeURIComponent(status)}`

  return request(`/devices/${deviceId}/commands${suffix}`)
}
