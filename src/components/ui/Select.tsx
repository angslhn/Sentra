import {
  Listbox,
  ListboxButton,
  ListboxOptions,
  ListboxOption,
} from '@headlessui/react'

import { CaretDownIcon, CheckIcon } from '@/components/element/Icons'

import type { ReactElement } from 'react'

export type SelectOption<TValue extends string = string> = {
  value: TValue
  label: string
}

export type SelectProps<TValue extends string = string> = {
  id?: string
  value: TValue
  onChange: (value: TValue) => void
  options: readonly SelectOption<TValue>[]
  placeholder?: string
  disabled?: boolean
  className?: string
  'aria-label'?: string
  'aria-describedby'?: string
}

/**
 * Kotak pilihan berbasis Headless UI Listbox dengan gaya kolom form Sentra.
 * Daftar opsi dirender lewat portal agar tidak terpotong kontainer, dan
 * lebarnya mengikuti tombol pemicu sehingga tetap rapi di mobile maupun desktop.
 *
 * @param props - Properti kotak pilihan.
 * @returns Elemen pilihan dengan tombol pemicu dan daftar opsi melayang.
 */
function Select<TValue extends string = string>({
  id,
  value,
  onChange,
  options,
  placeholder = 'Pilih salah satu',
  disabled = false,
  className,
  'aria-label': ariaLabel,
  'aria-describedby': ariaDescribedBy,
}: SelectProps<TValue>): ReactElement {
  const selected = options.find((option): boolean => option.value === value)

  return (
    <Listbox value={value} onChange={onChange} disabled={disabled}>
      <div className={className === undefined ? 'select-control' : `select-control ${className}`}>
        <ListboxButton
          id={id}
          aria-label={ariaLabel}
          aria-describedby={ariaDescribedBy}
          className="select-trigger"
        >
          <span
            className={
              selected === undefined ? 'select-value select-placeholder' : 'select-value'
            }
          >
            {selected?.label ?? placeholder}
          </span>
          <CaretDownIcon className="select-caret" />
        </ListboxButton>

        <ListboxOptions anchor="bottom start" className="select-options">
          {options.map(
            (option): ReactElement => (
              <ListboxOption
                key={option.value}
                value={option.value}
                className="select-option"
              >
                <span className="select-option-label">{option.label}</span>
                <CheckIcon className="select-check" />
              </ListboxOption>
            ),
          )}
        </ListboxOptions>
      </div>
    </Listbox>
  )
}

export default Select
