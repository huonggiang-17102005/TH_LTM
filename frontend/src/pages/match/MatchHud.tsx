import { Hourglass, Info, LogOut, Timer } from "lucide-react"
import { ResAmount } from "@/components/Bits"
import { RetroButton } from "@/components/RetroButton"
import { Sprite } from "@/components/ui/Sprite"
import { RANK_ORDER, formatTime, type Resources } from "@/lib/gameData"
import type { TeamInfo } from "@/lib/types"

/** Thanh trên cùng của trận: đội · tài nguyên (+/lượt) · giờ còn lại · giây tới lượt phát */
export function MatchHud({ team, res, income, left, nextPay, answerCooldown, onRules, onExit }: {
  team: TeamInfo | null
  res: Resources
  income: Resources
  left: number
  nextPay: number
  answerCooldown: number
  onRules: () => void
  onExit: () => void
}) {
  return (
    <div className="flex w-full flex-wrap items-center gap-x-5 gap-y-2 border-[3.5px] border-[#3b1d37] bg-[#fff6f9] px-3 py-2 shadow-[6px_6px_0px_#3b1d37] retro">
      {team && (
        <span className="flex items-center gap-1.5 text-xl font-bold text-foreground">
          <Sprite id={team.avatarId} scale={2} /> <span className="max-w-40 truncate">{team.name}</span>
        </span>
      )}
      <span className="flex items-center gap-4">
        {RANK_ORDER.map((k) => (
          <span key={k} className="flex flex-col items-end leading-none">
            <ResAmount res={k} value={res[k]} className="text-xl font-bold text-foreground" />
            <span className={`text-sm ${income[k] > 0 ? "text-[#1e7b45]" : "text-muted-foreground"}`}>+{income[k]}</span>
          </span>
        ))}
      </span>
      <span className="flex items-center gap-1 text-xl font-bold text-foreground" title="Thời gian còn lại">
        <Timer className="size-5" /> {formatTime(left)}
      </span>
      <span className="flex items-center gap-1 text-lg text-muted-foreground" title="Giây tới lượt phát tài nguyên">
        <Hourglass className="size-4" /> {nextPay}s
      </span>
      {answerCooldown > 0 && (
        <span className="flex items-center gap-1 border-[2px] border-[#8c2f23] bg-[#ffe3e0] px-2 py-0.5 text-base font-bold text-[#8c2f23]" title="Thời gian chờ sau khi trả lời sai">
          <Hourglass className="size-4" /> Chờ trả lời: {formatTime(answerCooldown)}
        </span>
      )}
      <span className="ml-auto flex items-center gap-2">
        <RetroButton variant="ghost" size="icon" onClick={onRules} title="Luật chơi" aria-label="Luật chơi"><Info className="size-5" /></RetroButton>
        <RetroButton variant="dangerOutline" size="icon" onClick={onExit} title="Về phòng đội" aria-label="Về phòng đội"><LogOut className="size-5" /></RetroButton>
      </span>
    </div>
  )
}
