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
  'button.press': 'Tekan tombol',
  'alarm.reset': 'Reset alarm',
  'schedule.set': 'Atur jadwal',
}
