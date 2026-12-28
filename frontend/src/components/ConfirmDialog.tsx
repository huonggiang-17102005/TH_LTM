import { RetroButton } from "@/components/RetroButton"
import { Dialog, DialogContent, DialogDescription, DialogFooter, DialogHeader, DialogTitle } from "@/components/ui/8bit/dialog"

/** Hộp xác nhận cho thao tác khó quay lại: rời đội, giải tán, thoát trận */
export function ConfirmDialog({ open, title, text, confirmLabel, onConfirm, onCancel }: {
  open: boolean
  title: string
  text?: string
  confirmLabel: string
  onConfirm: () => void
  onCancel: () => void
}) {
  return (
    <Dialog open={open} onOpenChange={(o) => !o && onCancel()}>
      <DialogContent font="retro" className="p-6 sm:max-w-sm">
        <DialogHeader>
          <DialogTitle className="text-2xl font-bold text-primary">{title}</DialogTitle>
          {text && <DialogDescription className="text-lg text-foreground retro">{text}</DialogDescription>}
        </DialogHeader>
        <DialogFooter className="flex gap-3 sm:justify-end">
          <RetroButton variant="ghost" onClick={onCancel}>Hủy</RetroButton>
          <RetroButton variant="danger" onClick={onConfirm}>{confirmLabel}</RetroButton>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  )
}
