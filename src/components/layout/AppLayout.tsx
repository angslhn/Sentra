import { Link, NavLink, Outlet, useNavigate } from 'react-router-dom'

import { GridIcon, LogoutIcon, SettingsIcon } from '@/components/element/Icons'
import ChatWidget from '@/components/shared/ChatWidget'
import useAuth from '@/hooks/useAuth'

import type { ReactElement } from 'react'

/** Kerangka dashboard: navigasi tetap di kiri dan area konten di kanan. */
const AppLayout = (): ReactElement => {
  const { user, signOut } = useAuth()
  const navigate = useNavigate()

  const handleSignOut = (): void => {
    signOut()
    navigate('/masuk', { replace: true })
  }

  const navClass = ({ isActive }: { isActive: boolean }): string =>
    isActive ? 'nav-link nav-link-active' : 'nav-link'

  return (
    <div className="app-shell">
      <aside className="sidebar">
        <Link to="/" className="brand">
          <span className="brand-mark">S</span>
          <div className="brand-text">
            <strong>Sentra</strong>
            <small>IoT Dashboard</small>
          </div>
        </Link>

        <nav className="nav" aria-label="Navigasi utama">
          <NavLink to="/" end className={navClass}>
            <GridIcon />
            <span>Dashboard</span>
          </NavLink>
          <NavLink to="/pengaturan" className={navClass}>
            <SettingsIcon />
            <span>Pengaturan</span>
          </NavLink>
        </nav>

        <div className="sidebar-footer">
          <div className="user-chip">
            <span className="avatar">{(user?.username ?? '?').slice(0, 1).toUpperCase()}</span>
            <div className="user-meta">
              <strong>{user?.username}</strong>
              <small>{user?.id_dashboard}</small>
            </div>
          </div>
          <button type="button" className="btn btn-ghost btn-block" onClick={handleSignOut}>
            <LogoutIcon />
            Keluar
          </button>
        </div>
      </aside>

      <main className="content">
        <Outlet />
      </main>

      <ChatWidget />
    </div>
  )
}

export default AppLayout
