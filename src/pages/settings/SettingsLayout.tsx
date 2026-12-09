import { NavLink, Outlet } from 'react-router-dom'

import type { ReactElement } from 'react'

const tabClass = ({ isActive }: { isActive: boolean }): string =>
  isActive ? 'settings-tab settings-tab-active' : 'settings-tab'

/** Kerangka Pengaturan dengan navigasi tab antar area manajemen. */
const SettingsLayout = (): ReactElement => (
  <div className="page">
    <header className="page-header">
      <div>
        <p className="eyebrow">Manajemen</p>
        <h1 className="page-title">Pengaturan</h1>
        <p className="page-desc">
          Kelola zona, perangkat, channel, dan keamanan akun dari satu tempat.
        </p>
      </div>
    </header>

    <nav className="settings-tabs" aria-label="Bagian pengaturan">
      <NavLink to="/pengaturan/zona" className={tabClass}>
        Zona
      </NavLink>
      <NavLink to="/pengaturan/perangkat" className={tabClass}>
        Perangkat
      </NavLink>
      <NavLink to="/pengaturan/akun" className={tabClass}>
        Akun
      </NavLink>
    </nav>

    <Outlet />
  </div>
)

export default SettingsLayout
