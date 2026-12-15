import Badge from '@/components/ui/Badge'
import { displayValue, formatDateTime } from '@/helpers/format'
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

/** Daftar perintah terakhir perangkat beserta status pengirimannya. */
const CommandList = ({ commands }: { commands: Command[] }): ReactElement => {
  if (commands.length === 0) {
    return <p className="muted">Belum ada perintah untuk perangkat ini.</p>
  }

  return (
    <div className="table-wrap">
      <table className="data command-table">
        <thead>
          <tr>
            <th>Waktu</th>
            <th>Tipe</th>
            <th>Parameter</th>
            <th>Status</th>
          </tr>
        </thead>
        <tbody>
          {commands.map(
            (command): ReactElement => (
              <tr key={command.id}>
                <td className="nowrap">{formatDateTime(command.created_at)}</td>
                <td>{commandTypeLabel[command.type]}</td>
                <td className="mono">{summarizeParams(command.params)}</td>
                <td>
                  <Badge tone={statusTone[command.status]}>
                    {commandStatusLabel[command.status]}
                  </Badge>
                </td>
              </tr>
            ),
          )}
        </tbody>
      </table>
    </div>
  )
}

export default CommandList
