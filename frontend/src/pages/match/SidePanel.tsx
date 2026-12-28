import { ChevronsLeft, ChevronsRight } from "lucide-react"
import { ResAmount, Tabs, Tip } from "@/components/Bits"
import { RankingTable } from "@/components/RankingTable"
import { RetroButton } from "@/components/RetroButton"
import { Sprite } from "@/components/ui/Sprite"
import { WALLS, WEAPONS, canAfford, type Item, type ResKey, type Resources } from "@/lib/gameData"
import type { RankedTeam } from "@/lib/ranking"
import type { TeamInfo } from "@/lib/types"
import { cn } from "@/lib/utils"
import type { SpriteId } from "@/sprites"
import type { LogEntry } from "./matchData"

export type PanelTab = "shop" | "rank" | "log"

const TAB_ICON: Record<PanelTab, { sprite: SpriteId; title: string }> = {
  shop: { sprite: "ic_shop", title: "Cửa hàng" },
  rank: { sprite: "ic_trophy", title: "Xếp hạng" },
  log: { sprite: "ic_log", title: "Nhật ký" },
}

function ItemRow({ item, owned, res, busy, onBuy }: { item: Item; owned: number; res: Resources; busy: boolean; onBuy: () => void }) {
  const ok = canAfford(res, item.price)
  return (
    <div className="flex items-center gap-2 border-[2px] border-foreground bg-white px-2 py-1.5 retro">
      <Sprite id={item.sprite} scale={2} alt={item.name} />
      <div className="flex min-w-0 flex-1 flex-col leading-tight">
        <span className="flex items-center gap-1.5 text-lg font-bold text-foreground">
          <span className="truncate" title={item.name}>{item.short}</span>
          <span className="flex items-center gap-0.5 text-base font-normal" title={item.kind === "wall" ? "Phòng thủ" : "Tấn công"}>
            <Sprite id={item.kind === "wall" ? "ic_def" : "ic_atk"} scale={1} />{item.power}
          </span>
          <span className="ml-auto text-base text-muted-foreground" title="Đội đang có">×{owned}</span>
        </span>
        <span className="flex flex-wrap gap-x-2 text-sm text-foreground">
          {(Object.keys(item.price) as ResKey[]).map((k) => (
            <ResAmount key={k} res={k} value={item.price[k] ?? 0} scale={1} className={res[k] < (item.price[k] ?? 0) ? "text-[#c0392b]" : ""} />
          ))}
        </span>
      </div>
      <RetroButton variant={ok ? "primary" : "ghost"} size="sm" disabled={!ok || busy} onClick={onBuy} title={ok ? undefined : "Thiếu tài nguyên"}>Mua</RetroButton>
    </div>
  )
}

function ShopTab({ bag, res, busy, onBuy }: { bag: number[]; res: Resources; busy: boolean; onBuy: (item: Item) => void }) {
  return (
    <div className="flex flex-col gap-2">
      <span className="flex items-center gap-1.5 text-lg font-bold text-primary retro">
        <Sprite id="ic_def" scale={2} /> Tường
        <Tip text="Kho chung cả đội. Mua xong không hoàn lại. Vàng không dùng để mua." />
      </span>
      {WALLS.map((w) => <ItemRow key={w.id} item={w} owned={bag[w.id - 1] ?? 0} res={res} busy={busy} onBuy={() => onBuy(w)} />)}
      <span className="mt-1 flex items-center gap-1.5 text-lg font-bold text-primary retro">
        <Sprite id="ic_atk" scale={2} /> Vũ khí
        <Tip text="Mỗi vũ khí dùng 1 lần: phá được 1 tường nếu ⚔ ≥ 🛡. Đánh thua vẫn mất vũ khí." />
      </span>
      {WEAPONS.map((w) => <ItemRow key={w.id} item={w} owned={bag[w.id - 1] ?? 0} res={res} busy={busy} onBuy={() => onBuy(w)} />)}
    </div>
  )
}

function LogTab({ entries }: { entries: LogEntry[] }) {
  if (entries.length === 0) return <p className="text-lg text-muted-foreground retro">Chưa có sự kiện.</p>
  return (
    <ol className="flex flex-col gap-1">
      {entries.map((e) => (
        <li key={e.id} className={cn("flex gap-2 border-l-[4px] bg-white px-2 py-1 text-base text-foreground retro",
          { info: "border-foreground/40", good: "border-[#38b764]", bad: "border-[#c0392b]" }[e.tone])}>
          <span className="shrink-0 tabular-nums text-muted-foreground">{e.time}</span>
          <span>{e.text}</span>
        </li>
      ))}
    </ol>
  )
}

/** Panel phải: 3 tab icon, thu gọn thành dải icon dọc */
export function SidePanel({ open, tab, unread, onOpen, onCollapse, onTab, bag, res, busy, onBuy, ranked, teams, myTeamId, log }: {
  open: boolean
  tab: PanelTab
  unread: number
  onOpen: (tab: PanelTab) => void
  onCollapse: () => void
  onTab: (tab: PanelTab) => void
  bag: number[]
  res: Resources
  busy: boolean
  onBuy: (item: Item) => void
  ranked: RankedTeam[]
  teams: TeamInfo[]
  myTeamId: number
  log: LogEntry[]
}) {
  const badge = unread > 0 && (
    <span className="absolute -right-1.5 -top-1.5 min-w-5 border-[2px] border-foreground bg-primary px-1 text-center text-xs leading-4 text-primary-foreground">{unread}</span>
  )

  if (!open) {
    return (
      <div className="flex flex-col items-center gap-2 border-[3.5px] border-[#3b1d37] bg-[#fff6f9] p-1.5 shadow-[6px_6px_0px_#3b1d37]">
        <RetroButton variant="ghost" size="icon" onClick={() => onOpen(tab)} title="Mở panel" aria-label="Mở panel"><ChevronsLeft className="size-5" /></RetroButton>
        {(Object.keys(TAB_ICON) as PanelTab[]).map((t) => (
          <button key={t} type="button" onClick={() => onOpen(t)} title={TAB_ICON[t].title} aria-label={TAB_ICON[t].title}
            className="relative border-[2px] border-foreground bg-white p-1 cursor-pointer hover:bg-[#ffe4ef]">
            <Sprite id={TAB_ICON[t].sprite} scale={2} />
            {t === "log" && badge}
          </button>
        ))}
      </div>
    )
  }

  return (
    <div className="flex h-full min-h-0 w-full flex-col gap-3 border-[3.5px] border-[#3b1d37] bg-[#fff6f9] p-3 shadow-[6px_6px_0px_#3b1d37]">
      <div className="flex items-center gap-2">
        <Tabs className="flex-1" value={tab} onChange={onTab}
          items={(Object.keys(TAB_ICON) as PanelTab[]).map((t) => ({
            value: t,
            title: TAB_ICON[t].title,
            label: <span className="relative flex"><Sprite id={TAB_ICON[t].sprite} scale={2} alt={TAB_ICON[t].title} />{t === "log" && tab !== "log" && badge}</span>,
          }))} />
        <RetroButton variant="ghost" size="icon" onClick={onCollapse} title="Thu gọn" aria-label="Thu gọn"><ChevronsRight className="size-5" /></RetroButton>
      </div>
      <div className="min-h-0 flex-1 overflow-y-auto pr-1">
        {tab === "shop" && <ShopTab bag={bag} res={res} busy={busy} onBuy={onBuy} />}
        {tab === "rank" && (
          <div className="flex flex-col gap-2">
            <RankingTable rows={ranked} teams={teams} myTeamId={myTeamId} compact />
            <span className="flex items-center gap-1 text-sm text-muted-foreground retro">
              Xếp: <ResAmount res="gold" value="" scale={1} />→<ResAmount res="iron" value="" scale={1} />→<ResAmount res="stone" value="" scale={1} />→<ResAmount res="wood" value="" scale={1} />
            </span>
          </div>
        )}
        {tab === "log" && <LogTab entries={log} />}
      </div>
    </div>
  )
}
