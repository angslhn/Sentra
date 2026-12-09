import { useState } from 'react'

import Alert from '@/components/ui/Alert'
import Button from '@/components/ui/Button'
import Field from '@/components/ui/Field'
import SectionCard from '@/components/ui/SectionCard'
import { copyText } from '@/helpers/clipboard'
import { toErrorMessage } from '@/helpers/apiError'
import { formatDateTime } from '@/helpers/format'
import useAuth from '@/hooks/useAuth'
import * as AuthService from '@/services/auth'

import type { FormEvent, ReactElement } from 'react'

/** Pengaturan akun: profil, ubah kata sandi, dan kode recovery. */
const AccountSettingsPage = (): ReactElement => {
  const { user } = useAuth()

  const [currentPassword, setCurrentPassword] = useState('')
  const [newPassword, setNewPassword] = useState('')
  const [confirmPassword, setConfirmPassword] = useState('')
  const [passwordBusy, setPasswordBusy] = useState(false)
  const [passwordError, setPasswordError] = useState<string | null>(null)
  const [passwordNotice, setPasswordNotice] = useState<string | null>(null)

  const [recoveryPassword, setRecoveryPassword] = useState('')
  const [recoveryBusy, setRecoveryBusy] = useState(false)
  const [recoveryError, setRecoveryError] = useState<string | null>(null)
  const [recoveryCode, setRecoveryCode] = useState<string | null>(null)
  const [copied, setCopied] = useState(false)

  const handleChangePassword = async (): Promise<void> => {
    if (passwordBusy) return

    setPasswordError(null)
    setPasswordNotice(null)

    if (newPassword.length < 8 || newPassword.length > 128) {
      setPasswordError('Kata sandi baru harus 8–128 karakter.')
      return
    }

    if (newPassword !== confirmPassword) {
      setPasswordError('Konfirmasi kata sandi baru tidak cocok.')
      return
    }

    setPasswordBusy(true)

    try {
      await AuthService.changePassword({ currentPassword, newPassword, confirmPassword })

      setPasswordNotice('Kata sandi berhasil diubah.')
      setCurrentPassword('')
      setNewPassword('')
      setConfirmPassword('')
    } catch (err: unknown) {
      setPasswordError(toErrorMessage(err, 'Gagal mengubah kata sandi.'))
    } finally {
      setPasswordBusy(false)
    }
  }

  const handleRegenerate = async (): Promise<void> => {
    if (recoveryBusy) return

    setRecoveryError(null)
    setRecoveryCode(null)
    setCopied(false)
    setRecoveryBusy(true)

    try {
      const result = await AuthService.regenerateRecoveryCode({
        currentPassword: recoveryPassword,
      })

      setRecoveryCode(result.recoveryCode)
      setRecoveryPassword('')
    } catch (err: unknown) {
      setRecoveryError(toErrorMessage(err, 'Gagal membuat kode recovery baru.'))
    } finally {
      setRecoveryBusy(false)
    }
  }

  const handleCopy = async (): Promise<void> => {
    if (recoveryCode === null) return

    setCopied(await copyText(recoveryCode))
  }

  return (
    <div className="stack">
      <SectionCard title="Profil" description="Identitas akun yang sedang masuk.">
        <dl className="info-list">
          <div>
            <dt>Username</dt>
            <dd>{user?.username ?? '—'}</dd>
          </div>
          <div>
            <dt>ID Dashboard</dt>
            <dd className="mono">{user?.id_dashboard ?? '—'}</dd>
          </div>
          <div>
            <dt>Login terakhir</dt>
            <dd>{formatDateTime(user?.last_login_at ?? null)}</dd>
          </div>
          <div>
            <dt>Akun dibuat</dt>
            <dd>{formatDateTime(user?.created_at ?? null)}</dd>
          </div>
        </dl>
      </SectionCard>

      <SectionCard
        title="Ubah kata sandi"
        description="Sesi yang sedang berjalan tetap aktif sampai token kedaluwarsa."
      >
        <form
          className="form"
          onSubmit={(event: FormEvent<HTMLFormElement>): void => {
            event.preventDefault()
            void handleChangePassword()
          }}
        >
          <Field label="Kata sandi saat ini">
            <input
              className="input"
              type="password"
              autoComplete="current-password"
              value={currentPassword}
              onChange={(event): void => setCurrentPassword(event.target.value)}
              required
            />
          </Field>

          <div className="form-grid">
            <Field label="Kata sandi baru" hint="8–128 karakter.">
              <input
                className="input"
                type="password"
                autoComplete="new-password"
                value={newPassword}
                onChange={(event): void => setNewPassword(event.target.value)}
                minLength={8}
                maxLength={128}
                required
              />
            </Field>

            <Field label="Ulangi kata sandi baru">
              <input
                className="input"
                type="password"
                autoComplete="new-password"
                value={confirmPassword}
                onChange={(event): void => setConfirmPassword(event.target.value)}
                minLength={8}
                maxLength={128}
                required
              />
            </Field>
          </div>

          {passwordError !== null && <Alert tone="error">{passwordError}</Alert>}
          {passwordNotice !== null && <Alert tone="success">{passwordNotice}</Alert>}

          <div className="form-actions">
            <Button type="submit" disabled={passwordBusy}>
              {passwordBusy ? 'Menyimpan…' : 'Simpan kata sandi'}
            </Button>
          </div>
        </form>
      </SectionCard>

      <SectionCard
        title="Kode recovery"
        description="Buat kode baru bila kode lama hilang. Kode lama langsung tidak berlaku."
      >
        <form
          className="form"
          onSubmit={(event: FormEvent<HTMLFormElement>): void => {
            event.preventDefault()
            void handleRegenerate()
          }}
        >
          <Field label="Kata sandi saat ini" hint="Diperlukan untuk membuat kode baru.">
            <input
              className="input"
              type="password"
              autoComplete="current-password"
              value={recoveryPassword}
              onChange={(event): void => setRecoveryPassword(event.target.value)}
              required
            />
          </Field>

          {recoveryError !== null && <Alert tone="error">{recoveryError}</Alert>}

          {recoveryCode !== null && (
            <div className="code-box">
              <code className="mono">{recoveryCode}</code>
              <Button variant="ghost" size="sm" onClick={(): void => void handleCopy()}>
                {copied ? 'Tersalin' : 'Salin'}
              </Button>
            </div>
          )}

          <div className="form-actions">
            <Button type="submit" variant="subtle" disabled={recoveryBusy}>
              {recoveryBusy ? 'Membuat…' : 'Buat kode recovery baru'}
            </Button>
          </div>
        </form>
      </SectionCard>
    </div>
  )
}

export default AccountSettingsPage
