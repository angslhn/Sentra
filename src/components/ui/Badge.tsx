import type { ReactElement, ReactNode } from 'react'

export type BadgeTone = 'success' | 'danger' | 'warning' | 'neutral' | 'info'

export type BadgeProps = {
  tone?: BadgeTone
  children: ReactNode
}

/** Label status kecil. */
const Badge = ({ tone = 'neutral', children }: BadgeProps): ReactElement => (
  <span className={`badge badge-${tone}`}>{children}</span>
)

export default Badge
