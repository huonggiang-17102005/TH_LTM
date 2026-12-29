import { useCallback, useEffect, useState } from "react"
import { Minus, Wrench } from "lucide-react"
import { ConfirmDialog } from "@/components/ConfirmDialog"
import { RetroButton } from "@/components/RetroButton"
import type { Toast } from "@/components/Toasts"
import {
  demoAddRes, demoAvailability, demoEndMatch, demoErrorText, demoMatchLabel, demoScreenLabel, demoShorten,
  type DemoAction, type DemoScreen,
} from "@/lib/demo"
import type { MatchStatus } from "@/lib/types"

const OPEN_KEY = "demoPanelOpen"
const RES_COOLDOWN_MS = 1000

/**
 * Công cụ demo, gắn một lần ở gốc App nên có mặt ở mọi màn.
 * Thu gọn thành một nút icon góc dưới bên trái (góc phải đã có Toasts). Ctrl+Shift+D để mở/đóng.
 */
export function DemoPanel({ screen, loggedIn, hasTeam, status, notify }: {
  screen: DemoScreen
  loggedIn: boolean
  hasTeam: boolean
  status: MatchStatus
  notify: (text: string, tone?: Toast["tone"]) => void
}) {
  const [open, setOpen] = useState(() => localStorage.getItem(OPEN_KEY) === "1")
  const [confirming, setConfirming] = useState(false)
  const [busy, setBusy] = useState<"short" | "end" | "res" | null>(null)

  const toggle = useCallback(() => {
    setOpen((o) => {
      localStorage.setItem(OPEN_KEY, o ? "0" : "1")
      return !o
    })
  }, [])

  useEffect(() => {
    function onKey(e: KeyboardEvent) {
      if (e.ctrlKey && e.shiftKey && e.key.toLowerCase() === "d") {
        e.preventDefault()
        toggle()
      }
    }
    window.addEventListener("keydown", onKey)
    return () => window.removeEventListener("keydown", onKey)
  }, [toggle])

  const can = demoAvailability(screen, loggedIn, status)

  async function shorten() {
    setBusy("short")
    try {
      await demoShorten()                                  // thông báo do push MATCH_TIME lo (App.tsx)
    } catch (e) {
      notify(demoErrorText(e), "error")
    } finally {
      setBusy(null)
    }
  }

  async function endMatch() {
    setConfirming(false)
    setBusy("end")
    try {
      await demoEndMatch()
    } catch (e) {
      notify(demoErrorText(e), "error")
    } finally {
      setBusy(null)
    }
  }

  async function addRes() {
    setBusy("res")
    try {
      notify(`💰 ${await demoAddRes()}`, "success")
    } catch (e) {
      notify(demoErrorText(e), "error")
    } finally {
      setTimeout(() => setBusy(null), RES_COOLDOWN_MS)    // chống bấm liên tục
    }
  }

  return (
    <div className="fixed bottom-4 left-4 z-[55] retro">
      {open ? (
        <div className="w-[min(300px,calc(100vw-2rem))] border-[3.5px] border-[#3b1d37] bg-[#ffd84d] text-foreground shadow-[6px_6px_0px_#3b1d37]">
          {/* viền sọc vàng-đen kiểu "công trường": nhìn là biết không phải giao diện game */}
          <div aria-hidden className="h-2 bg-[repeating-linear-gradient(45deg,#3b1d37_0_8px,#ffd84d_8px_16px)]" />
          <div className="flex items-center justify-between gap-2 border-b-[3px] border-[#3b1d37] px-3 py-1.5">
            <span className="flex items-center gap-1.5 text-xl font-bold"><Wrench className="size-5" /> CHẾ ĐỘ DEMO</span>
            <RetroButton variant="ghost" size="icon" onClick={toggle} title="Thu gọn" aria-label="Thu gọn">
              <Minus className="size-4" />
            </RetroButton>
          </div>
          <div className="flex flex-col gap-3 px-3 py-3">
            <div className="text-base leading-snug">
              <div>Màn: <b>{demoScreenLabel(screen, hasTeam)}</b></div>
              {loggedIn && <div>Trận: <b>{demoMatchLabel(screen, status)}</b></div>}
            </div>
            <DemoButton action={can.shorten} busy={busy === "short"} busyLabel="Đang đặt…" variant="primary"
              onClick={() => void shorten()}>⏱ Còn 2 phút</DemoButton>
            <DemoButton action={can.endMatch} busy={busy === "end"} busyLabel="Đang kết thúc…" variant="danger"
              onClick={() => setConfirming(true)}>⏹ Kết thúc trận ngay</DemoButton>
            <DemoButton action={can.addRes} busy={busy === "res"} busyLabel="Đang cộng…" variant="success"
              onClick={() => void addRes()}>💰 + Tài nguyên</DemoButton>
          </div>
        </div>
      ) : (
        <RetroButton size="icon" onClick={toggle} title="Công cụ demo" aria-label="Công cụ demo"
          className="bg-[#ffd84d] hover:bg-[#ffe27a] p-2">
          <Wrench className="size-5" />
        </RetroButton>
      )}
      <ConfirmDialog open={confirming} title="Kết thúc trận?"
        text="Kết thúc trận cho tất cả người chơi. Bảng xếp hạng sẽ chốt theo tài nguyên hiện tại."
        confirmLabel="Kết thúc" onConfirm={() => void endMatch()} onCancel={() => setConfirming(false)} />
    </div>
  )
}

/** Nút trong khung demo; bấm không được thì mờ đi và nói rõ vì sao */
function DemoButton({ action, busy, busyLabel, variant, onClick, children }: {
  action: DemoAction
  busy: boolean
  busyLabel: string
  variant: "primary" | "danger" | "success"
  onClick: () => void
  children: React.ReactNode
}) {
  return (
    <div className="flex flex-col gap-1">
      <RetroButton variant={variant} className="w-full" disabled={!action.enabled || busy} onClick={onClick}>
        {busy ? busyLabel : children}
      </RetroButton>
      {!action.enabled && action.reason && <span className="text-sm text-[#3b1d37]/80">↳ {action.reason}</span>}
    </div>
  )
}
