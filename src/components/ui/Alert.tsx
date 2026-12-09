import type { ReactElement, ReactNode } from 'react'

export type AlertTone = 'error' | 'info' | 'success'

export type AlertProps = {
  tone?: AlertTone
  children: ReactNode
}

/** Pesan status inline dengan peran aksesibilitas sesuai tingkat kepentingannya. */
const Alert = ({ tone = 'info', children }: AlertProps): ReactElement => (
  <div className={`alert alert-${tone}`} role={tone === 'error' ? 'alert' : 'status'}>
    {children}
  </div>
)

export default Alert
