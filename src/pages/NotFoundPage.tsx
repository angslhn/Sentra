import { Link } from 'react-router-dom'

import type { ReactElement } from 'react'

/** Halaman 404 untuk alamat yang tidak dikenal. */
const NotFoundPage = (): ReactElement => (
  <div className="screen-center">
    <div className="not-found">
      <p className="eyebrow">404</p>
      <h1>Halaman tidak ditemukan</h1>
      <p className="muted">Alamat yang Anda buka tidak tersedia atau sudah dipindahkan.</p>
      <Link to="/" className="btn btn-primary">
        Kembali ke dashboard
      </Link>
    </div>
  </div>
)

export default NotFoundPage
