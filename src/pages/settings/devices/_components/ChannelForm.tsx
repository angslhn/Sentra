import { useState } from 'react'

import Alert from '@/components/ui/Alert'
import Button from '@/components/ui/Button'
import Field from '@/components/ui/Field'
import Select from '@/components/ui/Select'
import { toErrorMessage } from '@/helpers/apiError'
import {
  channelDataTypeLabel,
  channelDirectionLabel,
  channelKindLabel,
  formatChannelValueLabel,
} from '@/helpers/labels'
import * as ChannelService from '@/services/channel'

import type { FormEvent, ReactElement } from 'react'
import type { SelectOption } from '@/components/ui/Select'
import type {
  Channel,
  ChannelDataType,
  ChannelDirection,
  ChannelKind,
  ChannelWidget,
  CreateChannelInput,
} from '@/@types/api'

const CHANNEL_PATTERN = /^V[0-9]{1,3}$/
const KEY_PATTERN = /^[a-z][a-z0-9_]{1,63}$/

const KIND_OPTIONS: SelectOption<ChannelKind>[] = (
  Object.keys(channelKindLabel) as ChannelKind[]
).map((kind): SelectOption<ChannelKind> => ({ value: kind, label: channelKindLabel[kind] }))

const EVENT_DATA_TYPE_OPTIONS: SelectOption<ChannelDataType>[] = [
  { value: 'boolean', label: 'Boolean' },
  { value: 'string', label: 'Teks' },
]

const DIRECTION_OPTIONS: SelectOption<ChannelDirection | ''>[] = [
  { value: '', label: 'Pilih arah' },
  { value: 'in', label: channelDirectionLabel.in },
  { value: 'out', label: channelDirectionLabel.out },
  { value: 'both', label: channelDirectionLabel.both },
]

export type ChannelFormProps = {
  deviceId: string
  editing: Channel | null
  onSaved: (message: string) => void
  onCancelEdit: () => void
}

const toNumberText = (value: number | null | undefined): string =>
  value === null || value === undefined ? '' : String(value)

const splitValues = (text: string): string[] =>
  text
    .split(/[,\n]/)
    .map((item: string): string => item.trim())
    .filter((item: string): boolean => item.length > 0)

/** Form pembuatan dan perubahan konfigurasi channel perangkat. */
const ChannelForm = ({
  deviceId,
  editing,
  onSaved,
  onCancelEdit,
}: ChannelFormProps): ReactElement => {
  const [channel, setChannel] = useState(editing?.channel ?? '')
  const [key, setKey] = useState(editing?.key ?? '')
  const [kind, setKind] = useState<ChannelKind>(editing?.kind ?? 'sensor')
  const [dataType, setDataType] = useState<ChannelDataType>(editing?.data_type ?? 'number')
  const [widget, setWidget] = useState<ChannelWidget>(editing?.widget ?? 'line_chart')
  const [unit, setUnit] = useState(editing?.unit ?? '')
  const [min, setMin] = useState(toNumberText(editing?.min_value))
  const [max, setMax] = useState(toNumberText(editing?.max_value))
  const [enumText, setEnumText] = useState(editing?.enum_values?.join(', ') ?? '')
  const [enumLabels, setEnumLabels] = useState<Record<string, string>>(editing?.enum_labels ?? {})
  const [trueLabel, setTrueLabel] = useState(editing?.true_label ?? '')
  const [falseLabel, setFalseLabel] = useState(editing?.false_label ?? '')
  const [direction, setDirection] = useState<ChannelDirection | ''>(editing?.direction ?? '')

  const [busy, setBusy] = useState(false)
  const [error, setError] = useState<string | null>(null)

  const enumOptions = Array.from(new Set(splitValues(enumText)))

  const widgetOptions: SelectOption<ChannelWidget>[] =
    kind === 'sensor'
      ? [
          { value: 'line_chart', label: 'Grafik garis' },
          { value: 'gauge', label: 'Gauge' },
        ]
      : kind === 'actuator'
        ? [{ value: 'switch', label: 'Saklar' }]
        : kind === 'event'
          ? [
              { value: 'button', label: 'Tombol' },
              { value: 'status', label: 'Status' },
            ]
          : [{ value: 'status', label: 'Status' }]

  const applyKind = (next: ChannelKind): void => {
    setKind(next)
    setError(null)

    if (next === 'sensor') {
      setDataType('number')
      setWidget('line_chart')
    } else if (next === 'actuator') {
      setDataType('boolean')
      setWidget('switch')
    } else if (next === 'event') {
      setDataType('boolean')
      setWidget('button')
      if (direction === '') setDirection('both')
    } else {
      setDataType('string')
      setWidget('status')
    }
  }

  const validate = (): string | null => {
    if (!CHANNEL_PATTERN.test(channel.trim())) {
      return 'Nama channel harus berbentuk Vn, mis. V0.'
    }

    if (!KEY_PATTERN.test(key.trim())) {
      return 'Key harus 2–64 karakter: huruf kecil, angka, atau garis bawah, diawali huruf.'
    }

    if (kind === 'event' && direction === '') {
      return 'Channel event wajib memiliki arah interaksi.'
    }

    if (kind === 'status') {
      const values = splitValues(enumText)

      if (values.length < 2 || values.length > 20) {
        return 'Daftar nilai status harus 2–20 nilai.'
      }

      if (values.some((item: string): boolean => item.length > 32)) {
        return 'Setiap nilai status maksimal 32 karakter.'
      }

      if (new Set(values).size !== values.length) {
        return 'Nilai status tidak boleh duplikat.'
      }

      if (
        values.some(
          (item: string): boolean => (enumLabels[item] ?? '').trim().length > 40,
        )
      ) {
        return 'Setiap label status maksimal 40 karakter.'
      }
    }

    if (kind === 'sensor') {
      const minNumber = min.trim() === '' ? null : Number(min)
      const maxNumber = max.trim() === '' ? null : Number(max)

      if (minNumber !== null && !Number.isFinite(minNumber)) return 'Minimum harus berupa angka.'
      if (maxNumber !== null && !Number.isFinite(maxNumber)) return 'Maksimum harus berupa angka.'

      if (minNumber !== null && maxNumber !== null && minNumber >= maxNumber) {
        return 'Nilai minimum harus lebih kecil dari maksimum.'
      }
    }

    return null
  }

  const resetForCreate = (): void => {
    setChannel('')
    setKey('')
    setUnit('')
    setMin('')
    setMax('')
    setEnumText('')
    setEnumLabels({})
    setTrueLabel('')
    setFalseLabel('')
  }

  const handleSubmit = async (): Promise<void> => {
    if (busy) return

    const validationError = validate()

    if (validationError !== null) {
      setError(validationError)
      return
    }

    setBusy(true)
    setError(null)

    // Field opsional yang tidak relevan dihilangkan sepenuhnya: validator
    // backend hanya menerima `enum_values`/`direction` sebagai nilai sah,
    // bukan `null`.
    const statusLabels = Object.fromEntries(
      enumOptions
        .map((value: string): [string, string] => [value, (enumLabels[value] ?? '').trim()])
        .filter(([, label]: [string, string]): boolean => label.length > 0),
    )

    const payload: CreateChannelInput = {
      channel: channel.trim(),
      key: key.trim(),
      kind,
      data_type: dataType,
      widget,
      unit: unit.trim() === '' ? null : unit.trim(),
      min: kind === 'sensor' && min.trim() !== '' ? Number(min) : null,
      max: kind === 'sensor' && max.trim() !== '' ? Number(max) : null,
      ...(kind === 'status'
        ? {
            enum_values: enumOptions,
            enum_labels: Object.keys(statusLabels).length > 0 ? statusLabels : null,
          }
        : {}),
      ...(kind === 'actuator'
        ? {
            true_label: trueLabel.trim() === '' ? null : trueLabel.trim(),
            false_label: falseLabel.trim() === '' ? null : falseLabel.trim(),
          }
        : {}),
      ...(kind === 'event' ? { direction: direction === '' ? 'both' : direction } : {}),
    }

    try {
      if (editing === null) {
        await ChannelService.create(deviceId, payload)
        onSaved(`Channel ${payload.channel} ditambahkan.`)
        resetForCreate()
      } else {
        await ChannelService.update(deviceId, editing.channel, payload)
        onSaved(`Channel ${editing.channel} diperbarui.`)
      }
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Gagal menyimpan channel.'))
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
      <div className="form-grid form-grid-3">
        <Field label="Nama channel" hint="Format Vn, mis. V0.">
          <input
            className="input mono"
            type="text"
            value={channel}
            onChange={(event): void => setChannel(event.target.value)}
            placeholder="V0"
            maxLength={4}
            disabled={editing !== null}
            required
          />
        </Field>

        <Field label="Key internal" hint="Dipakai firmware pada payload JSON.">
          <input
            className="input mono"
            type="text"
            value={key}
            onChange={(event): void => setKey(event.target.value)}
            placeholder="suhu_ruang"
            maxLength={64}
            required
          />
        </Field>

        <Field label="Jenis channel">
          <Select value={kind} onChange={applyKind} options={KIND_OPTIONS} />
        </Field>

        <Field label="Tipe data">
          {kind === 'event' ? (
            <Select value={dataType} onChange={setDataType} options={EVENT_DATA_TYPE_OPTIONS} />
          ) : (
            <input className="input" type="text" value={channelDataTypeLabel[dataType]} readOnly />
          )}
        </Field>

        <Field label="Widget dashboard">
          <Select value={widget} onChange={setWidget} options={widgetOptions} />
        </Field>

        <Field label="Satuan" hint="Opsional, maks. 16 karakter.">
          <input
            className="input"
            type="text"
            value={unit}
            onChange={(event): void => setUnit(event.target.value)}
            placeholder="Mis. °C"
            maxLength={16}
          />
        </Field>
      </div>

      {kind === 'sensor' && (
        <div className="form-grid">
          <Field label="Nilai minimum" hint="Opsional; untuk skala gauge.">
            <input
              className="input"
              type="number"
              value={min}
              onChange={(event): void => setMin(event.target.value)}
              step="any"
            />
          </Field>

          <Field label="Nilai maksimum" hint="Harus lebih besar dari minimum.">
            <input
              className="input"
              type="number"
              value={max}
              onChange={(event): void => setMax(event.target.value)}
              step="any"
            />
          </Field>
        </div>
      )}

      {kind === 'event' && (
        <Field label="Arah interaksi" hint="Tentukan apakah dashboard boleh mengirim event.">
          <Select value={direction} onChange={setDirection} options={DIRECTION_OPTIONS} />
        </Field>
      )}

      {kind === 'actuator' && (
        <div className="form-grid">
          <Field label="Label nyala" hint="Opsional, maks. 40 karakter.">
            <input
              className="input"
              type="text"
              value={trueLabel}
              onChange={(event): void => setTrueLabel(event.target.value)}
              placeholder="Mis. Nyala"
              maxLength={40}
            />
          </Field>

          <Field label="Label mati" hint="Opsional, maks. 40 karakter.">
            <input
              className="input"
              type="text"
              value={falseLabel}
              onChange={(event): void => setFalseLabel(event.target.value)}
              placeholder="Mis. Mati"
              maxLength={40}
            />
          </Field>
        </div>
      )}

      {kind === 'status' && (
        <>
          <Field
            label="Nilai status"
            hint="2–20 nilai, dipisahkan koma atau baris baru. Case-sensitive, maks. 32 karakter."
          >
            <textarea
              className="textarea mono"
              value={enumText}
              onChange={(event): void => setEnumText(event.target.value)}
              rows={3}
              placeholder="siaga, aktif, gangguan"
            />
          </Field>

          {enumOptions.length > 0 && (
            <div className="form-grid form-grid-3">
              {enumOptions.map(
                (value: string): ReactElement => (
                  <Field
                    key={value}
                    label={`Label "${value}"`}
                    hint="Opsional; tampil di dashboard sebagai pengganti nilai mentah."
                  >
                    <input
                      className="input"
                      type="text"
                      value={enumLabels[value] ?? ''}
                      onChange={(event): void => {
                        const next = event.target.value

                        setEnumLabels(
                          (
                            current: Record<string, string>,
                          ): Record<string, string> => ({
                            ...current,
                            [value]: next,
                          }),
                        )
                      }}
                      placeholder={formatChannelValueLabel(key, value)}
                      maxLength={40}
                    />
                  </Field>
                ),
              )}
            </div>
          )}
        </>
      )}

      {error !== null && <Alert tone="error">{error}</Alert>}

      <div className="form-actions">
        {editing !== null && (
          <Button variant="ghost" onClick={onCancelEdit} disabled={busy}>
            Batal
          </Button>
        )}
        <Button type="submit" disabled={busy}>
          {busy ? 'Menyimpan…' : editing === null ? 'Tambah channel' : 'Simpan channel'}
        </Button>
      </div>
    </form>
  )
}

export default ChannelForm
