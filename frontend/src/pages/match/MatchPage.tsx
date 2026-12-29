import { useCallback, useEffect, useMemo, useRef, useState } from "react"
import type { Toast } from "@/components/Toasts"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { call, errorCode, errorText, onPush } from "@/lib/api"
import { EMPTY_RES, TICK_SECONDS, WALLS, itemById, type Item, type Resources } from "@/lib/gameData"
import { rankTeams } from "@/lib/ranking"
import type { TeamInfo } from "@/lib/types"
import { CastleDialog } from "./CastleDialog"
import { MatchHud } from "./MatchHud"
import { MatchMap } from "./MatchMap"
import { MineDialog } from "./MineDialog"
import { SidePanel, type PanelTab } from "./SidePanel"
import { incomePerTick, loadSnapshot, type LogEntry, type MatchSnapshot } from "./matchData"

const PANEL_KEY = "quizcastle.panelOpen"

function initialPanelOpen() {
  const saved = localStorage.getItem(PANEL_KEY)
  if (saved !== null) return saved === "1"
  return window.innerWidth >= 1280
}

const clock = () => new Date().toLocaleTimeString("vi-VN", { hour: "2-digit", minute: "2-digit", second: "2-digit" })

export default function MatchPage({ myTeam, teams, onExit, onEnded, onRules, notify }: {
  myTeam: TeamInfo
  teams: TeamInfo[]
  onExit: () => void
  onEnded: () => void
  onRules: () => void
  notify: (text: string, tone: Toast["tone"], action?: Toast["action"]) => void
}) {
  const [snap, setSnap] = useState<MatchSnapshot | null>(null)
  const [res, setRes] = useState<Resources>(EMPTY_RES)
  const [left, setLeft] = useState(0)
  const [nextPay, setNextPay] = useState(0)
  const [answerCooldown, setAnswerCooldown] = useState(0)
  const [mineId, setMineId] = useState<number | null>(null)
  const [castleId, setCastleId] = useState<number | null>(null)
  const [panelOpen, setPanelOpen] = useState(initialPanelOpen)
  const [tab, setTab] = useState<PanelTab>("shop")
  const [log, setLog] = useState<LogEntry[]>([])
  const [unread, setUnread] = useState(0)
  const [buying, setBuying] = useState(false)
  const logId = useRef(0)
  const names = useRef(new Map<number, string>())
  useEffect(() => { names.current = new Map(teams.map((t) => [t.id, t.name])) }, [teams])

  const viewingLog = panelOpen && tab === "log"
  const viewingLogRef = useRef(viewingLog)
  useEffect(() => { viewingLogRef.current = viewingLog }, [viewingLog])

  const addLog = useCallback((text: string, tone: LogEntry["tone"]) => {
    setLog((l) => [{ id: ++logId.current, time: clock(), text, tone }, ...l].slice(0, 100))
    if (!viewingLogRef.current) setUnread((n) => n + 1)
  }, [])

  const reload = useCallback(async () => {
    try {
      const s = await loadSnapshot()
      setSnap(s)
      setLeft(s.left)
      setNextPay(s.nextPay)
      const mine = s.scores.find((r) => r.teamId === myTeam.id)
      if (mine) setRes({ gold: mine.gold, iron: mine.iron, stone: mine.stone, wood: mine.wood })
    } catch (e) {
      if (errorCode(e) === "MATCH_NOT_RUNNING") onEnded()
      else notify(errorText(e), "error")
    }
  }, [myTeam.id, onEnded, notify])

  // Tải lần đầu + nghe push trong trận
  useEffect(() => {
    void Promise.resolve().then(reload)
    return onPush((name, data) => {
      const teamName = (id: string) => names.current.get(Number(id)) ?? `#${id}`
      if (name === "RES_UPDATE") {
        const [gold, iron, stone, wood] = data.map(Number)
        setRes({ gold, iron, stone, wood })
        void reload()
      }
      if (name === "INVENTORY_UPDATE") void reload()
      if (name === "MATCH_TIME") void reload()            // nút demo "Còn 2 phút": lấy lại đồng hồ
      if (name === "CASTLE_ATTACKED") {
        const [id, attacker, weapon, wall, destroyed] = data
        const w = WALLS.find((x) => x.id === Number(wall))?.name ?? "tường"
        const text = `${teamName(attacker)} dùng ${itemById(Number(weapon))?.name ?? "vũ khí"} đánh ${w} 🏰${id}${destroyed === "1" ? ": bị phá!" : ": vẫn giữ"}`
        addLog(text, destroyed === "1" ? "bad" : "info")
        notify(`⚔ 🏰${id}: ${teamName(attacker)}`, "alert", { label: "Xem", run: () => setCastleId(Number(id)) })
        void reload()
      }
      if (name === "CASTLE_CAPTURED") {
        const [id, owner] = data
        const mine = Number(owner) === myTeam.id
        addLog(`${teamName(owner)} chiếm 🏰${id}`, mine ? "good" : "bad")
        if (!mine) notify(`🏰${id} → ${teamName(owner)}`, "alert", { label: "Xem", run: () => setCastleId(Number(id)) })
        void reload()
      }
    })
  }, [reload, addLog, notify, myTeam.id])

  // Đồng hồ hiển thị: trừ 1 mỗi giây, server mới tính giờ thật
  useEffect(() => {
    const timer = setInterval(() => {
      setLeft((s) => Math.max(0, s - 1))
      setNextPay((s) => (s <= 1 ? TICK_SECONDS : s - 1))
      setAnswerCooldown((s) => Math.max(0, s - 1))
    }, 1000)
    return () => clearInterval(timer)
  }, [])

  const openPanel = (t: PanelTab) => {
    setTab(t)
    setPanelOpen(true)
    localStorage.setItem(PANEL_KEY, "1")
    if (t === "log") setUnread(0)
  }
  const collapsePanel = () => {
    setPanelOpen(false)
    localStorage.setItem(PANEL_KEY, "0")
  }
  const changeTab = (t: PanelTab) => {
    setTab(t)
    if (t === "log") setUnread(0)
  }

  async function buy(item: Item) {
    setBuying(true)
    try {
      await call("SHOP_BUY", item.id, 1)
      addLog(`Mua 1 ${item.name}`, "info")
      notify(`+1 ${item.name}`, "success")
      await reload()
    } catch (e) {
      notify(errorText(e), "error")
    } finally {
      setBuying(false)
    }
  }

  const income = useMemo(() => (snap ? incomePerTick(snap.mined, snap.castles, myTeam.id) : EMPTY_RES), [snap, myTeam.id])
  const ranked = useMemo(() => rankTeams(snap?.scores ?? []), [snap])
  const castle = snap?.castles.find((c) => c.id === castleId) ?? null

  return (
    <RetroBackground className="h-dvh justify-start gap-4 overflow-hidden p-4">
      <div className="w-full max-w-[1600px]">
        <MatchHud team={myTeam} res={res} income={income} left={left} nextPay={nextPay} answerCooldown={answerCooldown} onRules={onRules} onExit={onExit} />
      </div>
      <div className="flex min-h-0 w-full max-w-[1600px] flex-1 gap-4">
        <div className="min-h-0 min-w-0 flex-1 overflow-auto">
          {snap
            ? <MatchMap mined={snap.mined} castles={snap.castles} teams={teams} myTeamId={myTeam.id} onMine={setMineId} onCastle={setCastleId} />
            : <p className="text-2xl text-foreground retro">Đang tải…</p>}
        </div>
        <div className={panelOpen ? "min-h-0 w-[360px] shrink-0" : "shrink-0"}>
          <SidePanel open={panelOpen} tab={tab} unread={unread} onOpen={openPanel} onCollapse={collapsePanel} onTab={changeTab}
            bag={snap?.bag ?? []} res={res} busy={buying} onBuy={(item) => void buy(item)}
            ranked={ranked} teams={teams} myTeamId={myTeam.id} log={log} />
        </div>
      </div>

      <MineDialog mineId={mineId} mined={mineId && snap ? snap.mined[mineId - 1] : []}
        answerCooldown={answerCooldown} onAnswerCooldown={setAnswerCooldown}
        onClose={() => setMineId(null)}
        onSolved={(m, type) => {
          addLog(`Mở ${["", "Gỗ", "Đá", "Sắt"][type]} ở ⛏${m}`, "good")
          void reload()
        }} />
      <CastleDialog castle={castle} myTeamId={myTeam.id} teams={teams} bag={snap?.bag ?? []}
        answerCooldown={answerCooldown} onAnswerCooldown={setAnswerCooldown}
        onClose={() => setCastleId(null)} onChanged={() => void reload()} onLog={addLog} />
    </RetroBackground>
  )
}
