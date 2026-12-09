import { request } from '@/lib/http'

import type { SignInInput, SignInResult, SignUpResult, User } from '@/@types/api'

/** Login dan kembalikan akun beserta access token. */
export const signIn = (input: SignInInput): Promise<SignInResult> =>
  request('/auth/sign-in', { method: 'POST', body: input })

/** Daftarkan akun baru; response memuat kode recovery sekali tampil. */
export const signUp = (input: SignInInput): Promise<SignUpResult> =>
  request('/auth/sign-up', { method: 'POST', body: input })

/** Ambil profil pengguna sekaligus memvalidasi token. */
export const me = (): Promise<User> => request('/auth/me')

/** Ubah kata sandi pengguna yang sedang masuk. */
export const changePassword = (input: {
  currentPassword: string
  newPassword: string
  confirmPassword: string
}): Promise<void> => request('/auth/password', { method: 'PATCH', body: input })

/** Buat ulang kode recovery setelah verifikasi kata sandi saat ini. */
export const regenerateRecoveryCode = (input: {
  currentPassword: string
}): Promise<{ recoveryCode: string }> =>
  request('/auth/recovery-code', { method: 'POST', body: input })
