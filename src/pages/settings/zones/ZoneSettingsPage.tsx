import { useState } from 'react'

import { PlusIcon } from '@/components/element/Icons'
import Alert from '@/components/ui/Alert'
import Badge from '@/components/ui/Badge'
import Button from '@/components/ui/Button'
import ConfirmDialog from '@/components/shared/ConfirmDialog'
import EmptyState from '@/components/ui/EmptyState'
import Field from '@/components/ui/Field'
import SectionCard from '@/components/ui/SectionCard'
import Select from '@/components/ui/Select'
import Spinner from '@/components/ui/Spinner'
import { toErrorMessage } from '@/helpers/apiError'
import { formatDateTime } from '@/helpers/format'
import { zoneKindLabel } from '@/helpers/labels'
import useAsyncData from '@/hooks/useAsyncData'
import * as ZoneService from '@/services/zone'

import type { FormEvent, ReactElement } from 'react'
import type { SelectOption } from '@/components/ui/Select'
import type { Zone, ZoneKind } from '@/@types/api'

const ZONE_KIND_OPTIONS: SelectOption<ZoneKind>[] = [
  { value: 'room', label: 'Ruangan' },
  { value: 'area', label: 'Area' },
]

/** Pengelolaan zona (ruangan atau area). */
const ZoneSettingsPage = (): ReactElement => {
  const { data, loading, error, reload } = useAsyncData(ZoneService.list)

  const [name, setName] = useState('')
  const [kind, setKind] = useState<ZoneKind>('room')
  const [editingId, setEditingId] = useState<string | null>(null)
  const [busy, setBusy] = useState(false)
  const [actionError, setActionError] = useState<string | null>(null)
  const [notice, setNotice] = useState<string | null>(null)
  const [deleteTarget, setDeleteTarget] = useState<Zone | null>(null)

  const zones = data ?? []

  const resetForm = (): void => {
    setName('')
    setKind('room')
    setEditingId(null)
  }

  const startEdit = (zone: Zone): void => {
    setEditingId(zone.id)
    setName(zone.name)
    setKind(zone.kind)
    setActionError(null)
    setNotice(null)
  }

  const handleSubmit = async (): Promise<void> => {
    if (busy) return

    setBusy(true)
    setActionError(null)
    setNotice(null)

    try {
      if (editingId === null) {
        await ZoneService.create({ name, kind })
        setNotice('Zona baru ditambahkan.')
      } else {
        await ZoneService.update(editingId, { name, kind })
        setNotice('Zona diperbarui.')
      }

      resetForm()
      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal menyimpan zona.'))
    } finally {
      setBusy(false)
    }
  }

  const handleDelete = async (): Promise<void> => {
    if (deleteTarget === null || busy) return

    setBusy(true)
    setActionError(null)

    try {
      await ZoneService.remove(deleteTarget.id)
      setNotice('Zona dihapus. Perangkat di dalamnya menjadi tanpa zona.')
      setDeleteTarget(null)

      if (editingId === deleteTarget.id) resetForm()

      reload()
    } catch (err: unknown) {
      setActionError(toErrorMessage(err, 'Gagal menghapus zona.'))
    } finally {
      setBusy(false)
    }
  }

  return (
    <div className="stack">
      {error !== null && <Alert tone="error">{error}</Alert>}
      {actionError !== null && <Alert tone="error">{actionError}</Alert>}
      {notice !== null && <Alert tone="success">{notice}</Alert>}

      <SectionCard
        title={editingId === null ? 'Tambah zona' : 'Ubah zona'}
        description="Zona mengelompokkan perangkat menurut ruangan atau area."
      >
        <form
          className="form"
          onSubmit={(event: FormEvent<HTMLFormElement>): void => {
            event.preventDefault()
            void handleSubmit()
          }}
        >
          <div className="form-grid">
            <Field label="Nama zona" hint="1–60 karakter.">
              <input
                className="input"
                type="text"
                value={name}
                onChange={(event): void => setName(event.target.value)}
                placeholder="mis. Ruang Tamu"
                maxLength={60}
                required
              />
            </Field>

            <Field label="Jenis zona">
              <Select value={kind} onChange={setKind} options={ZONE_KIND_OPTIONS} />
            </Field>
          </div>

          <div className="form-actions">
            {editingId !== null && (
              <Button variant="ghost" onClick={resetForm} disabled={busy}>
                Batal
              </Button>
            )}
            <Button type="submit" disabled={busy}>
              <PlusIcon />
              {busy ? 'Menyimpan…' : editingId === null ? 'Tambah zona' : 'Simpan perubahan'}
            </Button>
          </div>
        </form>
      </SectionCard>

      <SectionCard
        title="Daftar zona"
        description={`${zones.length} zona terdaftar.`}
        actions={<Badge tone="info">{zones.length}</Badge>}
      >
        {loading && data === null ? (
          <div className="screen-center">
            <Spinner />
          </div>
        ) : zones.length === 0 ? (
          <EmptyState
            title="Belum ada zona"
            description="Tambahkan zona pertama agar perangkat lebih mudah dikelompokkan."
          />
        ) : (
          <div className="table-wrap">
            <table className="data">
              <thead>
                <tr>
                  <th>Nama</th>
                  <th>Jenis</th>
                  <th>Dibuat</th>
                  <th className="align-right">Aksi</th>
                </tr>
              </thead>
              <tbody>
                {zones.map(
                  (zone): ReactElement => (
                    <tr key={zone.id}>
                      <td>{zone.name}</td>
                      <td>
                        <Badge tone={zone.kind === 'room' ? 'info' : 'neutral'}>
                          {zoneKindLabel[zone.kind]}
                        </Badge>
                      </td>
                      <td className="nowrap">{formatDateTime(zone.created_at)}</td>
                      <td>
                        <div className="inline-actions inline-actions-end">
                          <Button variant="ghost" size="sm" onClick={(): void => startEdit(zone)}>
                            Ubah
                          </Button>
                          <Button
                            variant="danger"
                            size="sm"
                            onClick={(): void => setDeleteTarget(zone)}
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
        title="Hapus zona?"
        description={
          deleteTarget === null
            ? ''
            : `Zona "${deleteTarget.name}" akan dihapus. Perangkat di dalamnya tidak ikut terhapus, tetapi menjadi tanpa zona.`
        }
        busy={busy}
        onCancel={(): void => setDeleteTarget(null)}
        onConfirm={(): void => void handleDelete()}
      />
    </div>
  )
}

export default ZoneSettingsPage
