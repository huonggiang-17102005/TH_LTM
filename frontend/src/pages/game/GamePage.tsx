import { useCallback, useEffect, useState } from "react"
import { RetroCard } from "@/components/ui/RetroCard"
import { Button } from "@/components/ui/8bit/button"
import { ask, errorText, type Request, type Subscribe } from "./gameApi"
import { GameMap } from "./GameMap"
import { MinePanel } from "./MinePanel"
import { ResourceTable } from "./ResourceTable"
import { ShopPanel } from "./ShopPanel"
import { CastleLayer } from "./CastleLayer"
import CastlePage from "./CastlePage"

const WALL_NAMES: Record<number, string> = {
  1: "Fence",
  2: "Wood wall",
  3: "Stone wall",
  4: "Legend wall",
}

const WEAPON_NAMES: Record<number, string> = {
  5: "Ballista",
  6: "Catapult",
  7: "Cannon",
}

type GamePageProps = {
  request: Request
  subscribe: Subscribe
  onEnd: () => void                        // hết trận thì chuyển sang trang kết quả
  teamId: number
  canStart: boolean
  onBack: () => void
}

/** Hỏi server: thời gian, các bãi đã mở, kho đồ, bảng tài nguyên */
async function load(request: Request) {
  const [left, nextPay, ...rest] = await ask(request, "MAP_INFO")
  const bag = await ask(request, "INVENTORY")
  const ranking = await ask(request, "RES_LIST")
  return { left: Number(left), nextPay: Number(nextPay), mined: rest.slice(0, 6),
    owners: rest.slice(6, 9).map(Number), bag: bag.map(Number), ranking }
}
type Snapshot = Awaited<ReturnType<typeof load>>

export default function GamePage({ request, subscribe, onEnd, teamId, canStart, onBack }: GamePageProps) {
  const [snap, setSnap] = useState<Snapshot | null>(null)
  const [res, setRes] = useState({ gold: 0, iron: 0, stone: 0, wood: 0 })
  const [left, setLeft] = useState(0)
  const [nextPay, setNextPay] = useState(0)
  const [mineId, setMineId] = useState<number | null>(null)
  const [castleId, setCastleId] = useState<number | null>(null)
  const [message, setMessage] = useState("")
  const [attackNotice, setAttackNotice] = useState<{ castleId: number; text: string } | null>(null)
  const [starting, setStarting] = useState(false)

  const show = useCallback((s: Snapshot) => {
    setSnap(s)
    setLeft(s.left)
    setNextPay(s.nextPay)
    setMessage("")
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
      if (event === "MATCH_STARTED") setAttackNotice(null)
      if (event === "CASTLE_ATTACKED") {
        const [id, attacker, weapon, wall, destroyed] = parts
        const targetId = Number(id)
        const weaponName = WEAPON_NAMES[Number(weapon)] ?? "vũ khí"
        const wallName = WALL_NAMES[Number(wall)] ?? "lớp phòng thủ"
        setAttackNotice({
          castleId: Number.isFinite(targetId) ? targetId : 0,
          text: destroyed === "1"
            ? `Cảnh báo: Đội #${attacker} dùng ${weaponName} đã phá ${wallName} tại Lâu đài #${id}!`
            : `Cảnh báo: Đội #${attacker} dùng ${weaponName} tấn công ${wallName} tại Lâu đài #${id} (phòng thủ vẫn còn).`,
        })
      }
      if (event === "MATCH_STARTED" || event === "INVENTORY_UPDATE" ||
          event === "CASTLE_CAPTURED") refresh()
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

  async function startMatch() {
    setStarting(true)
    try {
      await ask(request, "MATCH_START")
      refresh()
    } catch (error) {
      setMessage(errorText(error))
    } finally {
      setStarting(false)
    }
  }

  if (castleId !== null) {
    const inventory = Object.fromEntries((snap?.bag ?? []).map((count, index) => [index + 1, count]))
    return <CastlePage castleId={castleId} teamId={teamId}
      request={request} subscribe={subscribe} inventory={snap ? inventory : undefined}
      onInventoryChanged={refresh} onBack={() => { setCastleId(null); refresh() }} />
  }

  return (
    <main className="mx-auto grid max-w-4xl gap-4 p-4 text-[#3b1d37]">
      <div className="flex flex-wrap gap-4">
        <Button onClick={onBack}>Về sảnh đội</Button>
        {!snap && canStart && <Button onClick={() => void startMatch()} disabled={starting}>Bắt đầu trận</Button>}
      </div>
      <RetroCard>
        <p>Vàng {res.gold} · Sắt {res.iron} · Đá {res.stone} · Gỗ {res.wood}</p>
        <p>Còn {Math.floor(left / 60)} phút {left % 60} giây · Phát tài nguyên sau {nextPay} giây</p>
        {message && <p role="alert">{message}</p>}
      </RetroCard>

      {attackNotice && (
        <RetroCard>
          <div className="flex flex-wrap items-center justify-between gap-3">
            <p role="alert" className="font-bold text-red-800">{attackNotice.text}</p>
            <div className="flex gap-2">
              {attackNotice.castleId > 0 && (
                <Button onClick={() => {
                  const target = attackNotice.castleId
                  setAttackNotice(null)
                  setCastleId(target)
                }}>
                  Xem Lâu đài {attackNotice.castleId}
                </Button>
              )}
              <Button onClick={() => setAttackNotice(null)}>Đóng</Button>
            </div>
          </div>
        </RetroCard>
      )}

      {snap && <div className="overflow-x-auto">
        <GameMap mined={snap.mined} onMineClick={setMineId}>
          <CastleLayer owners={snap.owners} onSelect={setCastleId} />
        </GameMap>
      </div>}
      {snap && <nav aria-label="Lâu đài trên bản đồ" className="flex flex-wrap gap-4 py-2">
        {snap.owners.map((_, index) => <Button key={index} onClick={() => setCastleId(index + 1)}>
          Lâu đài {index + 1}
        </Button>)}
      </nav>}

      {mineId !== null && <MinePanel key={mineId} mineId={mineId} request={request} onSolved={refresh} />}
      <ShopPanel bag={snap?.bag ?? []} request={request} onBought={refresh} />
      <RetroCard>
        <h2 className="text-xl">Tài nguyên các đội</h2>
        <ResourceTable parts={snap?.ranking ?? []} />
      </RetroCard>
    </main>
  )
}
