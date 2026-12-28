import { Check } from "lucide-react"
import { Tag } from "@/components/Bits"
import { Sprite } from "@/components/ui/Sprite"
import { MINE_TYPES, RES } from "@/lib/gameData"
import type { TeamInfo } from "@/lib/types"
import { cn } from "@/lib/utils"
import type { CastleState } from "./matchData"

const tile = "flex flex-col items-center gap-1 border-[2.5px] border-foreground bg-[#fff6f9]/95 p-2 shadow-[3px_3px_0px_#3b1d37] cursor-pointer retro transition-transform hover:-translate-y-0.5 hover:bg-white"

function MineTile({ id, mined, onClick }: { id: number; mined: boolean[]; onClick: () => void }) {
  const done = mined.every(Boolean)
  return (
    <button type="button" onClick={onClick} className={cn(tile, done && "opacity-70")} title={`Bãi ${id}`}>
      <span className="flex items-center gap-1 text-lg font-bold text-foreground"><Sprite id="ic_mine" scale={2} /> {id}</span>
      <span className="flex gap-1.5">
        {MINE_TYPES.map((t, i) => (
          <span key={t.id} className={cn("relative", !mined[i] && "opacity-40 grayscale")} title={`${RES[t.key].name}${mined[i] ? " ✓" : ""}`}>
            <Sprite id={RES[t.key].sprite} scale={2} />
            {mined[i] && <Check className="absolute -bottom-1 -right-1 size-3.5 rounded-none bg-[#38b764] text-white" strokeWidth={4} />}
          </span>
        ))}
      </span>
    </button>
  )
}

function CastleTile({ castle, owner, mine, onClick }: { castle: CastleState; owner?: TeamInfo; mine: boolean; onClick: () => void }) {
  const walls = castle.walls.reduce((a, b) => a + b, 0)
  return (
    <button type="button" onClick={onClick} title={`Lâu đài ${castle.id}`}
      className={cn(tile, "min-w-28 p-3", mine && "border-primary bg-[#ffe4ef]")}>
      <span className="flex items-center gap-1 text-xl font-bold text-foreground"><Sprite id="castle" scale={3} /> {castle.id}</span>
      {owner ? (
        <span className="flex max-w-32 items-center gap-1 text-base font-bold text-foreground">
          <Sprite id={owner.avatarId} scale={2} /> <span className="truncate">{owner.name}</span>
        </span>
      ) : castle.owner ? <span className="text-base">#{castle.owner}</span> : <Tag tone="muted">VÔ CHỦ</Tag>}
      <span className="flex items-center gap-1 text-base text-foreground" title="Số tường">
        <Sprite id="ic_def" scale={1} /> {walls}
      </span>
    </button>
  )
}

/** Bản đồ HTML: 3 bãi · 3 lâu đài · 3 bãi, nền cỏ caro */
export function MatchMap({ mined, castles, teams, myTeamId, onMine, onCastle }: {
  mined: boolean[][]
  castles: CastleState[]
  teams: TeamInfo[]
  myTeamId: number
  onMine: (id: number) => void
  onCastle: (id: number) => void
}) {
  const byId = new Map(teams.map((t) => [t.id, t]))
  const mineRow = (from: number) => (
    <div className="grid grid-cols-3 justify-items-center gap-4">
      {mined.slice(from, from + 3).map((m, i) => <MineTile key={from + i} id={from + i + 1} mined={m} onClick={() => onMine(from + i + 1)} />)}
    </div>
  )
  return (
    <div className="flex h-full min-h-[420px] w-full flex-col justify-around gap-6 border-[3.5px] border-[#3b1d37] p-5 shadow-[6px_6px_0px_#3b1d37]"
      style={{ backgroundColor: "#9bd46b", backgroundImage: "url(/assets/icons/grass.png)", backgroundSize: "48px 48px", imageRendering: "pixelated" }}>
      {mineRow(0)}
      <div className="grid grid-cols-3 justify-items-center gap-4">
        {castles.map((c) => (
          <CastleTile key={c.id} castle={c} owner={byId.get(c.owner)} mine={c.owner === myTeamId} onClick={() => onCastle(c.id)} />
        ))}
      </div>
      {mineRow(3)}
    </div>
  )
}
