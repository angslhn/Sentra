import type { ReactElement, ReactNode } from 'react'

export type SectionCardProps = {
  title: string
  description?: string
  actions?: ReactNode
  children: ReactNode
}

/** Kartu bagian dengan judul, deskripsi opsional, dan slot aksi. */
const SectionCard = ({
  title,
  description,
  actions,
  children,
}: SectionCardProps): ReactElement => (
  <section className="card">
    <header className="card-header">
      <div>
        <h2 className="card-title">{title}</h2>
        {description !== undefined && <p className="card-desc">{description}</p>}
      </div>
      {actions !== undefined && <div className="card-actions">{actions}</div>}
    </header>
    <div className="card-body">{children}</div>
  </section>
)

export default SectionCard
