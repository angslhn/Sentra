import { cloneElement, isValidElement, useId } from 'react'

import type { ReactElement, ReactNode } from 'react'

export type FieldProps = {
  label: string
  hint?: string
  children: ReactNode
}

/**
 * Pembungkus label dan kontrol form.
 *
 * `hint` dihubungkan lewat `aria-describedby`, bukan diletakkan di dalam
 * `<label>`, supaya nama aksesibel kontrol tetap hanya berisi label (mis.
 * "Kata sandi baru") dan pembaca layar tidak membacakan petunjuk sebagai
 * bagian dari nama field.
 */
const Field = ({ label, hint, children }: FieldProps): ReactElement => {
  const id = useId()
  const hintId = `${id}-hint`

  const control = isValidElement<{ id?: string; 'aria-describedby'?: string }>(children)
    ? cloneElement(children, {
        id: children.props.id ?? id,
        'aria-describedby': hint === undefined ? children.props['aria-describedby'] : hintId,
      })
    : children

  return (
    <div className="field">
      <label htmlFor={id}>{label}</label>
      {control}
      {hint !== undefined && (
        <small className="help" id={hintId}>
          {hint}
        </small>
      )}
    </div>
  )
}

export default Field
