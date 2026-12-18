import { request } from '@/lib/http'

import type {
  ChatConfirmResult,
  ChatConversation,
  ChatMessage,
  ChatSendResult,
} from '@/@types/api'

/** Ambil daftar percakapan chatbot milik pengguna. */
export const listConversations = (): Promise<ChatConversation[]> =>
  request('/chat/conversations')

/** Buat percakapan chatbot baru. */
export const createConversation = (): Promise<ChatConversation> =>
  request('/chat/conversations', { method: 'POST' })

/** Hapus satu percakapan beserta pesan dan aksinya. */
export const deleteConversation = (conversationId: string): Promise<void> =>
  request(`/chat/conversations/${conversationId}`, { method: 'DELETE' })

/** Hapus seluruh riwayat percakapan milik pengguna. */
export const deleteAllConversations = (): Promise<{ deleted_count: number }> =>
  request('/chat/conversations', { method: 'DELETE' })

/** Ambil seluruh pesan dan aksi dalam satu percakapan. */
export const listMessages = (conversationId: string): Promise<ChatMessage[]> =>
  request(`/chat/conversations/${conversationId}/messages`)

/** Kirim pesan pengguna ke asisten AI. */
export const sendMessage = (conversationId: string, text: string): Promise<ChatSendResult> =>
  request(`/chat/conversations/${conversationId}/messages`, {
    method: 'POST',
    body: { text },
  })

/** Konfirmasi dan kirim seluruh aksi usulan pada satu pesan asisten. */
export const confirmActions = (
  conversationId: string,
  messageId: string,
): Promise<ChatConfirmResult> =>
  request(`/chat/conversations/${conversationId}/messages/${messageId}/confirm`, {
    method: 'POST',
  })

/** Batalkan seluruh aksi usulan pada satu pesan asisten. */
export const cancelActions = (conversationId: string, messageId: string): Promise<ChatMessage> =>
  request(`/chat/conversations/${conversationId}/messages/${messageId}/cancel`, {
    method: 'POST',
  })
