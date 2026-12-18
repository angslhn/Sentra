import { useState } from 'react'
import { Link, useParams } from 'react-router-dom'

import { BackIcon } from '@/components/element/Icons'
import Alert from '@/components/ui/Alert'
import Badge from '@/components/ui/Badge'
import Button from '@/components/ui/Button'
import ConfirmDialog from '@/components/shared/ConfirmDialog'
import CredentialsPanel from '@/components/shared/CredentialsPanel'
import EmptyState from '@/components/ui/EmptyState'
import SectionCard from '@/components/ui/SectionCard'
import Spinner from '@/components/ui/Spinner'
import { toErrorMessage } from '@/helpers/apiError'
import { formatRelativeTime } from '@/helpers/format'
import { channelDirectionLabel, channelKindLabel, channelWidgetLabel } from '@/helpers/labels'
import useAsyncData from '@/hooks/useAsyncData'
import * as ChannelService from '@/services/channel'
import * as DeviceService from '@/services/device'
import * as ZoneService from '@/services/zone'

import ChannelForm from './_components/ChannelForm'
import DeviceInfoForm from './_components/DeviceInfoForm'

import type { ReactElement } from 'react'
import type { Channel, Device, DeviceCredentials, Zone } from '@/@types/api'

type ManageData = {
  device: Device
  zones: Zone[]
  channels: Channel[]
}

const loadManageData = async (deviceId: string): Promise<ManageData> => {
  const [device, zones, channels] = await Promise.all([
    DeviceService.get(deviceId),
    ZoneService.list(),
    ChannelService.list(deviceId),
  ])

  return { device, zones, channels }
}

/** Pengelolaan satu perangkat: info, kredensial, dan channel. */
const DeviceManagePage = (): ReactElement => {
  const params = useParams<{ deviceId: string }>()
  const deviceId = params.deviceId ?? ''

  const [editingChannel, setEditingChannel] = useState<Channel | null>(null)
  const [deleteChannel, setDeleteChannel] = useState<Channel | null>(null)
  const [rotateOpen, setRotateOpen] = useState(false)
  const [credentials, setCredentials] = useState<DeviceCredentials | null>(null)
  const [busy, setBusy] = useState(false)
  const [actionError, setActionError] = useState<string | null>(null)
  const [notice, setNotice] = useState<string | null>(null)

  const { data, loading, error, reload } = useAsyncData(
    (): Promise<ManageData> => loadManageData(deviceId),
    deviceId,
  )

  const handleSaved = (message: string): void => {
    setNotice(message)
    setActionError(null)
    setEditingChannel(null)
    reload()
  }

  const handleRotate = async (): Promise<void> => {
    if (data === null || busy) return

    setBusy(true)
    setActionError(null)

    try {
      const next = await DeviceService.rotateSecret(data.device.device_id)

      setCredentials(next)
      setNotice('Secret perangkat berhasil dirotasi.')
      setRotateOpen(false)
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal merotasi secret perangkat.'))
    } finally {
      setBusy(false)
    }
  }

  const handleDeleteChannel = async (): Promise<void> => {
    if (deleteChannel === null || busy) return

    setBusy(true)
    setActionError(null)

    try {
      await ChannelService.remove(deviceId, deleteChannel.channel)
      setNotice(`Channel ${deleteChannel.channel} dihapus.`)
      setDeleteChannel(null)

      if (editingChannel?.channel === deleteChannel.channel) setEditingChannel(null)

      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal menghapus channel.'))
    } finally {
      setBusy(false)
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
      <div className="stack">
        <Alert tone="error">{error ?? 'Perangkat tidak ditemukan.'}</Alert>
        <Link to="/pengaturan/perangkat" className="btn btn-subtle">
          <BackIcon />
          Kembali ke daftar perangkat
        </Link>
      </div>
    )
  }

  const { device, zones, channels } = data

  return (
    <div className="stack">
      <nav className="breadcrumb" aria-label="Breadcrumb">
        <Link to="/pengaturan/perangkat">Perangkat</Link>
        <span aria-hidden="true">/</span>
        <span>{device.name}</span>
      </nav>

      <div className="section-head">
        <div>
          <div className="title-row">
            <h2 className="section-title">{device.name}</h2>
            <Badge tone={device.online ? 'success' : 'neutral'}>
              {device.online ? 'Online' : 'Offline'}
            </Badge>
            {!device.is_active && <Badge tone="warning">Nonaktif</Badge>}
          </div>
          <p className="muted mono">{device.device_id}</p>
        </div>
        <Link to={`/perangkat/${device.device_id}`} className="btn btn-ghost">
          Buka kontrol
        </Link>
      </div>

      {error !== null && <Alert tone="error">{error}</Alert>}
      {actionError !== null && <Alert tone="error">{actionError}</Alert>}
      {notice !== null && <Alert tone="success">{notice}</Alert>}

      {credentials !== null && (
        <CredentialsPanel credentials={credentials} onDismiss={(): void => setCredentials(null)} />
      )}

      <SectionCard
        title="Informasi perangkat"
        description="Nama, zona, dan status aktif perangkat."
      >
        <DeviceInfoForm
          key={device.updated_at}
          device={device}
          zones={zones}
          onSaved={handleSaved}
        />
      </SectionCard>

      <SectionCard
        title="Kredensial firmware"
        description="Secret hanya dikirim sekali saat pembuatan atau rotasi."
        actions={
          <Button variant="danger" size="sm" onClick={(): void => setRotateOpen(true)}>
            Rotasi secret
          </Button>
        }
      >
        <p className="muted">
          Rotasi secret langsung membatalkan secret lama. Firmware harus diperbarui dengan secret
          baru sebelum perangkat dapat mengirim telemetri lagi.
        </p>
        <dl className="info-list">
          <div>
            <dt>Device ID</dt>
            <dd className="mono">{device.device_id}</dd>
          </div>
          <div>
            <dt>Zona</dt>
            <dd>{device.zone_name ?? 'Tanpa zona'}</dd>
          </div>
          <div>
            <dt>Terakhir terlihat</dt>
            <dd>{formatRelativeTime(device.last_seen_at)}</dd>
          </div>
        </dl>
      </SectionCard>

      <SectionCard
        title={editingChannel === null ? 'Tambah channel' : `Ubah channel ${editingChannel.channel}`}
        description="Channel memetakan nilai firmware ke widget dashboard."
      >
        <ChannelForm
          key={editingChannel?.channel ?? 'new'}
          deviceId={device.device_id}
          editing={editingChannel}
          onSaved={handleSaved}
          onCancelEdit={(): void => setEditingChannel(null)}
        />
      </SectionCard>

      <SectionCard
        title="Daftar channel"
        description={`${channels.length} channel terdaftar.`}
        actions={<Badge tone="info">{channels.length}</Badge>}
      >
        {channels.length === 0 ? (
          <EmptyState
            title="Belum ada channel"
            description="Tambahkan channel lewat form di atas agar telemetri dapat ditampilkan."
          />
        ) : (
          <div className="table-wrap">
            <table className="data">
              <thead>
                <tr>
                  <th>Channel</th>
                  <th>Key</th>
                  <th>Jenis</th>
                  <th>Widget</th>
                  <th>Detail</th>
                  <th className="align-right">Aksi</th>
                </tr>
              </thead>
              <tbody>
                {channels.map(
                  (channel): ReactElement => (
                    <tr key={channel.channel}>
                      <td className="mono">{channel.channel}</td>
                      <td className="mono">{channel.key}</td>
                      <td>{channelKindLabel[channel.kind]}</td>
                      <td>{channelWidgetLabel[channel.widget]}</td>
                      <td>
                        {channel.kind === 'sensor' &&
                          (channel.unit !== null ? `Satuan ${channel.unit}` : 'Tanpa satuan')}
                        {channel.kind === 'event' &&
                          (channel.direction === null
                            ? '—'
                            : channelDirectionLabel[channel.direction])}
                        {channel.kind === 'status' &&
                          `${channel.enum_values?.length ?? 0} nilai${
                            Object.keys(channel.enum_labels ?? {}).length > 0
                              ? `, ${Object.keys(channel.enum_labels ?? {}).length} label kustom`
                              : ''
                          }`}
                        {channel.kind === 'actuator' &&
                          `${channel.true_label ?? 'Nyala'} / ${channel.false_label ?? 'Mati'}`}
                      </td>
                      <td>
                        <div className="inline-actions inline-actions-end">
                          <Button
                            variant="ghost"
                            size="sm"
                            onClick={(): void => {
                              setEditingChannel(channel)
                              setNotice(null)
                            }}
                          >
                            Ubah
                          </Button>
                          <Button
                            variant="danger"
                            size="sm"
                            onClick={(): void => setDeleteChannel(channel)}
                          >
                            Hapus
                          </Button>
                        </div>
                      </td>
                    </tr>
                  ),
                )}
              </tbody>
            </table>
          </div>
        )}
      </SectionCard>

      <ConfirmDialog
        open={rotateOpen}
        title="Rotasi secret perangkat?"
        description="Secret lama langsung tidak berlaku. Firmware harus diisi secret baru agar perangkat dapat terhubung kembali."
        confirmLabel="Rotasi secret"
        busy={busy}
        onCancel={(): void => setRotateOpen(false)}
        onConfirm={(): void => void handleRotate()}
      />

      <ConfirmDialog
        open={deleteChannel !== null}
        title="Hapus channel?"
        description={
          deleteChannel === null
            ? ''
            : `Channel ${deleteChannel.channel} (${deleteChannel.key}) beserta state-nya akan dihapus. Riwayat telemetri tetap tersimpan.`
        }
        busy={busy}
        onCancel={(): void => setDeleteChannel(null)}
        onConfirm={(): void => void handleDeleteChannel()}
      />
    </div>
  )
}

export default DeviceManagePage
