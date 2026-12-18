import Badge from '@/components/ui/Badge'
import { displayValue, formatDateTime, formatRelativeTime } from '@/helpers/format'
import { commandStatusLabel, commandTypeLabel } from '@/helpers/labels'

import type { ReactElement } from 'react'
import type { BadgeTone } from '@/components/ui/Badge'
import type { Command, CommandStatus } from '@/@types/api'

const statusTone: Record<CommandStatus, BadgeTone> = {
  pending: 'warning',
  sent: 'info',
  done: 'success',
  failed: 'danger',
  expired: 'neutral',
}

const summarizeParams = (params: Record<string, unknown>): string => {
  const entries = Object.entries(params)

  if (entries.length === 0) return '—'

  return entries
    .map(([key, value]: [string, unknown]): string => `${key}=${displayValue(value)}`)
    .join(', ')
}

/**
 * Daftar perintah terakhir perangkat beserta status pengirimannya.
 *
 * Ditampilkan sebagai daftar bertumpuk, bukan tabel, karena kolom kanan halaman
 * detail terlalu sempit untuk empat kolom tabel. Tinggi daftar dibatasi lewat
 * CSS (`.command-list`) agar halaman tidak memanjang saat perintah menumpuk.
 */
const CommandList = ({ commands }: { commands: Command[] }): ReactElement => {
  if (commands.length === 0) {
    return <p className="muted">Belum ada perintah untuk perangkat ini.</p>
  }

  return (
    <ul className="command-list">
      {commands.map((command): ReactElement => {
        const params = summarizeParams(command.params)

        return (
          <li key={command.id} className="command-item">
            <div className="command-item-head">
              <span className="command-item-type">{commandTypeLabel[command.type]}</span>
              <Badge tone={statusTone[command.status]}>
                {commandStatusLabel[command.status]}
              </Badge>
              <time
                className="command-item-time"
                dateTime={command.created_at}
                title={formatDateTime(command.created_at)}
              >
                {formatRelativeTime(command.created_at)}
              </time>
            </div>
            <p className="command-item-params" title={params}>
              {params}
            </p>
          </li>
        )
      })}
    </ul>
  )
}

export default CommandList
