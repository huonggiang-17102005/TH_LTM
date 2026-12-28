import { X } from "lucide-react"
import { Sprite } from "@/components/ui/Sprite"
import { cn } from "@/lib/utils"

export type Toast = {
  id: number
  text: string
  tone: "info" | "success" | "error" | "alert"
  action?: { label: string; run: () => void }
}

/** Thông báo nổi góc dưới phải, tự tắt sau vài giây (App quản lý danh sách) */
export function Toasts({ items, onClose }: { items: Toast[]; onClose: (id: number) => void }) {
  return (
    <div className="pointer-events-none fixed bottom-4 right-4 z-[60] flex w-[min(380px,calc(100vw-2rem))] flex-col gap-2" aria-live="polite">
      {items.map((t) => (
        <div key={t.id} role={t.tone === "error" || t.tone === "alert" ? "alert" : "status"}
          className={cn(
            "pointer-events-auto flex items-center gap-2 border-[2.5px] border-foreground px-3 py-2 text-lg font-bold text-foreground shadow-[4px_4px_0px_#3b1d37] retro",
            { info: "bg-[#fff6f9]", success: "bg-[#e6f4ea]", error: "bg-[#fce8eb] text-[#8c2f23]", alert: "bg-[#ffe08a]" }[t.tone],
          )}>
          {t.tone === "alert" && <Sprite id="ic_alert" scale={2} />}
          <span className="flex-1">{t.text}</span>
          {t.action && (
            <button type="button" className="border-[2px] border-foreground bg-white px-2 text-base cursor-pointer hover:bg-[#ffe4ef]"
              onClick={() => { t.action?.run(); onClose(t.id) }}>{t.action.label}</button>
          )}
          <button type="button" aria-label="Đóng" className="cursor-pointer" onClick={() => onClose(t.id)}><X className="size-4" /></button>
        </div>
      ))}
    </div>
  )
}
