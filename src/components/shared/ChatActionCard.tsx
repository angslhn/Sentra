import Badge from '@/components/ui/Badge'
import {
  chatActionStatusLabel,
  chatActionStatusTone,
  describeChatAction,
} from '@/helpers/chat'

import type { ReactElement } from 'react'
import type { ChatAction } from '@/@types/api'

export type ChatActionCardProps = {
  action: ChatAction
}

/** Kartu satu aksi usulan: perangkat, channel, nilai, dan statusnya. */
const ChatActionCard = ({ action }: ChatActionCardProps): ReactElement => {
  const lines = describeChatAction(action)

  return (
    <div className="chat-action-card">
      <div className="chat-action-head">
        <strong className="chat-action-title">{lines[0] ?? action.device_id}</strong>
        <Badge tone={chatActionStatusTone[action.status]}>
          {chatActionStatusLabel[action.status]}
        </Badge>
      </div>
      {lines.slice(1).map(
        (line: string, index: number): ReactElement => (
          <span key={`${line}-${index}`} className="chat-action-detail">
            {line}
          </span>
        ),
      )}
      {action.status === 'failed' && action.failure_reason !== null && (
        <small className="chat-action-error">{action.failure_reason}</small>
      )}
    </div>
  )
}

export default ChatActionCard
