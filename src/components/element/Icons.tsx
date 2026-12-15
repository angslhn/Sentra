import type { ReactElement } from 'react'

export type IconProps = {
  className?: string
}

const baseProps = {
  width: 18,
  height: 18,
  viewBox: '0 0 24 24',
  fill: 'none',
  stroke: 'currentColor',
  strokeWidth: 1.8,
  strokeLinecap: 'round',
  strokeLinejoin: 'round',
  'aria-hidden': true,
  focusable: false,
} as const

/** Ikon grid untuk menu Dashboard. */
export const GridIcon = ({ className }: IconProps): ReactElement => (
  <svg {...baseProps} className={className}>
    <rect x="3" y="3" width="7" height="7" rx="1.5" />
    <rect x="14" y="3" width="7" height="7" rx="1.5" />
    <rect x="3" y="14" width="7" height="7" rx="1.5" />
    <rect x="14" y="14" width="7" height="7" rx="1.5" />
  </svg>
)

/** Ikon penggeser untuk menu Pengaturan. */
export const SettingsIcon = ({ className }: IconProps): ReactElement => (
  <svg {...baseProps} className={className}>
    <path d="M4 6h10" />
    <path d="M18 6h2" />
    <path d="M4 12h4" />
    <path d="M12 12h8" />
    <path d="M4 18h12" />
    <path d="M20 18h0" />
    <circle cx="16" cy="6" r="2" />
    <circle cx="10" cy="12" r="2" />
    <circle cx="18" cy="18" r="2" />
  </svg>
)

/** Ikon keluar. */
export const LogoutIcon = ({ className }: IconProps): ReactElement => (
  <svg {...baseProps} className={className}>
    <path d="M9 21H6a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h3" />
    <path d="M16 17l5-5-5-5" />
    <path d="M21 12H9" />
  </svg>
)

/** Ikon tambah. */
export const PlusIcon = ({ className }: IconProps): ReactElement => (
  <svg {...baseProps} className={className}>
    <path d="M12 5v14" />
    <path d="M5 12h14" />
  </svg>
)

/** Ikon muat ulang. */
export const RefreshIcon = ({ className }: IconProps): ReactElement => (
  <svg {...baseProps} className={className}>
    <path d="M21 12a9 9 0 1 1-3.5-7.1" />
    <path d="M21 4v5h-5" />
  </svg>
)

/** Ikon kembali. */
export const BackIcon = ({ className }: IconProps): ReactElement => (
  <svg {...baseProps} className={className}>
    <path d="M19 12H5" />
    <path d="M12 19l-7-7 7-7" />
  </svg>
)

/** Ikon panah bawah untuk pemicu kotak pilihan. */
export const CaretDownIcon = ({ className }: IconProps): ReactElement => (
  <svg {...baseProps} className={className}>
    <path d="m6 9 6 6 6-6" />
  </svg>
)

/** Ikon centang untuk opsi kotak pilihan yang terpilih. */
export const CheckIcon = ({ className }: IconProps): ReactElement => (
  <svg {...baseProps} className={className}>
    <path d="M20 6 9 17l-5-5" />
  </svg>
)
