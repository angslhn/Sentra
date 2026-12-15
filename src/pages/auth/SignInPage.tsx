import { useState } from 'react'
import { Link, Navigate, useLocation, useNavigate } from 'react-router-dom'

import Alert from '@/components/ui/Alert'
import Button from '@/components/ui/Button'
import Field from '@/components/ui/Field'
import { toErrorMessage } from '@/helpers/apiError'
import useAuth from '@/hooks/useAuth'

import type { FormEvent, ReactElement } from 'react'

/** Halaman masuk dashboard. */
const SignInPage = (): ReactElement => {
  const { status, signIn } = useAuth()
  const navigate = useNavigate()
  const location = useLocation()

  const [username, setUsername] = useState('')
  const [password, setPassword] = useState('')
  const [submitting, setSubmitting] = useState(false)
  const [error, setError] = useState<string | null>(null)

  const from = (location.state as { from?: string } | null)?.from ?? '/'

  if (status === 'authenticated') return <Navigate to={from} replace />

  const handleSubmit = async (): Promise<void> => {
    if (submitting) return

    setError(null)
    setSubmitting(true)

    try {
      await signIn({ username, password })
      navigate(from, { replace: true })
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Tidak dapat terhubung ke server.'))
    } finally {
      setSubmitting(false)
    }
  }

  return (
    <>
      <header className="auth-head">
        <h2>Masuk</h2>
        <p className="muted">Gunakan akun Sentra Anda untuk melanjutkan.</p>
      </header>

      <form
        className="form"
        onSubmit={(event: FormEvent<HTMLFormElement>): void => {
          event.preventDefault()
          void handleSubmit()
        }}
      >
        <Field label="Nama Pengguna">
          <input
            className="input"
            type="text"
            autoComplete="username"
            value={username}
            onChange={(event): void => setUsername(event.target.value)}
            placeholder="Mis. admin123"
            required
          />
        </Field>

        <Field label="Kata sandi">
          <input
            className="input"
            type="password"
            autoComplete="current-password"
            value={password}
            onChange={(event): void => setPassword(event.target.value)}
            placeholder="Masukkan kata sandi"
            required
          />
        </Field>

        {error !== null && <Alert tone="error">{error}</Alert>}

        <Button type="submit" block disabled={submitting}>
          {submitting ? 'Memproses…' : 'Masuk'}
        </Button>
      </form>

      <p className="auth-foot">
        Belum punya akun? <Link to="/daftar">Daftar di sini</Link>
      </p>
    </>
  )
}

export default SignInPage
