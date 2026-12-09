import { useContext } from 'react'

import { AuthContext } from '@/providers/auth-context'

import type { AuthContextValue } from '@/providers/auth-context'

/** Mengambil konteks sesi; gagal cepat bila dipakai di luar provider. */
const useAuth = (): AuthContextValue => {
  const context = useContext(AuthContext)

  if (context === undefined) throw new Error('useAuth harus dipakai di dalam AuthProvider.')

  return context
}

export default useAuth
