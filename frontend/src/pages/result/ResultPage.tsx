import { useEffect, useState } from "react"
import { Tip } from "@/components/Bits"
import { RankingTable } from "@/components/RankingTable"
import { RetroButton } from "@/components/RetroButton"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { RetroCard } from "@/components/ui/RetroCard"
import { Sprite } from "@/components/ui/Sprite"
import { call, errorCode, errorText } from "@/lib/api"
import { parseScores, rankTeams, winners, type RankedTeam } from "@/lib/ranking"
import type { TeamInfo } from "@/lib/types"

export default function ResultPage({ teams, myTeamId, onBack }: {
  teams: TeamInfo[]
  myTeamId: number | null
  onBack: () => void
}) {
  const [rows, setRows] = useState<RankedTeam[] | null>(null)
  const [error, setError] = useState<string | null>(null)

  useEffect(() => {
    let active = true
    let timer: ReturnType<typeof setTimeout> | undefined
    // Vừa hết giờ, server có thể chưa kịp chốt trận (MATCH_NOT_ENDED) → hỏi lại vài lần
    const load = (triesLeft: number) => {
      call("MATCH_RESULT")
        .then((parts) => { if (active) setRows(rankTeams(parseScores(parts))) })
        .catch((e) => {
          if (!active) return
          if (errorCode(e) === "MATCH_NOT_ENDED" && triesLeft > 0) timer = setTimeout(() => load(triesLeft - 1), 500)
          else setError(errorText(e))
        })
    }
    load(10)
    return () => { active = false; clearTimeout(timer) }
  }, [])

  const top = rows ? winners(rows) : []
  const byId = new Map(teams.map((t) => [t.id, t]))

  return (
    <RetroBackground>
      <RetroCard className="flex w-full max-w-2xl flex-col items-center gap-5 p-6">
        <Sprite id="ic_trophy" scale={5} />
        {top.length > 0 && (
          <div className="flex flex-col items-center gap-2">
            <div className="flex flex-wrap items-center justify-center gap-6">
              {top.map((t) => {
                const team = byId.get(t.teamId)
                return (
                  <span key={t.teamId} className="flex items-center gap-3 text-4xl font-bold text-primary retro">
                    {team && <Sprite id={team.avatarId} scale={4} />}
                    {team?.name ?? `#${t.teamId}`}
                  </span>
                )
              })}
            </div>
            {top.length > 1 && <span className="text-xl font-bold text-foreground retro">Đồng hạng nhất</span>}
            {top.some((t) => t.teamId === myTeamId) && <span className="text-xl text-[#1e7b45] retro">Đội bạn thắng!</span>}
          </div>
        )}

        {rows && (
          <div className="w-full">
            <div className="mb-1 flex justify-end"><Tip text="Xếp theo Vàng → Sắt → Đá → Gỗ. Bằng hết thì đồng hạng." /></div>
            <RankingTable rows={rows} teams={teams} myTeamId={myTeamId} />
          </div>
        )}
        {!rows && !error && <p className="text-xl text-foreground retro">Đang tải…</p>}
        {error && <p role="alert" className="text-xl text-[#8c2f23] retro">{error}</p>}

        <RetroButton variant="primary" size="lg" className="w-full max-w-sm" onClick={onBack}>VỀ PHÒNG ĐỘI</RetroButton>
      </RetroCard>
    </RetroBackground>
  )
}
