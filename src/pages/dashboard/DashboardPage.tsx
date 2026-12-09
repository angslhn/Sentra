import { Link } from 'react-router-dom'

import { PlusIcon, RefreshIcon } from '@/components/element/Icons'
import Alert from '@/components/ui/Alert'
import Button from '@/components/ui/Button'
import EmptyState from '@/components/ui/EmptyState'
import Spinner from '@/components/ui/Spinner'
import useAsyncData from '@/hooks/useAsyncData'
import * as DeviceService from '@/services/device'
import * as ZoneService from '@/services/zone'

import DeviceCard from './_components/DeviceCard'

import type { ReactElement } from 'react'

type DashboardData = {
  devices: Awaited<ReturnType<typeof DeviceService.list>>
  zones: Awaited<ReturnType<typeof ZoneService.list>>
}

const loadDashboard = async (): Promise<DashboardData> => {
  const [devices, zones] = await Promise.all([DeviceService.list(), ZoneService.list()])

  return { devices, zones }
}

/** Ringkasan seluruh perangkat pengguna beserta status online-nya. */
const DashboardPage = (): ReactElement => {
  const { data, loading, error, reload } = useAsyncData(loadDashboard, '', {
    intervalMs: 10000,
  })

  const devices = data?.devices ?? []
  const online = devices.filter((device): boolean => device.online).length
  const inactive = devices.filter((device): boolean => !device.is_active).length

  return (
    <div className="page">
      <header className="page-header">
        <div>
          <p className="eyebrow">Ringkasan</p>
          <h1 className="page-title">Dashboard</h1>
          <p className="page-desc">
            Pantau status perangkat dan buka kontrol. Data disegarkan otomatis setiap 10 detik.
          </p>
        </div>
        <div className="page-actions">
          <Button variant="subtle" onClick={reload} disabled={loading}>
            <RefreshIcon />
            Segarkan
          </Button>
          <Link to="/pengaturan/perangkat" className="btn btn-primary">
            <PlusIcon />
            Kelola perangkat
          </Link>
        </div>
      </header>

      {error !== null && <Alert tone="error">{error}</Alert>}

      {loading && data === null ? (
        <div className="screen-center">
          <Spinner />
        </div>
      ) : (
        <>
          <section className="stats-grid" aria-label="Ringkasan perangkat">
            <article className="stat-card">
              <span className="stat-label">Total perangkat</span>
              <strong className="stat-value">{devices.length}</strong>
              <span className="stat-hint">{inactive} nonaktif</span>
            </article>
            <article className="stat-card">
              <span className="stat-label">Online</span>
              <strong className="stat-value">{online}</strong>
              <span className="stat-hint">Mengirim telemetri</span>
            </article>
            <article className="stat-card">
              <span className="stat-label">Offline</span>
              <strong className="stat-value">{devices.length - online}</strong>
              <span className="stat-hint">Belum terhubung</span>
            </article>
            <article className="stat-card">
              <span className="stat-label">Zona</span>
              <strong className="stat-value">{data?.zones.length ?? 0}</strong>
              <span className="stat-hint">Ruangan dan area</span>
            </article>
          </section>

          {devices.length === 0 ? (
            <EmptyState
              title="Belum ada perangkat"
              description="Daftarkan perangkat pertama di Pengaturan, lalu masukkan kredensialnya ke firmware."
              action={
                <Link to="/pengaturan/perangkat" className="btn btn-primary">
                  Daftarkan perangkat
                </Link>
              }
            />
          ) : (
            <section className="device-grid" aria-label="Daftar perangkat">
              {devices.map(
                (device): ReactElement => (
                  <DeviceCard key={device.device_id} device={device} />
                ),
              )}
            </section>
          )}
        </>
      )}
    </div>
  )
}

export default DashboardPage
