import { Navigate, Outlet, useLocation } from 'react-router-dom'

import Spinner from '@/components/ui/Spinner'
import useAuth from '@/hooks/useAuth'

import type { ReactElement } from 'react'

/** Membungkus rute privat: sesi belum siap ditahan, sesi kosong diarahkan masuk. */
const ProtectedRoute = (): ReactElement => {
  const { status } = useAuth()
  const location = useLocation()

  if (status === 'loading') {
    return (
      <div className="screen-center">
        <Spinner />
      </div>
    )
  }

  if (status === 'anonymous') {
    return <Navigate to="/masuk" replace state={{ from: location.pathname }} />
  }

  return <Outlet />
}

export default ProtectedRoute
