import { useCallback, useEffect, useState } from 'react'

import LineChart from '@/components/element/LineChart'
import Alert from '@/components/ui/Alert'
import Badge from '@/components/ui/Badge'
import Button from '@/components/ui/Button'
import EmptyState from '@/components/ui/EmptyState'
import SectionCard from '@/components/ui/SectionCard'
import Select from '@/components/ui/Select'
import Spinner from '@/components/ui/Spinner'
import { toErrorMessage } from '@/helpers/apiError'
import { formatNumber } from '@/helpers/format'
import { formatChannelName } from '@/helpers/labels'
import { DEFAULT_RANGE_ID, findPreset, presetRange } from '@/helpers/range'
import { summarizeSeries, toSeries } from '@/helpers/telemetry'
import * as TelemetryService from '@/services/telemetry'

import RangePicker from './RangePicker'

import type { ReactElement } from 'react'
import type { Channel, TelemetryPoint } from '@/@types/api'

export type HistoryPanelProps = {
  deviceId: string
  channels: Channel[]
  /** Berubah setiap telemetri baru masuk; memicu penyegaran grafik. */
  refreshKey: number
}

type HistoryState = {
  loading: boolean
  error: string | null
  points: TelemetryPoint[]
}

// Jarak mobil hanya dipakai untuk otomasi buka/tutup gerbang, sehingga tidak
// perlu memenuhi pilihan grafik riwayat.
const HISTORY_HIDDEN_KEYS = new Set(['jarak_mobil'])

/** Panel grafik riwayat telemetri untuk channel sensor bertipe angka. */
const HistoryPanel = ({ deviceId, channels, refreshKey }: HistoryPanelProps): ReactElement => {
  const numericChannels = channels.filter(
    (channel): boolean =>
      channel.kind === 'sensor' &&
      channel.data_type === 'number' &&
      !HISTORY_HIDDEN_KEYS.has(channel.key),
  )

  const [channel, setChannel] = useState<string>(numericChannels[0]?.channel ?? '')
  const [rangeId, setRangeId] = useState<string>(DEFAULT_RANGE_ID)
  const [manualRefresh, setManualRefresh] = useState(0)
  const [state, setState] = useState<HistoryState>({
    loading: true,
    error: null,
    points: [],
  })

  // Channel terpilih bisa hilang setelah konfigurasi diubah di Pengaturan, jadi
  // pilihan yang tidak lagi valid selalu jatuh ke channel angka pertama.
  const activeChannel = numericChannels.some(
    (item: Channel): boolean => item.channel === channel,
  )
    ? channel
    : (numericChannels[0]?.channel ?? '')

  const selected = numericChannels.find(
    (item: Channel): boolean => item.channel === activeChannel,
  )

  const reload = useCallback((): void => {
    setManualRefresh((current: number): number => current + 1)
  }, [])

  useEffect((): (() => void) | undefined => {
    if (activeChannel === '') return undefined

    let cancelled = false

    const run = async (): Promise<void> => {
      setState((current: HistoryState): HistoryState => ({ ...current, loading: true }))

      try {
        const range = presetRange(findPreset(rangeId))
        const points = await TelemetryService.loadHistoryRange(deviceId, activeChannel, range)

        if (cancelled) return

        setState({ loading: false, error: null, points })
      } catch (err: unknown) {
        if (cancelled) return

        setState({
          loading: false,
          error: toErrorMessage(err, 'Tidak dapat memuat riwayat telemetri.'),
          points: [],
        })
      }
    }

    void run()

    return (): void => {
      cancelled = true
    }
  }, [deviceId, activeChannel, rangeId, refreshKey, manualRefresh])

  const { loading, error, points } = state
  const series = toSeries(points, activeChannel)
  const summary = summarizeSeries(series)

  if (numericChannels.length === 0) {
    return (
      <SectionCard
        title="Riwayat telemetri"
        description="Grafik tersedia untuk channel sensor bertipe angka."
      >
        <EmptyState
          title="Belum ada channel sensor angka"
          description="Tambahkan channel sensor dengan tipe data angka di Pengaturan untuk melihat grafik riwayat."
        />
      </SectionCard>
    )
  }

  const unit = selected?.unit ?? null

  return (
    <SectionCard
      title="Riwayat telemetri"
      description="Grafik nilai channel sensor pada rentang waktu yang dipilih."
      actions={
        <Badge tone={loading ? 'info' : 'neutral'}>
          {loading ? 'Memuat…' : `${series.length} titik`}
        </Badge>
      }
    >
      <div className="history-toolbar">
        <div className="history-field">
          <span>Channel</span>
          <Select
            aria-label="Channel"
            value={activeChannel}
            onChange={setChannel}
            placeholder="Pilih channel"
            options={numericChannels.map((item) => ({
              value: item.channel,
              label: `${item.channel} - ${formatChannelName(item.key)}${item.unit !== null ? ` (${item.unit})` : ''}`,
            }))}
          />
        </div>

        <RangePicker value={rangeId} onChange={setRangeId} disabled={loading} />

        <Button
          variant="ghost"
          size="sm"
          onClick={reload}
          disabled={loading}
          className="history-refresh"
        >
          Muat ulang
        </Button>
      </div>

      {error !== null && <Alert tone="error">{error}</Alert>}

      {loading && points.length === 0 ? (
        <div className="chart-loading">
          <Spinner />
        </div>
      ) : (
        <LineChart series={series} unit={unit} />
      )}

      {summary !== null && (
        <dl className="chart-summary">
          <div>
            <dt>Terakhir</dt>
            <dd>
              {formatNumber(summary.last)}
              {unit !== null ? ` ${unit}` : ''}
            </dd>
          </div>
          <div>
            <dt>Minimum</dt>
            <dd>
              {formatNumber(summary.min)}
              {unit !== null ? ` ${unit}` : ''}
            </dd>
          </div>
          <div>
            <dt>Maksimum</dt>
            <dd>
              {formatNumber(summary.max)}
              {unit !== null ? ` ${unit}` : ''}
            </dd>
          </div>
          <div>
            <dt>Rata-rata</dt>
            <dd>
              {formatNumber(summary.avg)}
              {unit !== null ? ` ${unit}` : ''}
            </dd>
          </div>
        </dl>
      )}
    </SectionCard>
  )
}

export default HistoryPanel
