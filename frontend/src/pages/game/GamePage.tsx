import { useCallback, useEffect, useState, type ReactNode } from "react"
import { RetroCard } from "@/components/ui/RetroCard"
import { ask, errorText, type Request, type Subscribe } from "./gameApi"
import { GameMap } from "./GameMap"
import { MinePanel } from "./MinePanel"
import { ResourceTable } from "./ResourceTable"
import { ShopPanel } from "./ShopPanel"

type GamePageProps = {
  request: Request
  subscribe: Subscribe
  onEnd: () => void                        // hết trận thì chuyển sang trang kết quả
  children?: ReactNode                     // <CastleLayer /> của D
}

/** Hỏi server: thời gian, các bãi đã mở, kho đồ, bảng tài nguyên */
async function load(request: Request) {
  const [left, nextPay, ...rest] = await ask(request, "MAP_INFO")
  const bag = await ask(request, "INVENTORY")
  const ranking = await ask(request, "RES_LIST")
  return { left: Number(left), nextPay: Number(nextPay), mined: rest.slice(0, 6), bag: bag.map(Number), ranking }
}
type Snapshot = Awaited<ReturnType<typeof load>>

export default function GamePage({ request, subscribe, onEnd, children }: GamePageProps) {
  const [snap, setSnap] = useState<Snapshot | null>(null)
  const [res, setRes] = useState({ gold: 0, iron: 0, stone: 0, wood: 0 })
  const [left, setLeft] = useState(0)
  const [nextPay, setNextPay] = useState(0)
  const [mineId, setMineId] = useState<number | null>(null)
  const [message, setMessage] = useState("")

  const show = useCallback((s: Snapshot) => {
    setSnap(s)
    setLeft(s.left)
    setNextPay(s.nextPay)
  }, [])

  const refresh = useCallback(() => {
    load(request).then(show).catch((error) => setMessage(errorText(error)))
  }, [request, show])

  // Mở trang: hỏi server một lần. Có push thì cập nhật.
  useEffect(() => {
    refresh()
    return subscribe((line) => {
      const [event, ...parts] = line.trimEnd().split("|")
      if (event === "RES_UPDATE") {
        const [gold, iron, stone, wood] = parts.map(Number)
        setRes({ gold, iron, stone, wood })
        refresh()                              // chỉnh lại đồng hồ theo server
      }
      if (event === "MATCH_END") onEnd()
    })
  }, [refresh, subscribe, onEnd])

  // Đồng hồ trên màn hình: mỗi giây trừ 1. Chỉ để nhìn, server mới tính giờ thật.
  useEffect(() => {
    const timer = setInterval(() => {
      setLeft((s) => Math.max(0, s - 1))
      setNextPay((s) => Math.max(0, s - 1))
    }, 1000)
    return () => clearInterval(timer)          // rời trang thì tắt đồng hồ
  }, [])

  return (
    <main className="mx-auto grid max-w-4xl gap-4 p-4 text-[#3b1d37]">
      <RetroCard>
        <p>Vàng {res.gold} · Sắt {res.iron} · Đá {res.stone} · Gỗ {res.wood}</p>
        <p>Còn {Math.floor(left / 60)} phút {left % 60} giây · Phát tài nguyên sau {nextPay} giây</p>
        {message && <p role="alert">{message}</p>}
      </RetroCard>

      <GameMap mined={snap?.mined ?? []} onMineClick={setMineId}>{children}</GameMap>

      {mineId !== null && <MinePanel key={mineId} mineId={mineId} request={request} onSolved={refresh} />}
      <ShopPanel bag={snap?.bag ?? []} request={request} onBought={refresh} />
      <RetroCard>
        <h2 className="text-xl">Tài nguyên các đội</h2>
        <ResourceTable parts={snap?.ranking ?? []} />
      </RetroCard>
    </main>
  )
}