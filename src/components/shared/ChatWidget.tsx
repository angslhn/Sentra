import { useCallback, useEffect, useRef, useState } from 'react'

import {
  BackIcon,
  ChatIcon,
  CloseIcon,
  HistoryIcon,
  MicIcon,
  TrashIcon,
} from '@/components/element/Icons'
import Alert from '@/components/ui/Alert'
import Button from '@/components/ui/Button'
import Spinner from '@/components/ui/Spinner'
import { toErrorMessage } from '@/helpers/apiError'
import { formatRelativeTime } from '@/helpers/format'
import { useSpeechRecognition } from '@/hooks/useSpeechRecognition'
import * as ChatApi from '@/services/chat'

import ChatActionCard from './ChatActionCard'
import ConfirmDialog from './ConfirmDialog'

import type { FormEvent, KeyboardEvent, ReactElement } from 'react'
import type { ChatConversation, ChatMessage } from '@/@types/api'

type ChatView = 'chat' | 'history'

type ChatMessageRowProps = {
  message: ChatMessage
  busy: boolean
  resolving: boolean
  onConfirm: (messageId: string) => void
  onCancel: (messageId: string) => void
}

/**
 * Satu gelembung percakapan. Pesan asisten yang membawa usulan aksi
 * menampilkan kartu aksi beserta tombol konfirmasi/batal.
 */
const ChatMessageRow = ({
  message,
  busy,
  resolving,
  onConfirm,
  onCancel,
}: ChatMessageRowProps): ReactElement => {
  const isUser = message.role === 'user'
  const hasProposed = message.actions.some((action): boolean => action.status === 'proposed')

  return (
    <div className={`chat-row ${isUser ? 'chat-row-user' : 'chat-row-assistant'}`}>
      <div className="chat-bubble">{message.content}</div>
      {message.actions.length > 0 && (
        <div className="chat-actions">
          {message.actions.map(
            (action): ReactElement => <ChatActionCard key={action.id} action={action} />,
          )}
          {hasProposed && (
            <div className="chat-action-buttons">
              <Button
                variant="ghost"
                size="sm"
                onClick={(): void => onCancel(message.id)}
                disabled={busy}
              >
                Batal
              </Button>
              <Button
                variant="primary"
                size="sm"
                onClick={(): void => onConfirm(message.id)}
                disabled={busy}
              >
                {resolving ? 'Memproses…' : 'Konfirmasi & Kirim'}
              </Button>
            </div>
          )}
        </div>
      )}
      <span className="chat-time">{formatRelativeTime(message.created_at)}</span>
    </div>
  )
}

/**
 * Widget asisten global: input suara Web Speech API dengan cadangan teks,
 * riwayat percakapan, serta konfirmasi eksplisit sebelum aksi aktuator
 * dikirim ke perangkat.
 */
const ChatWidget = (): ReactElement => {
  const [open, setOpen] = useState(false)
  const [view, setView] = useState<ChatView>('chat')
  const [initialLoaded, setInitialLoaded] = useState(false)
  const [conversations, setConversations] = useState<ChatConversation[]>([])
  const [conversationId, setConversationId] = useState<string | null>(null)
  const [messages, setMessages] = useState<ChatMessage[]>([])
  const [input, setInput] = useState('')
  const [loadingMessages, setLoadingMessages] = useState(false)
  const [loadingHistory, setLoadingHistory] = useState(false)
  const [sending, setSending] = useState(false)
  const [resolvingMessageId, setResolvingMessageId] = useState<string | null>(null)
  const [deleteTarget, setDeleteTarget] = useState<ChatConversation | 'all' | null>(null)
  const [deleting, setDeleting] = useState(false)
  const [error, setError] = useState<string | null>(null)
  const [notice, setNotice] = useState<string | null>(null)
  const scrollAnchorRef = useRef<HTMLDivElement | null>(null)

  const handleFinalTranscript = useCallback((text: string): void => {
    setInput((current: string): string => {
      const trimmed = current.trim()
      return trimmed.length > 0 ? `${trimmed} ${text}` : text
    })
  }, [])

  const {
    supported: speechSupported,
    listening,
    interim,
    error: speechError,
    start: startSpeech,
    stop: stopSpeech,
    clearError: clearSpeechError,
  } = useSpeechRecognition('id-ID', handleFinalTranscript)

  useEffect((): void => {
    if (!open) return

    scrollAnchorRef.current?.scrollIntoView({ block: 'end' })
  }, [open, messages, sending])

  useEffect((): (() => void) | undefined => {
    if (!open || initialLoaded) return undefined

    let cancelled = false

    const loadInitial = async (): Promise<void> => {
      setLoadingMessages(true)
      setError(null)

      try {
        const list = await ChatApi.listConversations()

        if (cancelled) return

        setConversations(list)

        const latest = list[0]

        if (latest !== undefined) {
          setConversationId(latest.id)
          const history = await ChatApi.listMessages(latest.id)

          if (cancelled) return

          setMessages(history)
        }
      } catch (err: unknown) {
        if (!cancelled) setError(toErrorMessage(err, 'Tidak dapat memuat riwayat percakapan.'))
      } finally {
        if (!cancelled) {
          setLoadingMessages(false)
          setInitialLoaded(true)
        }
      }
    }

    void loadInitial()

    return (): void => {
      cancelled = true
    }
  }, [open, initialLoaded])

  const handleClose = (): void => {
    stopSpeech()
    clearSpeechError()
    setOpen(false)
  }

  const handleNewChat = (): void => {
    stopSpeech()
    clearSpeechError()
    setConversationId(null)
    setMessages([])
    setInput('')
    setError(null)
    setNotice(null)
    setView('chat')
  }

  const handleShowHistory = (): void => {
    stopSpeech()
    clearSpeechError()
    setView('history')
    setError(null)
    setNotice(null)
    setLoadingHistory(true)

    void ChatApi.listConversations()
      .then((list): void => setConversations(list))
      .catch((err: unknown): void => {
        setError(toErrorMessage(err, 'Tidak dapat memuat daftar percakapan.'))
      })
      .finally((): void => setLoadingHistory(false))
  }

  const handleSelectConversation = async (id: string): Promise<void> => {
    stopSpeech()
    clearSpeechError()
    setView('chat')
    setConversationId(id)
    setLoadingMessages(true)
    setError(null)
    setNotice(null)

    try {
      const history = await ChatApi.listMessages(id)
      setMessages(history)
      setInput('')
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Tidak dapat memuat percakapan.'))
    } finally {
      setLoadingMessages(false)
    }
  }

  const handleRequestDelete = (target: ChatConversation | 'all'): void => {
    setError(null)
    setNotice(null)
    setDeleteTarget(target)
  }

  const handleCancelDelete = (): void => {
    if (deleting) return
    setDeleteTarget(null)
  }

  const handleConfirmDelete = async (): Promise<void> => {
    if (deleteTarget === null || deleting) return

    setDeleting(true)
    setError(null)
    setNotice(null)

    try {
      if (deleteTarget === 'all') {
        await ChatApi.deleteAllConversations()
        setConversations([])
        setConversationId(null)
        setMessages([])
        setNotice('Semua riwayat percakapan berhasil dihapus.')
      } else {
        const targetId = deleteTarget.id

        await ChatApi.deleteConversation(targetId)
        setConversations((current: ChatConversation[]): ChatConversation[] =>
          current.filter((item: ChatConversation): boolean => item.id !== targetId),
        )

        if (conversationId === targetId) {
          setConversationId(null)
          setMessages([])
        }

        setNotice('Percakapan berhasil dihapus.')
      }
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Gagal menghapus riwayat percakapan.'))
    } finally {
      setDeleting(false)
      setDeleteTarget(null)
    }
  }

  const handleSend = async (): Promise<void> => {
    const text = input.trim()

    if (text.length === 0 || sending) return

    stopSpeech()
    clearSpeechError()
    setSending(true)
    setError(null)
    setNotice(null)

    try {
      let activeConversationId = conversationId

      if (activeConversationId === null) {
        const created = await ChatApi.createConversation()
        activeConversationId = created.id
        setConversationId(created.id)
      }

      const result = await ChatApi.sendMessage(activeConversationId, text)

      setMessages((current: ChatMessage[]): ChatMessage[] => [
        ...current,
        result.user_message,
        result.assistant_message,
      ])
      setInput('')

      try {
        const list = await ChatApi.listConversations()
        setConversations(list)
      } catch {
        // Daftar riwayat dimuat ulang saat panel riwayat dibuka.
      }
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Gagal mengirim pesan ke asisten.'))
    } finally {
      setSending(false)
    }
  }

  const handleConfirm = async (messageId: string): Promise<void> => {
    if (conversationId === null || resolvingMessageId !== null) return

    setResolvingMessageId(messageId)
    setError(null)
    setNotice(null)

    try {
      const result = await ChatApi.confirmActions(conversationId, messageId)

      setMessages((current: ChatMessage[]): ChatMessage[] =>
        current.map((message: ChatMessage): ChatMessage =>
          message.id === messageId ? result.message : message,
        ),
      )

      if (result.failed_count > 0) {
        setError(
          `${result.confirmed_count} perintah terkirim, ${result.failed_count} gagal. Periksa status aksi.`,
        )
      } else {
        setNotice(`${result.confirmed_count} perintah masuk antrean perangkat.`)
      }
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Gagal mengonfirmasi aksi.'))
    } finally {
      setResolvingMessageId(null)
    }
  }

  const handleCancel = async (messageId: string): Promise<void> => {
    if (conversationId === null || resolvingMessageId !== null) return

    setResolvingMessageId(messageId)
    setError(null)
    setNotice(null)

    try {
      const updated = await ChatApi.cancelActions(conversationId, messageId)

      setMessages((current: ChatMessage[]): ChatMessage[] =>
        current.map((message: ChatMessage): ChatMessage =>
          message.id === messageId ? updated : message,
        ),
      )
      setNotice('Aksi dibatalkan; tidak ada perintah yang dikirim.')
    } catch (err: unknown) {
      setError(toErrorMessage(err, 'Gagal membatalkan aksi.'))
    } finally {
      setResolvingMessageId(null)
    }
  }

  const handleSubmit = (event: FormEvent<HTMLFormElement>): void => {
    event.preventDefault()
    void handleSend()
  }

  const handleKeyDown = (event: KeyboardEvent<HTMLTextAreaElement>): void => {
    if (event.key === 'Enter' && !event.shiftKey) {
      event.preventDefault()
      void handleSend()
    }
  }

  const toggleOpen = (): void => {
    if (open) {
      handleClose()
      return
    }

    clearSpeechError()
    setOpen(true)
  }

  return (
    <>
      <button
        type="button"
        className="chat-fab"
        aria-label={open ? 'Tutup asisten' : 'Buka asisten'}
        aria-expanded={open}
        onClick={toggleOpen}
      >
        {open ? <CloseIcon /> : <ChatIcon />}
      </button>

      {open && (
        <section className="chat-panel" role="dialog" aria-label="Asisten Sentra">
          <header className="chat-header">
            <div className="chat-title">
              {view === 'history' ? (
                <>
                  <Button
                    variant="ghost"
                    size="sm"
                    onClick={(): void => setView('chat')}
                    aria-label="Kembali ke percakapan"
                  >
                    <BackIcon />
                  </Button>
                  <div>
                    <strong>Riwayat</strong>
                    <small>Pilih percakapan</small>
                  </div>
                </>
              ) : (
                <>
                  <span className="chat-avatar">
                    <MicIcon />
                  </span>
                  <div>
                    <strong>Asisten</strong>
                    <small>Tanya atau kendalikan perangkat</small>
                  </div>
                </>
              )}
            </div>

            <div className="chat-header-actions">
              {view === 'chat' && (
                <>
                  <Button
                    variant="ghost"
                    size="sm"
                    onClick={handleShowHistory}
                    aria-label="Lihat riwayat percakapan"
                  >
                    <HistoryIcon />
                  </Button>
                  <Button
                    variant="ghost"
                    size="sm"
                    onClick={handleNewChat}
                    disabled={sending || loadingMessages}
                  >
                    Baru
                  </Button>
                </>
              )}
              {view === 'history' && conversations.length > 0 && !loadingHistory && (
                <Button
                  variant="danger"
                  size="sm"
                  onClick={(): void => handleRequestDelete('all')}
                  disabled={deleting || loadingMessages || sending}
                >
                  Hapus semua
                </Button>
              )}
              <Button
                variant="ghost"
                size="sm"
                onClick={handleClose}
                aria-label="Tutup panel asisten"
              >
                <CloseIcon />
              </Button>
            </div>
          </header>

          {view === 'chat' ? (
            <>
              <div className="chat-messages">
                {loadingMessages ? (
                  <div className="chat-loading">
                    <Spinner />
                  </div>
                ) : messages.length === 0 && !sending ? (
                  <div className="chat-empty">
                    <strong>Mulai bicara atau ketik pesan</strong>
                    <span>
                      Contoh: “Nyalakan lampu dapur” atau “Bagaimana suhu ruangan sekarang?”
                    </span>
                  </div>
                ) : (
                  messages.map(
                    (message: ChatMessage): ReactElement => (
                      <ChatMessageRow
                        key={message.id}
                        message={message}
                        busy={resolvingMessageId !== null}
                        resolving={resolvingMessageId === message.id}
                        onConfirm={(id: string): void => {
                          void handleConfirm(id)
                        }}
                        onCancel={(id: string): void => {
                          void handleCancel(id)
                        }}
                      />
                    ),
                  )
                )}

                {sending && (
                  <>
                    <div className="chat-row chat-row-user">
                      <div className="chat-bubble">{input.trim()}</div>
                    </div>
                    <div className="chat-row chat-row-assistant">
                      <div className="chat-bubble chat-typing" aria-label="Asisten sedang berpikir">
                        <span />
                        <span />
                        <span />
                      </div>
                    </div>
                  </>
                )}
                <div ref={scrollAnchorRef} />
              </div>

              <div className="chat-composer">
                {error !== null && <Alert tone="error">{error}</Alert>}
                {notice !== null && <Alert tone="success">{notice}</Alert>}
                {speechError !== null && speechError.length > 0 && error === null && (
                  <p className="chat-hint chat-hint-error" role="status">
                    {speechError}
                  </p>
                )}

                {listening && (
                  <div className="chat-listening" aria-live="polite">
                    <span className="chat-recording-dot" />
                    <span>{interim.length > 0 ? `Mendengarkan: ${interim}` : 'Mendengarkan…'}</span>
                  </div>
                )}

                <form className="chat-form" onSubmit={handleSubmit}>
                  <textarea
                    className="input chat-input"
                    value={input}
                    onChange={(event): void => setInput(event.target.value)}
                    onKeyDown={handleKeyDown}
                    maxLength={1000}
                    rows={1}
                    placeholder={listening ? 'Sedang mendengarkan…' : 'Tulis pesan…'}
                    disabled={sending}
                    aria-label="Pesan untuk asisten"
                  />

                  {speechSupported && (
                    <Button
                      variant={listening ? 'danger' : 'ghost'}
                      size="sm"
                      className={`chat-mic ${listening ? 'chat-mic-active' : ''}`}
                      onClick={listening ? stopSpeech : startSpeech}
                      disabled={sending}
                      aria-label={listening ? 'Hentikan input suara' : 'Mulai input suara'}
                      aria-pressed={listening}
                    >
                      <MicIcon />
                    </Button>
                  )}

                  <Button
                    type="submit"
                    variant="primary"
                    size="sm"
                    disabled={sending || input.trim().length === 0}
                  >
                    {sending ? 'Mengirim…' : 'Kirim'}
                  </Button>
                </form>

                {!speechSupported && (
                  <p className="chat-hint">
                    Input suara tidak tersedia di browser ini. Ketik pesan Bos untuk melanjutkan.
                  </p>
                )}
              </div>
            </>
          ) : (
            <div className="chat-history">
              {error !== null && <Alert tone="error">{error}</Alert>}
              {notice !== null && <Alert tone="success">{notice}</Alert>}
              {loadingHistory ? (
                <div className="chat-loading">
                  <Spinner />
                </div>
              ) : conversations.length === 0 ? (
                <div className="chat-empty">
                  <strong>Belum ada riwayat</strong>
                  <span>Percakapan yang sudah berisi pesan akan muncul di sini.</span>
                </div>
              ) : (
                <ul className="chat-history-list">
                  {conversations.map(
                    (conversation): ReactElement => (
                      <li key={conversation.id} className="chat-history-row">
                        <button
                          type="button"
                          className="chat-history-item"
                          onClick={(): void => {
                            void handleSelectConversation(conversation.id)
                          }}
                          disabled={loadingMessages || deleting || sending}
                        >
                          <strong>{conversation.title ?? 'Percakapan baru'}</strong>
                          <small>{formatRelativeTime(conversation.updated_at)}</small>
                        </button>
                        <button
                          type="button"
                          className="chat-history-delete"
                          onClick={(): void => handleRequestDelete(conversation)}
                          disabled={loadingMessages || deleting || sending}
                          aria-label={`Hapus percakapan ${conversation.title ?? 'Percakapan baru'}`}
                          title="Hapus percakapan"
                        >
                          <TrashIcon />
                        </button>
                      </li>
                    ),
                  )}
                </ul>
              )}
            </div>
          )}
        </section>
      )}

      <ConfirmDialog
        open={deleteTarget !== null}
        title={deleteTarget === 'all' ? 'Hapus semua riwayat?' : 'Hapus percakapan?'}
        description={
          deleteTarget === 'all'
            ? 'Seluruh riwayat percakapan asisten akan dihapus permanen dan tidak bisa dikembalikan.'
            : 'Percakapan ini beserta pesan dan usulan aksinya akan dihapus permanen. Perintah yang sudah terkirim ke perangkat tidak ikut terhapus.'
        }
        confirmLabel="Hapus"
        busy={deleting}
        onConfirm={(): void => {
          void handleConfirmDelete()
        }}
        onCancel={handleCancelDelete}
      />
    </>
  )
}

export default ChatWidget
