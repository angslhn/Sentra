import { useState } from 'react'
import { Link, Navigate, useNavigate } from 'react-router-dom'

import Alert from '@/components/ui/Alert'
import Button from '@/components/ui/Button'
import Field from '@/components/ui/Field'
import { copyText } from '@/helpers/clipboard'
import { toErrorMessage } from '@/helpers/apiError'
import useAuth from '@/hooks/useAuth'

import type { FormEvent, ReactElement } from 'react'
import type { SignUpResult } from '@/@types/api'

/** Halaman pendaftaran akun baru. */
const SignUpPage = (): ReactElement => {
  const { status, signIn, signUp } = useAuth()
  const navigate = useNavigate()

  const [username, setUsername] = useState('')
  const [password, setPassword] = useState('')
  const [confirmPassword, setConfirmPassword] = useState('')
  const [submitting, setSubmitting] = useState(false)
  const [error, setError] = useState<string | null>(null)
  const [result, setResult] = useState<SignUpResult | null>(null)
  const [copied, setCopied] = useState(false)

  if (status === 'authenticated') return <Navigate to="/" replace />

  const handleSubmit = async (): Promise<void> => {
    if (submitting) return

    setError(null)

    if (password.length < 8 || password.length > 128) {
      setError('Kata sandi harus 8–128 karakter.')
      return
    }

    if (password !== confirmPassword) {
      setError('Konfirmasi kata sandi tidak cocok.')
      return
    }

    setSubmitting(true)

    try {
      const created = await signUp({ username, password })

      setResult(created)
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Tidak dapat terhubung ke server.'))
    } finally {
      setSubmitting(false)
    }
  }

  const handleCopy = async (): Promise<void> => {
    if (result === null) return

    setCopied(await copyText(result.recoveryCode))
  }

  const handleContinue = async (): Promise<void> => {
    if (result === null) return

    setSubmitting(true)
    setError(null)

    try {
      await signIn({ username, password })
      navigate('/', { replace: true })
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Akun dibuat, tetapi gagal masuk otomatis.'))
    } finally {
      setSubmitting(false)
    }
  }

  if (result !== null) {
    return (
      <>
        <header className="auth-head">
          <h2>Akun berhasil dibuat</h2>
          <p className="muted">
            Simpan kode recovery berikut. Kode hanya ditampilkan sekali dan dipakai untuk
            memulihkan akses akun.
          </p>
        </header>

        <div className="code-box">
          <code className="mono">{result.recoveryCode}</code>
          <Button variant="ghost" size="sm" onClick={(): void => void handleCopy()}>
            {copied ? 'Tersalin' : 'Salin'}
          </Button>
        </div>

        {error !== null && <Alert tone="error">{error}</Alert>}

        <Button block onClick={(): void => void handleContinue()} disabled={submitting}>
          {submitting ? 'Memproses…' : 'Saya sudah menyimpan, masuk'}
        </Button>
      </>
    )
  }

  return (
    <>
      <header className="auth-head">
        <h2>Daftar</h2>
        <p className="muted">Buat akun dashboard Sentra.</p>
      </header>

      <form
        className="form"
        onSubmit={(event: FormEvent<HTMLFormElement>): void => {
          event.preventDefault()
          void handleSubmit()
        }}
      >
        <Field
          label="Nama Pengguna"
          hint="3–32 karakter: huruf, angka, titik, garis bawah, atau tanda hubung."
        >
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

        <Field label="Kata sandi" hint="Minimal 8 karakter.">
          <input
            className="input"
            type="password"
            autoComplete="new-password"
            value={password}
            onChange={(event): void => setPassword(event.target.value)}
            placeholder="Buat kata sandi, min. 8 karakter"
            required
          />
        </Field>

        <Field label="Ulangi kata sandi">
          <input
            className="input"
            type="password"
            autoComplete="new-password"
            value={confirmPassword}
            onChange={(event): void => setConfirmPassword(event.target.value)}
            placeholder="Ketik ulang kata sandi"
            required
          />
        </Field>

        {error !== null && <Alert tone="error">{error}</Alert>}

        <Button type="submit" block disabled={submitting}>
          {submitting ? 'Memproses…' : 'Daftar'}
        </Button>
      </form>

      <p className="auth-foot">
        Sudah punya akun? <Link to="/masuk">Masuk di sini</Link>
      </p>
    </>
  )
}

export default SignUpPage
