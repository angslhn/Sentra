import { useState } from 'react'

import { copyText } from '@/helpers/clipboard'

import type { ReactElement } from 'react'
import type { DeviceCredentials } from '@/@types/api'

export type CredentialsPanelProps = {
  credentials: DeviceCredentials
  onDismiss?: () => void
}

/** Menampilkan kredensial firmware yang hanya dikirim sekali oleh server. */
const CredentialsPanel = ({ credentials, onDismiss }: CredentialsPanelProps): ReactElement => {
  const [copied, setCopied] = useState<string | null>(null)

  const rows = [
    { key: 'device_id', label: 'Device ID', value: credentials.device_id },
    { key: 'id_dashboard', label: 'ID Dashboard', value: credentials.id_dashboard },
    {
      key: 'secret',
      label: 'Dashboard Secret Key',
      value: credentials.dashboard_secret_key,
    },
  ]

  const handleCopy = async (key: string, value: string): Promise<void> => {
    const ok = await copyText(value)

    setCopied(ok ? key : null)
  }

  const handleCopyAll = async (): Promise<void> => {
    const text = rows
      .map((row: { label: string; value: string }): string => `${row.label}: ${row.value}`)
      .join('\n')
    const ok = await copyText(text)

    setCopied(ok ? 'all' : null)
  }

  return (
    <div className="credential-panel">
      <div className="credential-head">
        <div>
          <strong>Kredensial perangkat</strong>
          <p className="help">
            Salin sekarang. Secret tidak dapat ditampilkan lagi dan hanya bisa diganti lewat
            rotasi secret.
          </p>
        </div>
        <div className="inline-actions">
          <button
            type="button"
            className="btn btn-subtle btn-sm"
            onClick={(): void => void handleCopyAll()}
          >
            {copied === 'all' ? 'Tersalin' : 'Salin semua'}
          </button>
          {onDismiss !== undefined && (
            <button type="button" className="btn btn-ghost btn-sm" onClick={onDismiss}>
              Tutup
            </button>
          )}
        </div>
      </div>

      <ul className="credential-list">
        {rows.map(
          (row): ReactElement => (
            <li key={row.key}>
              <span>{row.label}</span>
              <code className="mono">{row.value}</code>
              <button
                type="button"
                className="btn btn-ghost btn-sm"
                onClick={(): void => void handleCopy(row.key, row.value)}
              >
                {copied === row.key ? 'Tersalin' : 'Salin'}
              </button>
            </li>
          ),
        )}
      </ul>
    </div>
  )
}

export default CredentialsPanel
