import { useMemo, useState } from 'react'

import { formatDateTime, formatNumber } from '@/helpers/format'

import type { MouseEvent, ReactElement } from 'react'
import type { SeriesPoint } from '@/helpers/telemetry'

export type LineChartProps = {
  series: SeriesPoint[]
  unit?: string | null
  height?: number
}

/** Padding internal viewBox (satuan koordinat, bukan piksel). */
const PAD = { top: 16, right: 14, bottom: 26, left: 52 }
const VIEW_W = 1000
const VIEW_H = 320
const GRID_LINES = 4

type Bounds = {
  min: number
  max: number
  span: number
}

/**
 * Menghitung batas sumbu Y dengan ruang napas 8% di atas dan bawah supaya garis
 * tidak menempel di tepi. Deret datar diberi rentang buatan agar tetap terbaca.
 *
 * @param values - nilai deret.
 * @returns batas minimum, maksimum, dan rentangnya.
 */
const computeBounds = (values: number[]): Bounds => {
  const rawMin = Math.min(...values)
  const rawMax = Math.max(...values)

  if (rawMin === rawMax) {
    const pad = Math.abs(rawMin) * 0.1 || 1

    return { min: rawMin - pad, max: rawMax + pad, span: pad * 2 }
  }

  const pad = (rawMax - rawMin) * 0.08

  return { min: rawMin - pad, max: rawMax + pad, span: rawMax - rawMin + pad * 2 }
}

/**
 * Grafik garis SVG dengan sumbu waktu, kisi, area isi, dan penanda titik
 * terakhir. Arahkan kursor di atas grafik untuk melihat nilai pada waktu
 * tertentu. Tanpa dependensi chart pihak ketiga.
 */
const LineChart = ({ series, unit, height = 260 }: LineChartProps): ReactElement => {
  const [hoverIndex, setHoverIndex] = useState<number | null>(null)

  const geometry = useMemo(() => {
    if (series.length === 0) return null

    const values = series.map((point: SeriesPoint): number => point.v)
    const bounds = computeBounds(values)
    const plotW = VIEW_W - PAD.left - PAD.right
    const plotH = VIEW_H - PAD.top - PAD.bottom
    const startTime = series[0].t
    const endTime = series[series.length - 1].t
    const timeSpan = endTime - startTime

    const toX = (time: number): number =>
      timeSpan === 0 ? PAD.left + plotW / 2 : PAD.left + ((time - startTime) / timeSpan) * plotW

    const toY = (value: number): number =>
      PAD.top + plotH - ((value - bounds.min) / bounds.span) * plotH

    const coords = series.map((point: SeriesPoint): { x: number; y: number } => ({
      x: toX(point.t),
      y: toY(point.v),
    }))

    const line = coords
      .map(
        (point: { x: number; y: number }, index: number): string =>
          `${index === 0 ? 'M' : 'L'}${point.x.toFixed(2)} ${point.y.toFixed(2)}`,
      )
      .join(' ')

    const area = `${line} L${coords[coords.length - 1].x.toFixed(2)} ${(PAD.top + plotH).toFixed(2)} L${coords[0].x.toFixed(2)} ${(PAD.top + plotH).toFixed(2)} Z`

    const ticks = Array.from({ length: GRID_LINES + 1 }, (_, index: number): number => {
      const ratio = index / GRID_LINES

      return bounds.min + bounds.span * ratio
    })

    return { bounds, coords, line, area, ticks, startTime, endTime, plotH }
  }, [series])

  const handleMove = (event: MouseEvent<SVGSVGElement>): void => {
    if (geometry === null) return

    const rect = event.currentTarget.getBoundingClientRect()
    const ratio = (event.clientX - rect.left) / rect.width
    const index = Math.round(ratio * (series.length - 1))

    setHoverIndex(Math.min(Math.max(index, 0), series.length - 1))
  }

  if (geometry === null) {
    return (
      <div className="chart-empty" style={{ height }}>
        <span>Belum ada data pada rentang ini.</span>
      </div>
    )
  }

  const hovered = hoverIndex === null ? null : series[hoverIndex]
  const hoveredCoord = hoverIndex === null ? null : geometry.coords[hoverIndex]
  const unitLabel = unit === null || unit === undefined || unit.length === 0 ? '' : ` ${unit}`

  return (
    <div className="chart">
      <svg
        className="chart-svg"
        style={{ height }}
        viewBox={`0 0 ${VIEW_W} ${VIEW_H}`}
        preserveAspectRatio="none"
        role="img"
        aria-label="Grafik riwayat telemetri"
        onMouseMove={handleMove}
        onMouseLeave={(): void => setHoverIndex(null)}
      >
        <defs>
          <linearGradient id="chart-area" x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stopColor="currentColor" stopOpacity="0.34" />
            <stop offset="100%" stopColor="currentColor" stopOpacity="0.02" />
          </linearGradient>
        </defs>

        {geometry.ticks.map(
          (tick: number): ReactElement => (
            <g key={`tick-${tick}`}>
              <line
                x1={PAD.left}
                x2={VIEW_W - PAD.right}
                y1={PAD.top + geometry.plotH - ((tick - geometry.bounds.min) / geometry.bounds.span) * geometry.plotH}
                y2={PAD.top + geometry.plotH - ((tick - geometry.bounds.min) / geometry.bounds.span) * geometry.plotH}
                className="chart-grid"
              />
              <text
                x={PAD.left - 8}
                y={PAD.top + geometry.plotH - ((tick - geometry.bounds.min) / geometry.bounds.span) * geometry.plotH + 4}
                textAnchor="end"
                className="chart-axis-label"
              >
                {formatNumber(tick)}
              </text>
            </g>
          ),
        )}

        <path d={geometry.area} fill="url(#chart-area)" />
        <path d={geometry.line} className="chart-line" />

        <circle
          cx={geometry.coords[geometry.coords.length - 1].x}
          cy={geometry.coords[geometry.coords.length - 1].y}
          r={4}
          className="chart-last-dot"
        />

        {hovered !== null && hoveredCoord !== null && (
          <>
            <line
              x1={hoveredCoord.x}
              x2={hoveredCoord.x}
              y1={PAD.top}
              y2={PAD.top + geometry.plotH}
              className="chart-crosshair"
            />
            <circle cx={hoveredCoord.x} cy={hoveredCoord.y} r={4.5} className="chart-hover-dot" />
          </>
        )}
      </svg>

      <div className="chart-x-axis">
        <span>{formatDateTime(new Date(geometry.startTime).toISOString())}</span>
        <span>{formatDateTime(new Date(geometry.endTime).toISOString())}</span>
      </div>

      {hovered !== null && (
        <div className="chart-tooltip">
          <strong>
            {formatNumber(hovered.v)}
            {unitLabel}
          </strong>
          <span>{formatDateTime(new Date(hovered.t).toISOString())}</span>
        </div>
      )}
    </div>
  )
}

export default LineChart
