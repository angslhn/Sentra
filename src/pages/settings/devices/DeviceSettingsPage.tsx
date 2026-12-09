import { useState } from 'react'
import { Link } from 'react-router-dom'

import { PlusIcon } from '@/components/element/Icons'
import Alert from '@/components/ui/Alert'
import Badge from '@/components/ui/Badge'
import Button from '@/components/ui/Button'
import ConfirmDialog from '@/components/shared/ConfirmDialog'
import CredentialsPanel from '@/components/shared/CredentialsPanel'
import EmptyState from '@/components/ui/EmptyState'
import Field from '@/components/ui/Field'
import SectionCard from '@/components/ui/SectionCard'
import Spinner from '@/components/ui/Spinner'
import { toErrorMessage } from '@/helpers/apiError'
import { formatRelativeTime } from '@/helpers/format'
import useAsyncData from '@/hooks/useAsyncData'
import * as DeviceService from '@/services/device'
import * as ZoneService from '@/services/zone'

import type { FormEvent, ReactElement } from 'react'
import type { Device, DeviceCredentials, Zone } from '@/@types/api'

type DevicesData = {
  devices: Device[]
  zones: Zone[]
}

const loadDevices = async (): Promise<DevicesData> => {
  const [devices, zones] = await Promise.all([DeviceService.list(), ZoneService.list()])

  return { devices, zones }
}

/** Pengelolaan daftar perangkat dan pendaftaran perangkat baru. */
const DeviceSettingsPage = (): ReactElement => {
  const { data, loading, error, reload } = useAsyncData(loadDevices)

  const [name, setName] = useState('')
  const [zoneId, setZoneId] = useState('')
  const [busy, setBusy] = useState(false)
  const [busyId, setBusyId] = useState<string | null>(null)
  const [actionError, setActionError] = useState<string | null>(null)
  const [notice, setNotice] = useState<string | null>(null)
  const [credentials, setCredentials] = useState<DeviceCredentials | null>(null)
  const [deleteTarget, setDeleteTarget] = useState<Device | null>(null)

  const devices = data?.devices ?? []
  const zones = data?.zones ?? []

  const handleCreate = async (): Promise<void> => {
    if (busy) return

    setBusy(true)
    setActionError(null)
    setNotice(null)

    try {
      const created = await DeviceService.create({
        name,
        zone_id: zoneId === '' ? null : zoneId,
      })

      setCredentials(created.credentials)
      setNotice(`Perangkat "${created.device.name}" berhasil didaftarkan.`)
      setName('')
      setZoneId('')
      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal mendaftarkan perangkat.'))
    } finally {
      setBusy(false)
    }
  }

  const handleToggleActive = async (device: Device): Promise<void> => {
    setBusyId(device.device_id)
    setActionError(null)
    setNotice(null)

    try {
      await DeviceService.update(device.device_id, { is_active: !device.is_active })
      setNotice(
        device.is_active
          ? `Perangkat "${device.name}" dinonaktifkan.`
          : `Perangkat "${device.name}" diaktifkan.`,
      )
      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal mengubah status perangkat.'))
    } finally {
      setBusyId(null)
    }
  }

  const handleDelete = async (): Promise<void> => {
    if (deleteTarget === null || busy) return

    setBusy(true)
    setActionError(null)

    try {
      await DeviceService.remove(deleteTarget.device_id)
      setNotice(`Perangkat "${deleteTarget.name}" dihapus.`)
      setDeleteTarget(null)
      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal menghapus perangkat.'))
    } finally {
      setBusy(false)
    }
  }

  return (
    <div className="stack">
      {error !== null && <Alert tone="error">{error}</Alert>}
      {actionError !== null && <Alert tone="error">{actionError}</Alert>}
      {notice !== null && <Alert tone="success">{notice}</Alert>}

      {credentials !== null && (
        <CredentialsPanel credentials={credentials} onDismiss={(): void => setCredentials(null)} />
      )}

      <SectionCard
        title="Daftarkan perangkat"
        description="Kredensial firmware akan ditampilkan sekali setelah perangkat dibuat."
      >
        <form
          className="form"
          onSubmit={(event: FormEvent<HTMLFormElement>): void => {
            event.preventDefault()
            void handleCreate()
          }}
        >
          <div className="form-grid">
            <Field label="Nama perangkat" hint="1–80 karakter.">
              <input
                className="input"
                type="text"
                value={name}
                onChange={(event): void => setName(event.target.value)}
                placeholder="mis. Node Ruang Tamu"
                maxLength={80}
                required
              />
            </Field>

            <Field label="Zona">
              <select
                className="select"
                value={zoneId}
                onChange={(event): void => setZoneId(event.target.value)}
              >
                <option value="">Tanpa zona</option>
                {zones.map(
                  (zone): ReactElement => (
                    <option key={zone.id} value={zone.id}>
                      {zone.name}
                    </option>
                  ),
                )}
              </select>
            </Field>
          </div>

          <div className="form-actions">
            <Button type="submit" disabled={busy}>
              <PlusIcon />
              {busy ? 'Mendaftarkan…' : 'Daftarkan perangkat'}
            </Button>
          </div>
        </form>
      </SectionCard>

      <SectionCard
        title="Daftar perangkat"
        description={`${devices.length} perangkat terdaftar.`}
        actions={<Badge tone="info">{devices.length}</Badge>}
      >
        {loading && data === null ? (
          <div className="screen-center">
            <Spinner />
          </div>
        ) : devices.length === 0 ? (
          <EmptyState
            title="Belum ada perangkat"
            description="Daftarkan perangkat pertama, lalu salin kredensialnya ke firmware."
          />
        ) : (
          <div className="table-wrap">
            <table className="data">
              <thead>
                <tr>
                  <th>Nama</th>
                  <th>Zona</th>
                  <th>Status</th>
                  <th>Terakhir terlihat</th>
                  <th className="align-right">Aksi</th>
                </tr>
              </thead>
              <tbody>
                {devices.map(
                  (device): ReactElement => (
                    <tr key={device.device_id}>
                      <td>
                        <strong>{device.name}</strong>
                        <div className="cell-sub mono">{device.device_id}</div>
                      </td>
                      <td>{device.zone_name ?? 'Tanpa zona'}</td>
                      <td>
                        <div className="inline-actions">
                          <Badge tone={device.online ? 'success' : 'neutral'}>
                            {device.online ? 'Online' : 'Offline'}
                          </Badge>
                          {!device.is_active && <Badge tone="warning">Nonaktif</Badge>}
                        </div>
                      </td>
                      <td className="nowrap">{formatRelativeTime(device.last_seen_at)}</td>
                      <td>
                        <div className="inline-actions inline-actions-end">
                          <Link
                            to={`/pengaturan/perangkat/${device.device_id}`}
                            className="btn btn-ghost btn-sm"
                          >
                            Kelola
                          </Link>
                          <Button
                            variant="subtle"
                            size="sm"
                            disabled={busyId === device.device_id}
                            onClick={(): void => void handleToggleActive(device)}
                          >
                            {device.is_active ? 'Nonaktifkan' : 'Aktifkan'}
                          </Button>
                          <Button
                            variant="danger"
                            size="sm"
                            onClick={(): void => setDeleteTarget(device)}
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
        open={deleteTarget !== null}
        title="Hapus perangkat?"
        description={
          deleteTarget === null
            ? ''
            : `Perangkat "${deleteTarget.name}" beserta channel, state, riwayat telemetri, dan command-nya akan dihapus permanen.`
        }
        busy={busy}
        onCancel={(): void => setDeleteTarget(null)}
        onConfirm={(): void => void handleDelete()}
      />
    </div>
  )
}

export default DeviceSettingsPage
