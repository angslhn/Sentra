import { useState } from 'react'
import { Link, useParams } from 'react-router-dom'

import { BackIcon, RefreshIcon } from '@/components/element/Icons'
import Alert from '@/components/ui/Alert'
import Badge from '@/components/ui/Badge'
import Button from '@/components/ui/Button'
import ConfirmDialog from '@/components/shared/ConfirmDialog'
import EmptyState from '@/components/ui/EmptyState'
import SectionCard from '@/components/ui/SectionCard'
import Spinner from '@/components/ui/Spinner'
import { toErrorMessage } from '@/helpers/apiError'
import { formatRelativeTime } from '@/helpers/format'
import { readChannelValue } from '@/helpers/telemetry'
import useAsyncData from '@/hooks/useAsyncData'
import * as ChannelService from '@/services/channel'
import * as DeviceService from '@/services/device'

import ChannelTile from './_components/ChannelTile'
import CommandList from './_components/CommandList'
import HistoryPanel from './_components/HistoryPanel'

import type { ReactElement } from 'react'
import type {
  Channel,
  Command,
  Device,
  DeviceState,
  TelemetryPoint,
} from '@/@types/api'

type DevicePageData = {
  device: Device
  channels: Channel[]
  states: DeviceState[]
  telemetry: TelemetryPoint[]
  commands: Command[]
}

/** Halaman kontrol dan pemantauan satu perangkat. */
const DevicePage = (): ReactElement => {
  const params = useParams<{ deviceId: string }>()
  const deviceId = params.deviceId ?? ''

  const [busyChannel, setBusyChannel] = useState<string | null>(null)
  const [actionError, setActionError] = useState<string | null>(null)
  const [notice, setNotice] = useState<string | null>(null)
  const [resetOpen, setResetOpen] = useState(false)
  const [resetting, setResetting] = useState(false)

  const load = async (): Promise<DevicePageData> => {
    const [device, channels, states, telemetry, commands] = await Promise.all([
      DeviceService.get(deviceId),
      ChannelService.list(deviceId),
      DeviceService.states(deviceId),
      DeviceService.telemetry(deviceId, { limit: 120 }),
      DeviceService.commands(deviceId),
    ])

    return { device, channels, states, telemetry, commands }
  }

  const { data, loading, error, reload } = useAsyncData(load, deviceId, {
    intervalMs: 5000,
  })

  const handleToggle = async (channel: Channel, next: boolean): Promise<void> => {
    setBusyChannel(channel.channel)
    setActionError(null)

    try {
      await DeviceService.createCommand(deviceId, {
        type: 'relay.set',
        params: { channel: channel.channel, value: next },
      })
      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal mengirim perintah.'))
    } finally {
      setBusyChannel(null)
    }
  }

  const handlePress = async (channel: Channel): Promise<void> => {
    setBusyChannel(channel.channel)
    setActionError(null)

    try {
      await DeviceService.createCommand(deviceId, {
        type: 'button.press',
        params: { channel: channel.channel },
      })
      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal mengirim perintah.'))
    } finally {
      setBusyChannel(null)
    }
  }

  const handleSetStatus = async (channel: Channel, value: string): Promise<void> => {
    setBusyChannel(channel.channel)
    setActionError(null)

    try {
      await DeviceService.createCommand(deviceId, {
        type: 'status.set',
        params: { channel: channel.channel, value },
      })
      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal mengirim perintah.'))
    } finally {
      setBusyChannel(null)
    }
  }

  const handleResetAlarm = async (): Promise<void> => {
    setResetting(true)
    setActionError(null)
    setNotice(null)

    try {
      await DeviceService.createCommand(deviceId, { type: 'alarm.reset', params: {} })
      setNotice('Perintah reset alarm dikirim.')
      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal mengirim perintah reset alarm.'))
    } finally {
      setResetOpen(false)
      setResetting(false)
    }
  }

  if (loading && data === null) {
    return (
      <div className="screen-center">
        <Spinner />
      </div>
    )
  }

  if (data === null) {
    return (
      <div className="page">
        <Alert tone="error">{error ?? 'Perangkat tidak ditemukan.'}</Alert>
        <Link to="/" className="btn btn-subtle">
          <BackIcon />
          Kembali ke dashboard
        </Link>
      </div>
    )
  }

  const { device, channels, states, telemetry, commands } = data
  const stateByChannel = new Map(
    states.map((state: DeviceState): [string, DeviceState] => [state.channel, state]),
  )
  const latest = telemetry[0]?.channels ?? {}
  const pendingCommands = commands.filter((command): boolean => command.status === 'pending').length
  const controlsDisabled = !device.is_active

  return (
    <div className="page">
      <nav className="breadcrumb" aria-label="Breadcrumb">
        <Link to="/">Dashboard</Link>
        <span aria-hidden="true">/</span>
        <span>{device.name}</span>
      </nav>

      <header className="page-header">
        <div>
          <div className="title-row">
            <h1 className="page-title">{device.name}</h1>
            <Badge tone={device.online ? 'success' : 'neutral'}>
              {device.online ? 'Online' : 'Offline'}
            </Badge>
            {!device.is_active && <Badge tone="warning">Nonaktif</Badge>}
          </div>
          <p className="page-desc">
            {device.zone_name ?? 'Tanpa zona'} - terakhir terlihat{' '}
            {formatRelativeTime(device.last_seen_at)} - paket <span className="mono">#{device.last_seq}</span>
          </p>
        </div>
        <div className="page-actions">
          <Button
            variant="danger"
            onClick={(): void => {
              setNotice(null)
              setResetOpen(true)
            }}
            disabled={controlsDisabled || resetting}
          >
            Reset alarm
          </Button>
          <Button variant="subtle" onClick={reload} disabled={loading}>
            <RefreshIcon />
            Segarkan
          </Button>
          <Link to={`/pengaturan/perangkat/${device.device_id}`} className="btn btn-ghost">
            Kelola perangkat
          </Link>
        </div>
      </header>

      {!device.is_active && (
        <Alert tone="info">
          Perangkat sedang nonaktif. Kontrol dinonaktifkan sampai Anda mengaktifkannya di
          Pengaturan.
        </Alert>
      )}

      {error !== null && <Alert tone="error">{error}</Alert>}
      {actionError !== null && <Alert tone="error">{actionError}</Alert>}
      {notice !== null && <Alert tone="success">{notice}</Alert>}

      <div className="detail-grid">
        <SectionCard
          title="Channel"
          description="Nilai terakhir dan kontrol yang tersedia untuk perangkat ini."
          actions={<Badge tone="info">{channels.length} channel</Badge>}
        >
          {channels.length === 0 ? (
            <EmptyState
              title="Belum ada channel"
              description="Tambahkan channel di Pengaturan agar data telemetri dapat dipetakan dan ditampilkan."
              action={
                <Link
                  to={`/pengaturan/perangkat/${device.device_id}`}
                  className="btn btn-primary"
                >
                  Tambah channel
                </Link>
              }
            />
          ) : (
            <div className="channel-grid">
              {channels.map(
                (channel): ReactElement => (
                  <ChannelTile
                    key={channel.channel}
                    channel={channel}
                    state={stateByChannel.get(channel.channel)}
                    value={readChannelValue(latest[channel.channel])}
                    history={telemetry}
                    busy={busyChannel === channel.channel}
                    disabled={controlsDisabled}
                    onToggle={(target, next): void => void handleToggle(target, next)}
                    onPress={(target): void => void handlePress(target)}
                    onSetStatus={(target, value): void => void handleSetStatus(target, value)}
                  />
                ),
              )}
            </div>
          )}
        </SectionCard>

        <SectionCard
          title="Perintah terakhir"
          description={`${pendingCommands} perintah menunggu konfirmasi perangkat.`}
        >
          <CommandList commands={commands} />
        </SectionCard>
      </div>

      <HistoryPanel
        deviceId={device.device_id}
        channels={channels}
        refreshKey={device.last_seq}
      />

      <ConfirmDialog
        open={resetOpen}
        title="Reset alarm perangkat?"
        description="Perangkat akan mematikan alarm dan mengembalikan aktuator ke kondisi aman: alarm api/suhu, mode manual pompa/pakan, dan status pakan pada ESP32-S3; palang serta status getaran pada ESP32-DevKit V1."
        confirmLabel="Reset alarm"
        busy={resetting}
        onCancel={(): void => setResetOpen(false)}
        onConfirm={(): void => void handleResetAlarm()}
      />
    </div>
  )
}

export default DevicePage
