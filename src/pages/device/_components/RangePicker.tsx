import Button from '@/components/ui/Button'

import { RANGE_PRESETS } from '@/helpers/range'

import type { ReactElement } from 'react'

export type RangePickerProps = {
  value: string
  onChange: (id: string) => void
  disabled?: boolean
}

/** Pemilih rentang waktu berbentuk kelompok tombol. */
const RangePicker = ({ value, onChange, disabled = false }: RangePickerProps): ReactElement => (
  <div className="range-picker" role="group" aria-label="Rentang waktu">
    {RANGE_PRESETS.map(
      (preset): ReactElement => (
        <Button
          key={preset.id}
          size="sm"
          variant={preset.id === value ? 'primary' : 'subtle'}
          onClick={(): void => onChange(preset.id)}
          disabled={disabled}
          aria-pressed={preset.id === value}
        >
          {preset.label}
        </Button>
      ),
    )}
  </div>
)

export default RangePicker
