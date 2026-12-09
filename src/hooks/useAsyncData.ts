import { useCallback, useEffect, useRef, useState } from 'react'

import { toErrorMessage } from '@/helpers/apiError'

export type AsyncDataState<T> = {
  data: T | null
  loading: boolean
  error: string | null
  reload: () => void
}

export type AsyncDataOptions = {
  /** Interval penyegaran otomatis dalam milidetik; kosong berarti tanpa polling. */
  intervalMs?: number
}

/**
 * Memuat data asinkron saat `key` berubah, dengan opsi polling.
 *
 * `key` menggantikan array dependensi: masukkan semua nilai yang membuat data
 * harus diambil ulang (mis. `deviceId`). Data lama tetap ditampilkan selama
 * penyegaran agar layar tidak berkedip.
 *
 * @param loader - fungsi pengambil data.
 * @param key - penanda versi data; berubah berarti ambil ulang.
 * @param options - opsi polling.
 * @returns state data, loading, error, dan fungsi reload.
 */
export const useAsyncData = <T>(
  loader: () => Promise<T>,
  key = '',
  options: AsyncDataOptions = {},
): AsyncDataState<T> => {
  const { intervalMs } = options
  const loaderRef = useRef(loader)

  const [data, setData] = useState<T | null>(null)
  const [loading, setLoading] = useState(true)
  const [error, setError] = useState<string | null>(null)
  const [version, setVersion] = useState(0)

  // Simpan loader terbaru lebih dulu supaya efek pengambilan data di bawah
  // selalu memanggil fungsi dari render terkini tanpa memicu pengambilan ulang.
  useEffect((): void => {
    loaderRef.current = loader
  }, [loader])

  const reload = useCallback((): void => {
    setVersion((current: number): number => current + 1)
  }, [])

  useEffect((): (() => void) => {
    let cancelled = false

    const execute = async (showLoading: boolean): Promise<void> => {
      if (showLoading) setLoading(true)

      try {
        const value = await loaderRef.current()

        if (cancelled) return

        setData(value)
        setError(null)
      } catch (err: unknown) {
        if (!cancelled) setError(toErrorMessage(err, 'Tidak dapat memuat data.'))
      } finally {
        if (!cancelled) setLoading(false)
      }
    }

    void execute(true)

    const timer =
      intervalMs === undefined
        ? undefined
        : window.setInterval((): void => {
            void execute(false)
          }, intervalMs)

    return (): void => {
      cancelled = true

      if (timer !== undefined) window.clearInterval(timer)
    }
  }, [key, intervalMs, version])

  return { data, loading, error, reload }
}

export default useAsyncData
