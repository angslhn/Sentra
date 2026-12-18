import { useCallback, useEffect, useRef, useState } from 'react'

/** Satu alternatif hasil pengenalan suara. */
type SpeechAlternative = {
  transcript?: string
}

/** Satu hasil pengenalan suara (parsial atau final). */
type SpeechResult = {
  isFinal: boolean
  [index: number]: SpeechAlternative | undefined
}

/** Event hasil Web Speech API yang hanya mengambil properti yang dipakai. */
type SpeechResultEvent = {
  results?: ArrayLike<SpeechResult>
}

/** Event error Web Speech API. */
type SpeechErrorEvent = {
  error?: string
}

/** Antarmuka minimal SpeechRecognition yang dipakai hook. */
type SpeechRecognitionLike = {
  continuous: boolean
  interimResults: boolean
  lang: string
  onresult: ((event: SpeechResultEvent) => void) | null
  onerror: ((event: SpeechErrorEvent) => void) | null
  onend: (() => void) | null
  start: () => void
  stop: () => void
  abort: () => void
}

/** Konstruktor SpeechRecognition atau varian prefiks webkit. */
type SpeechRecognitionConstructor = new () => SpeechRecognitionLike

export type UseSpeechRecognitionResult = {
  supported: boolean
  listening: boolean
  interim: string
  error: string | null
  start: () => void
  stop: () => void
  clearError: () => void
}

/**
 * Mengambil konstruktor SpeechRecognition dari browser. Pengenalan suara
 * merupakan fitur opsional; bila tidak tersedia, pemanggil tetap menampilkan
 * input teks sebagai cadangan.
 *
 * @returns konstruktor, atau `null` bila browser tidak mendukung.
 */
const getSpeechRecognition = (): SpeechRecognitionConstructor | null => {
  if (typeof window === 'undefined') return null

  const candidate = window as unknown as Record<string, unknown>
  const ctor = candidate['SpeechRecognition'] ?? candidate['webkitSpeechRecognition']

  return typeof ctor === 'function' ? (ctor as SpeechRecognitionConstructor) : null
}

/**
 * Menerjemahkan kode error Web Speech API menjadi pesan yang bisa ditampilkan.
 *
 * @param code - kode error dari event.
 * @returns pesan berbahasa Indonesia.
 */
const speechErrorMessage = (code?: string): string => {
  switch (code) {
    case 'not-allowed':
    case 'service-not-allowed':
      return 'Izin mikrofon ditolak. Aktifkan izin mikrofon browser lalu coba lagi.'
    case 'no-speech':
      return 'Tidak ada suara terdeteksi. Coba bicara lebih dekat ke mikrofon.'
    case 'audio-capture':
      return 'Mikrofon tidak ditemukan pada perangkat ini.'
    case 'network':
      return 'Layanan pengenalan suara sedang tidak tersedia.'
    case 'aborted':
      return ''
    default:
      return 'Input suara gagal. Coba lagi atau ketik pesan.'
  }
}

/**
 * Hook pengenalan suara berbasis Web Speech API untuk mengisi teks percakapan.
 * Hasil final dikirim ke `onFinalTranscript`; hasil sementara diperbarui agar
 * pengguna melihat teks yang sedang dikenali.
 *
 * @param lang - kode bahasa pengenalan, mis. `id-ID`.
 * @param onFinalTranscript - dipanggil dengan teks final setiap selesai satu ucapan.
 * @returns status dukungan, listening, teks sementara, error, dan kontrol mulai/stop.
 */
export const useSpeechRecognition = (
  lang: string,
  onFinalTranscript: (text: string) => void,
): UseSpeechRecognitionResult => {
  const [supported] = useState<boolean>((): boolean => getSpeechRecognition() !== null)
  const [listening, setListening] = useState(false)
  const [interim, setInterim] = useState('')
  const [error, setError] = useState<string | null>(null)
  const recognitionRef = useRef<SpeechRecognitionLike | null>(null)
  const callbackRef = useRef(onFinalTranscript)

  useEffect((): void => {
    callbackRef.current = onFinalTranscript
  }, [onFinalTranscript])

  const stop = useCallback((): void => {
    recognitionRef.current?.stop()
  }, [])

  const clearError = useCallback((): void => {
    setError(null)
  }, [])

  const start = useCallback((): void => {
    if (recognitionRef.current !== null) return

    const Ctor = getSpeechRecognition()

    if (Ctor === null) {
      setError('Browser ini tidak mendukung input suara.')
      return
    }

    setError(null)
    setInterim('')

    const recognition = new Ctor()
    recognition.lang = lang
    recognition.continuous = false
    recognition.interimResults = true

    recognition.onresult = (event: SpeechResultEvent): void => {
      let finalText = ''
      let interimText = ''
      const results = event.results

      if (results !== undefined) {
        for (let index = 0; index < results.length; index += 1) {
          const result = results[index]

          if (result === undefined) continue

          const transcript = result[0]?.transcript?.trim() ?? ''

          if (transcript.length === 0) continue

          if (result.isFinal) {
            finalText = finalText.length > 0 ? `${finalText} ${transcript}` : transcript
          } else {
            interimText = interimText.length > 0 ? `${interimText} ${transcript}` : transcript
          }
        }
      }

      setInterim(interimText)

      if (finalText.length > 0) callbackRef.current(finalText)
    }

    recognition.onerror = (event: SpeechErrorEvent): void => {
      const message = speechErrorMessage(event.error)

      if (message.length > 0) setError(message)
    }

    recognition.onend = (): void => {
      recognitionRef.current = null
      setListening(false)
      setInterim('')
    }

    recognitionRef.current = recognition
    setListening(true)

    try {
      recognition.start()
    } catch {
      recognitionRef.current = null
      setListening(false)
      setError('Tidak dapat memulai input suara. Coba lagi.')
    }
  }, [lang])

  useEffect((): (() => void) => {
    return (): void => {
      recognitionRef.current?.abort()
      recognitionRef.current = null
    }
  }, [])

  return { supported, listening, interim, error, start, stop, clearError }
}

export default useSpeechRecognition
