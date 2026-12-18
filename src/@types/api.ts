/** Amplop response seragam dari API Sentra. */
export type ApiEnvelope<TData> = {
  title: string
  message: string
  data: TData
}

/** Akun publik dari API. Waktu berupa ISO string UTC. */
export type User = {
  id: string
  id_dashboard: string
  username: string
  last_login_at: string | null
  created_at: string
  updated_at: string
}

export type SignInInput = {
  username: string
  password: string
}

export type SignInResult = {
  user: User
  accessToken: string
}

export type SignUpResult = {
  user: User
  recoveryCode: string
}

/* -------------------------------------------------------------------------- */
/* Zona                                                                        */
/* -------------------------------------------------------------------------- */

export type ZoneKind = 'room' | 'area'

export type Zone = {
  id: string
  user_id: string
  name: string
  kind: ZoneKind
  created_at: string
  updated_at: string
}

/* -------------------------------------------------------------------------- */
/* Perangkat                                                                   */
/* -------------------------------------------------------------------------- */

export type Device = {
  device_id: string
  user_id: string
  zone_id: string | null
  zone_name: string | null
  name: string
  is_active: boolean
  last_seq: number
  last_seen_at: string | null
  created_at: string
  updated_at: string
  online: boolean
}

/** Kredensial firmware; secret hanya dikembalikan sekali oleh server. */
export type DeviceCredentials = {
  device_id: string
  id_dashboard: string
  dashboard_secret_key: string
}

export type CreateDeviceResult = {
  device: Device
  credentials: DeviceCredentials
}

/* -------------------------------------------------------------------------- */
/* Channel dan state                                                           */
/* -------------------------------------------------------------------------- */

export type ChannelKind = 'sensor' | 'actuator' | 'event' | 'status'
export type ChannelDataType = 'number' | 'boolean' | 'string'
export type ChannelWidget = 'line_chart' | 'gauge' | 'switch' | 'button' | 'status'
export type ChannelDirection = 'in' | 'out' | 'both'

export type Channel = {
  device_id: string
  channel: string
  key: string
  kind: ChannelKind
  data_type: ChannelDataType
  widget: ChannelWidget
  unit: string | null
  min_value: number | null
  max_value: number | null
  enum_values: string[] | null
  enum_labels: Record<string, string> | null
  true_label: string | null
  false_label: string | null
  direction: ChannelDirection | null
  created_at: string
  updated_at: string
}

export type DeviceState = {
  device_id: string
  channel: string
  desired_value: unknown
  reported_value: unknown
  desired_at: string | null
  reported_at: string | null
  updated_at: string
}

/** Payload pembuatan channel; nama channel memakai format `Vn`. */
export type CreateChannelInput = {
  channel: string
  key: string
  kind: ChannelKind
  data_type: ChannelDataType
  widget: ChannelWidget
  unit?: string | null
  min?: number | null
  max?: number | null
  enum_values?: string[] | null
  enum_labels?: Record<string, string> | null
  true_label?: string | null
  false_label?: string | null
  direction?: ChannelDirection | null
}

/** Payload perubahan channel; nama channel tidak dapat diubah. */
export type UpdateChannelInput = Partial<Omit<CreateChannelInput, 'channel'>>

/* -------------------------------------------------------------------------- */
/* Command dan telemetri                                                       */
/* -------------------------------------------------------------------------- */

export type CommandStatus = 'pending' | 'sent' | 'done' | 'failed' | 'expired'

export type CommandType =
  | 'relay.set'
  | 'door.set'
  | 'status.set'
  | 'button.press'
  | 'alarm.reset'
  | 'schedule.set'

export type Command = {
  id: string
  device_id: string
  type: CommandType
  params: Record<string, unknown>
  status: CommandStatus
  expires_at: string
  created_at: string
  sent_at: string | null
  ack_at: string | null
  failure_reason: string | null
}

export type CreateCommandInput = {
  type: CommandType
  params: Record<string, unknown>
}

/** Bentuk nilai satu channel di dalam payload telemetri perangkat. */
export type ChannelPayload = {
  v?: unknown
  event?: unknown
  avg?: unknown
  min?: unknown
  max?: unknown
  n?: unknown
}

/** Satu titik riwayat telemetri. */
export type TelemetryPoint = {
  seq: number
  recorded_at: string
  received_at: string
  window_ms: number
  channel?: string
  value?: ChannelPayload
  channels?: Record<string, ChannelPayload>
}

/* -------------------------------------------------------------------------- */
/* Chat / asisten suara                                                        */
/* -------------------------------------------------------------------------- */

export type ChatRole = 'user' | 'assistant'

export type ChatActionStatus = 'proposed' | 'processing' | 'confirmed' | 'cancelled' | 'failed'

export type ChatAction = {
  id: string
  message_id: string
  position: number
  device_id: string
  device_name: string
  channel_key: string | null
  command_type: CommandType
  params: Record<string, unknown>
  status: ChatActionStatus
  command_id: string | null
  failure_reason: string | null
  created_at: string
  resolved_at: string | null
}

export type ChatMessage = {
  id: string
  conversation_id: string
  role: ChatRole
  content: string
  created_at: string
  actions: ChatAction[]
}

export type ChatConversation = {
  id: string
  title: string | null
  created_at: string
  updated_at: string
}

export type ChatSendResult = {
  user_message: ChatMessage
  assistant_message: ChatMessage
}

export type ChatConfirmResult = {
  message: ChatMessage
  confirmed_count: number
  failed_count: number
}
