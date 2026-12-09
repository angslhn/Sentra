import type { ReactElement, ReactNode } from 'react'

export type EmptyStateProps = {
  title: string
  description?: string
  action?: ReactNode
}

/** Tampilan kosong untuk daftar yang belum berisi data. */
const EmptyState = ({ title, description, action }: EmptyStateProps): ReactElement => (
  <div className="empty">
    <strong>{title}</strong>
    {description !== undefined && <p>{description}</p>}
    {action !== undefined && <div className="empty-action">{action}</div>}
  </div>
)

export default EmptyState
