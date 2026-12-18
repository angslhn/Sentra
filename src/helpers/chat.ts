import { formatChannelName } from '@/helpers/labels'

import type { ChatAction, ChatActionStatus } from '@/@types/api'

/** Label status aksi usulan asisten untuk ditampilkan di kartu aksi. */
export const chatActionStatusLabel: Record<ChatActionStatus, string> = {
  proposed: 'Menunggu konfirmasi',
  processing: 'Sedang diproses',
  confirmed: 'Perintah terkirim',
  cancelled: 'Dibatalkan',
  failed: 'Gagal dikirim',
}

/** Nada badge untuk tiap status aksi. */
export const chatActionStatusTone: Record<
  ChatActionStatus,
  'warning' | 'info' | 'success' | 'neutral' | 'danger'
> = {
  proposed: 'warning',
  processing: 'info',
  confirmed: 'success',
  cancelled: 'neutral',
  failed: 'danger',
}

/** Mengambil teks params aksi dengan aman. */
const readParam = (params: Record<string, unknown>, key: string): string => {
  const value = params[key]
  return typeof value === 'string' ? value.trim() : ''
}

/**
 * Menyusun label channel dari metadata aksi. Nama channel mentah diubah ke
 * nama tampilan yang sama dengan dashboard; key `null` pada `door.set` berarti
 * aksi tidak menyasar channel tertentu.
 *
 * @param action - aksi usulan hasil balasan asisten.
 * @returns label channel, atau `null` bila aksi tidak memakai channel.
 */
const resolveChannelLabel = (action: ChatAction): string | null => {
  const raw = action.channel_key ?? readParam(action.params, 'channel')

  if (raw.length === 0) return null

  return formatChannelName(raw)
}

/**
 * Menyusun ringkasan satu aksi untuk kartu konfirmasi: target perangkat,
 * nama channel, dan nilai perintah yang akan dikirim.
 *
 * @param action - aksi usulan hasil balasan asisten.
 * @returns daftar baris ringkas yang ditampilkan ke pengguna.
 */
export const describeChatAction = (action: ChatAction): string[] => {
  const channel = resolveChannelLabel(action)
  const value = action.params['value']

  switch (action.command_type) {
    case 'relay.set':
      return [
        action.device_name,
        `Channel ${channel ?? '—'}`,
        typeof value === 'boolean' ? (value ? 'Aktifkan' : 'Nonaktifkan') : String(value ?? '—'),
      ]

    case 'door.set':
      return [
        action.device_name,
        ...(channel === null ? [] : [`Channel ${channel}`]),
        typeof value === 'boolean' ? (value ? 'Buka pintu' : 'Tutup pintu') : String(value ?? '—'),
      ]

    case 'status.set':
      return [action.device_name, `Channel ${channel ?? '—'}`, `Status ${String(value ?? '—')}`]

    case 'button.press':
      return [action.device_name, `Tekan tombol ${channel ?? '—'}`]

    case 'schedule.set':
      return [
        action.device_name,
        `Jadwal ${channel ?? '—'}`,
        `${readParam(action.params, 'on_at') || '—'}–${readParam(action.params, 'off_at') || '—'}`,
      ]

    case 'alarm.reset':
      return [action.device_name, 'Reset alarm']
  }
}
