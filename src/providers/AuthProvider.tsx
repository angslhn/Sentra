import { useCallback, useEffect, useMemo, useState } from 'react'

import { AuthContext } from '@/providers/auth-context'
import { ApiError } from '@/lib/http'
import { tokenStorage } from '@/lib/token'
import * as AuthService from '@/services/auth'

import type { ReactElement, ReactNode } from 'react'
import type { AuthContextValue, AuthStatus } from '@/providers/auth-context'
import type { SignInInput, SignUpResult, User } from '@/@types/api'

/**
 * Menyediakan sesi dashboard: token disimpan di localStorage, profil diverifikasi
 * ulang ke `/auth/me` saat halaman dimuat.
 */
const AuthProvider = ({ children }: { children: ReactNode }): ReactElement => {
  const [user, setUser] = useState<User | null>(null)
  const [status, setStatus] = useState<AuthStatus>(() =>
    tokenStorage.get() === null ? 'anonymous' : 'loading',
  )

  const clearSession = useCallback((): void => {
    tokenStorage.clear()
    setUser(null)
    setStatus('anonymous')
  }, [])

  const refreshUser = useCallback(async (): Promise<void> => {
    if (tokenStorage.get() === null) {
      clearSession()
      return
    }

    try {
      const current = await AuthService.me()

      setUser(current)
      setStatus('authenticated')
    } catch (err: unknown) {
      // Token kedaluwarsa/tidak valid diperlakukan sebagai sesi berakhir.
      if (err instanceof ApiError && err.status === 401) {
        clearSession()
        return
      }

      throw err
    }
  }, [clearSession])

  useEffect((): (() => void) | undefined => {
    // Tanpa token, status awal sudah `anonymous`; tidak ada yang perlu dimuat.
    if (tokenStorage.get() === null) return undefined

    let cancelled = false

    const bootstrap = async (): Promise<void> => {
      try {
        const current = await AuthService.me()

        if (cancelled) return

        setUser(current)
        setStatus('authenticated')
      } catch (err: unknown) {
        if (cancelled) return

        // Gagal verifikasi (token kedaluwarsa atau server tidak terjangkau)
        // diperlakukan sebagai sesi berakhir agar UI tidak menggantung.
        void err
        tokenStorage.clear()
        setUser(null)
        setStatus('anonymous')
      }
    }

    void bootstrap()

    return (): void => {
      cancelled = true
    }
  }, [])

  const signIn = useCallback(async (input: SignInInput): Promise<void> => {
    const result = await AuthService.signIn(input)

    tokenStorage.set(result.accessToken)
    setUser(result.user)
    setStatus('authenticated')
  }, [])

  const signUp = useCallback(
    async (input: SignInInput): Promise<SignUpResult> => AuthService.signUp(input),
    [],
  )

  const value = useMemo<AuthContextValue>(
    () => ({ user, status, signIn, signUp, signOut: clearSession, refreshUser }),
    [user, status, signIn, signUp, clearSession, refreshUser],
  )

  return <AuthContext.Provider value={value}>{children}</AuthContext.Provider>
}

export default AuthProvider
