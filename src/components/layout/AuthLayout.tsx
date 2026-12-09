import { Outlet } from 'react-router-dom'

import type { ReactElement } from 'react'

/** Kerangka halaman publik: panel merek di kiri, kartu form di kanan. */
const AuthLayout = (): ReactElement => (
  <div className="auth-screen">
    <div className="auth-shell">
      <section className="auth-intro">
        <div className="brand brand-lg">
          <span className="brand-mark">S</span>
          <div className="brand-text">
            <strong>Sentra</strong>
            <small>IoT Dashboard</small>
          </div>
        </div>

        <h1>Kelola perangkat IoT dari satu tempat.</h1>
        <p>
          Pantau telemetri, atur aktuator, dan siapkan channel perangkat tanpa menyentuh
          firmware.
        </p>

        <ul className="auth-points">
          <li>Telemetri 10 detik dengan status online real-time.</li>
          <li>Kontrol relay dan tombol dengan konfirmasi perangkat.</li>
          <li>Satu akun untuk seluruh zona dan perangkat Anda.</li>
        </ul>
      </section>

      <div className="auth-card">
        <Outlet />
      </div>
    </div>
  </div>
)

export default AuthLayout
