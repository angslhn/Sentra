import { env } from '@/config/env'
import { tokenStorage } from '@/lib/token'

/** Error response API yang membawa status HTTP dan judul dari server. */
export class ApiError extends Error {
  readonly status: number
  readonly title: string

  constructor(status: number, title: string, message: string) {
    super(message)
    this.name = 'ApiError'
    this.status = status
    this.title = title
  }
}

type RequestMethod = 'GET' | 'POST' | 'PATCH' | 'DELETE'

type RequestOptions = {
  method?: RequestMethod
  body?: unknown
  signal?: AbortSignal
}

/**
 * Memanggil API dan mengembalikan isi `data` dari amplop response. Semua
 * kegagalan HTTP diubah menjadi `ApiError` supaya pemanggil cukup menangkap
 * satu tipe error.
 */
export const request = async <TData>(
  path: string,
  options: RequestOptions = {},
): Promise<TData> => {
  const headers: Record<string, string> = { Accept: 'application/json' }

  if (options.body !== undefined) headers['Content-Type'] = 'application/json'

  const token = tokenStorage.get()

  if (token !== null) headers['Authorization'] = `Bearer ${token}`

  const response = await fetch(`${env.apiBaseUrl}${path}`, {
    method: options.method ?? 'GET',
    headers,
    ...(options.body === undefined ? {} : { body: JSON.stringify(options.body) }),
    ...(options.signal === undefined ? {} : { signal: options.signal }),
  })

  const text = await response.text()
  let payload: unknown

  if (text.length > 0) {
    try {
      payload = JSON.parse(text) as unknown
    } catch {
      payload = undefined
    }
  }

  if (!response.ok) {
    const record =
      typeof payload === 'object' && payload !== null
        ? (payload as Record<string, unknown>)
        : {}

    const title = typeof record['title'] === 'string' ? record['title'] : 'Permintaan Gagal'
    const message =
      typeof record['message'] === 'string'
        ? record['message']
        : `Permintaan gagal (${response.status}).`

    throw new ApiError(response.status, title, message)
  }

  if (typeof payload !== 'object' || payload === null || !('data' in payload)) {
    return undefined as TData
  }

  return (payload as { data: TData }).data
}
