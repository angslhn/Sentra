import Badge from '@/components/ui/Badge'
import { displayValue, formatNumber } from '@/helpers/format'
import {
  channelDirectionLabel,
  channelKindLabel,
  formatChannelName,
  formatChannelValueLabel,
  isOverridableStatusKey,
} from '@/helpers/labels'
import { readChannelNumber } from '@/helpers/telemetry'

import Sparkline from './Sparkline'

import type { ReactElement } from 'react'
import type { Channel, DeviceState, TelemetryPoint } from '@/@types/api'

export type ChannelTileProps = {
  channel: Channel
  state: DeviceState | undefined
  value: unknown
  history: TelemetryPoint[]
  busy: boolean
  disabled: boolean
  onToggle: (channel: Channel, next: boolean) => void
  onPress: (channel: Channel) => void
  onSetStatus: (channel: Channel, value: string) => void
}

/** Satu channel perangkat sebagai widget sesuai konfigurasinya. */
const ChannelTile = ({
  channel,
  state,
  value,
  history,
  busy,
  disabled,
  onToggle,
  onPress,
  onSetStatus,
}: ChannelTileProps): ReactElement => {
  const current = value !== undefined ? value : state?.reported_value
  const reported = state?.reported_value
  const desired = state?.desired_value
  const pending = desired !== undefined && desired !== null && desired !== reported

  const currentText = (raw: unknown): string =>
    typeof raw === 'string'
      ? formatChannelValueLabel(channel.key, raw)
      : displayValue(raw)

  const series = history
    .map((point: TelemetryPoint): number | undefined =>
      readChannelNumber(point.channels?.[channel.channel]),
    )
    .filter((item: number | undefined): item is number => item !== undefined)
    .reverse()

  const gaugePercent = (): number | null => {
    if (typeof current !== 'number') return null
    if (channel.min_value === null || channel.max_value === null) return null
    if (channel.max_value <= channel.min_value) return null

    const ratio = (current - channel.min_value) / (channel.max_value - channel.min_value)

    return Math.min(Math.max(ratio * 100, 0), 100)
  }

  // Saat command belum di-ack, posisi saklar mengikuti keinginan dashboard agar
  // pengguna melihat perubahan langsung; nilai laporan perangkat tetap dipakai
  // setelah perangkat mengonfirmasi.
  const switchValue = pending ? desired === true : current === true

  return (
    <article className="channel-tile">
      <header className="channel-head">
        <div className="channel-title">
          <span className="channel-name">
            <span className="channel-code">{channel.channel}</span>
            <span className="channel-separator"> - </span>
            {formatChannelName(channel.key)}
          </span>
        </div>
        <Badge tone="neutral">{channelKindLabel[channel.kind]}</Badge>
      </header>

      {channel.kind === 'sensor' && (
        <>
          <div className="channel-value">
            {typeof current === 'number' ? formatNumber(current) : '—'}
            {channel.unit !== null && <span className="channel-unit">{channel.unit}</span>}
          </div>

          {channel.widget === 'gauge' && gaugePercent() !== null && (
            <div className="gauge" aria-hidden="true">
              <span style={{ width: `${gaugePercent() ?? 0}%` }} />
            </div>
          )}

          {channel.widget === 'line_chart' && <Sparkline values={series} />}

          <p className="channel-sub">
            Maks {channel.max_value === null ? '—' : formatNumber(channel.max_value)}
            {channel.unit !== null ? ` ${channel.unit}` : ''}
          </p>
        </>
      )}

      {channel.kind === 'actuator' && (
        <div className="channel-action">
          {pending && (
            <p className="channel-sub">Target {displayValue(desired)} · menunggu perangkat</p>
          )}

          <button
            type="button"
            className={`switch ${switchValue ? 'switch-on' : ''}`}
            onClick={(): void => onToggle(channel, !switchValue)}
            disabled={disabled || busy}
            aria-pressed={switchValue}
          >
            <span className="switch-track" aria-hidden="true">
              <span className="switch-knob" />
            </span>
            <span className="switch-text">
              {switchValue ? (channel.true_label ?? 'Nyala') : (channel.false_label ?? 'Mati')}
            </span>
          </button>
        </div>
      )}

      {channel.kind === 'event' && (
        <>
          <div className="channel-value channel-value-sm">{currentText(current)}</div>

          {channel.direction !== null && (
            <p className="channel-sub">{channelDirectionLabel[channel.direction]}</p>
          )}

          {channel.direction !== null && channel.direction !== 'in' && (
            <div className="channel-action">
              <button
                type="button"
                className="btn btn-primary btn-block"
                onClick={(): void => onPress(channel)}
                disabled={disabled || busy}
              >
                {busy ? 'Mengirim…' : (channel.true_label ?? 'Tekan')}
              </button>
            </div>
          )}
        </>
      )}

      {channel.kind === 'status' && (
        <>
          <div className="channel-value channel-value-sm">{currentText(current)}</div>

          {isOverridableStatusKey(channel.key) && (channel.enum_values ?? []).length > 0 ? (
            <div className="channel-action">
              <div className="status-options" role="group" aria-label="Paksa status">
                {(channel.enum_values ?? []).map(
                  (option: string): ReactElement => (
                    <button
                      key={option}
                      type="button"
                      className={`btn btn-sm ${current === option ? 'btn-primary' : 'btn-subtle'}`}
                      onClick={(): void => onSetStatus(channel, option)}
                      disabled={disabled || busy}
                      aria-pressed={current === option}
                    >
                      {formatChannelValueLabel(channel.key, option)}
                    </button>
                  ),
                )}
              </div>
              <p className="channel-sub">Override manual, lalu otomatis kembali.</p>
            </div>
          ) : (
            <p className="channel-sub">Status terakhir</p>
          )}
        </>
      )}
    </article>
  )
}

export default ChannelTile
