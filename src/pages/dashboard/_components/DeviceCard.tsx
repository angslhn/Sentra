import { Link } from 'react-router-dom'

import { formatRelativeTime } from '@/helpers/format'

import type { ReactElement } from 'react'
import type { Device } from '@/@types/api'

/** Kartu ringkas satu perangkat di dashboard. */
const DeviceCard = ({ device }: { device: Device }): ReactElement => (
  <Link to={`/perangkat/${device.device_id}`} className="device-card">
    <div className="device-card-head">
      <span className="device-name">{device.name}</span>
      <span
        className={`dot ${device.online ? 'dot-online' : 'dot-offline'}`}
        title={device.online ? 'Online' : 'Offline'}
      />
    </div>

    <p className="device-meta">{device.zone_name ?? 'Tanpa zona'}</p>

    <dl className="device-facts">
      <div>
        <dt>Status</dt>
        <dd>{device.is_active ? (device.online ? 'Online' : 'Offline') : 'Nonaktif'}</dd>
      </div>
      <div>
        <dt>Terakhir terlihat</dt>
        <dd>{formatRelativeTime(device.last_seen_at)}</dd>
      </div>
      <div>
        <dt>Paket terakhir</dt>
        <dd className="mono">#{device.last_seq}</dd>
      </div>
    </dl>

    <span className="device-foot">Buka kontrol →</span>
  </Link>
)

export default DeviceCard
