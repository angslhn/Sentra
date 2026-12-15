import { useState } from 'react'

import Alert from '@/components/ui/Alert'
import Button from '@/components/ui/Button'
import Field from '@/components/ui/Field'
import Select from '@/components/ui/Select'
import { toErrorMessage } from '@/helpers/apiError'
import * as DeviceService from '@/services/device'

import type { FormEvent, ReactElement } from 'react'
import type { Device, Zone } from '@/@types/api'

export type DeviceInfoFormProps = {
  device: Device
  zones: Zone[]
  onSaved: (message: string) => void
}

/** Form nama, zona, dan status aktif perangkat. */
const DeviceInfoForm = ({ device, zones, onSaved }: DeviceInfoFormProps): ReactElement => {
  const [name, setName] = useState(device.name)
  const [zoneId, setZoneId] = useState(device.zone_id ?? '')
  const [isActive, setIsActive] = useState(device.is_active)
  const [busy, setBusy] = useState(false)
  const [error, setError] = useState<string | null>(null)
  const zoneOptions = [
    { value: '', label: 'Tanpa zona' },
    ...zones.map((zone) => ({ value: zone.id, label: zone.name })),
  ]

  const handleSubmit = async (): Promise<void> => {
    if (busy) return

    setBusy(true)
    setError(null)

    try {
      await DeviceService.update(device.device_id, {
        name,
        zone_id: zoneId === '' ? null : zoneId,
        is_active: isActive,
      })
      onSaved('Informasi perangkat disimpan.')
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Gagal menyimpan perangkat.'))
    } finally {
      setBusy(false)
    }
  }

  return (
    <form
      className="form"
      onSubmit={(event: FormEvent<HTMLFormElement>): void => {
        event.preventDefault()
        void handleSubmit()
      }}
    >
      <div className="form-grid">
        <Field label="Nama perangkat" hint="1–80 karakter.">
          <input
            className="input"
            type="text"
            value={name}
            onChange={(event): void => setName(event.target.value)}
            maxLength={80}
            required
          />
        </Field>

        <Field label="Zona">
          <Select value={zoneId} onChange={setZoneId} options={zoneOptions} />
        </Field>
      </div>

      <label className="checkbox-row">
        <input
          type="checkbox"
          checked={isActive}
          onChange={(event): void => setIsActive(event.target.checked)}
        />
        <span>Perangkat aktif dan boleh menerima perintah</span>
      </label>

      {error !== null && <Alert tone="error">{error}</Alert>}

      <div className="form-actions">
        <Button type="submit" disabled={busy}>
          {busy ? 'Menyimpan…' : 'Simpan perubahan'}
        </Button>
      </div>
    </form>
  )
}

export default DeviceInfoForm
