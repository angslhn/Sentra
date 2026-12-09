import Button from '@/components/ui/Button'
import Modal from '@/components/ui/Modal'

import type { ReactElement } from 'react'

export type ConfirmDialogProps = {
  open: boolean
  title: string
  description: string
  confirmLabel?: string
  busy?: boolean
  onConfirm: () => void
  onCancel: () => void
}

/** Dialog konfirmasi untuk tindakan yang tidak dapat dibatalkan. */
const ConfirmDialog = ({
  open,
  title,
  description,
  confirmLabel = 'Hapus',
  busy = false,
  onConfirm,
  onCancel,
}: ConfirmDialogProps): ReactElement => (
  <Modal
    open={open}
    title={title}
    onClose={onCancel}
    footer={
      <>
        <Button variant="ghost" onClick={onCancel} disabled={busy}>
          Batal
        </Button>
        <Button variant="danger" onClick={onConfirm} disabled={busy}>
          {busy ? 'Memproses…' : confirmLabel}
        </Button>
      </>
    }
  >
    <p className="muted">{description}</p>
  </Modal>
)

export default ConfirmDialog
