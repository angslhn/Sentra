import type { ReactElement } from 'react'

/** Grafik garis mini dari deret angka yang sudah urut waktu. */
const Sparkline = ({ values }: { values: number[] }): ReactElement => {
  if (values.length < 2) return <div className="sparkline sparkline-empty" aria-hidden="true" />

  const min = Math.min(...values)
  const max = Math.max(...values)
  const span = max - min === 0 ? 1 : max - min

  const points = values
    .map((value: number, index: number): string => {
      const x = (index / (values.length - 1)) * 100
      const y = 28 - ((value - min) / span) * 24

      return `${x.toFixed(2)},${y.toFixed(2)}`
    })
    .join(' ')

  return (
    <svg
      className="sparkline"
      viewBox="0 0 100 30"
      preserveAspectRatio="none"
      aria-hidden="true"
    >
      <polyline points={points} />
    </svg>
  )
}

export default Sparkline
