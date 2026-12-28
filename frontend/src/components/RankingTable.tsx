import { Sprite } from "@/components/ui/Sprite"
import { RANK_ORDER, RES } from "@/lib/gameData"
import type { RankedTeam } from "@/lib/ranking"
import type { TeamInfo } from "@/lib/types"
import { cn } from "@/lib/utils"

/** Bảng xếp hạng: tiêu đề cột là icon, đội mình được tô. Dùng ở tab 🏆 và màn Kết quả. */
export function RankingTable({ rows, teams, myTeamId, compact }: {
  rows: RankedTeam[]
  teams: TeamInfo[]
  myTeamId?: number | null
  compact?: boolean
}) {
  const byId = new Map(teams.map((t) => [t.id, t]))
  const cell = compact ? "px-1 py-1" : "px-2 py-1.5"
  return (
    <table className={cn("w-full border-collapse retro tabular-nums text-foreground", compact ? "text-base" : "text-xl")}>
      <thead>
        <tr className="border-b-[2px] border-foreground">
          <th className={cn(cell, "text-left")}>#</th>
          <th className={cn(cell, "text-left")}>Đội</th>
          {RANK_ORDER.map((k) => (
            <th key={k} className={cn(cell, "text-right")} title={RES[k].name}>
              <Sprite id={RES[k].sprite} scale={compact ? 1 : 2} alt={RES[k].name} className="ml-auto inline max-w-none" />
            </th>
          ))}
        </tr>
      </thead>
      <tbody>
        {rows.map((r) => {
          const team = byId.get(r.teamId)
          const mine = r.teamId === myTeamId
          return (
            <tr key={r.teamId} className={cn("border-b border-dashed border-foreground/30", mine && "bg-[#ffc9de] font-bold")}>
              <td className={cell}>{r.rank === 1 ? <Sprite id="ic_trophy" scale={compact ? 1 : 2} alt="1" className="max-w-none" /> : r.rank}</td>
              <td className={cn(cell, "max-w-0 w-full")}>
                <span className="flex min-w-0 items-center gap-1.5">
                  {team && <Sprite id={team.avatarId} scale={compact ? 1 : 2} className="max-w-none shrink-0" />}
                  <span className="truncate">{team?.name ?? `#${r.teamId}`}</span>
                  {mine && <span className="text-primary">◄</span>}
                </span>
              </td>
              {RANK_ORDER.map((k) => (
                <td key={k} className={cn(cell, "text-right")}>{r[k].toLocaleString("vi-VN")}</td>
              ))}
            </tr>
          )
        })}
      </tbody>
    </table>
  )
}
