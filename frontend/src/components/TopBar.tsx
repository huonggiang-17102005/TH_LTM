import { ArrowLeft, Info, LogOut } from "lucide-react"
import { Tag } from "@/components/Bits"
import { RetroButton } from "@/components/RetroButton"
import { Sprite } from "@/components/ui/Sprite"
import type { UserSession } from "@/lib/types"
import type { SpriteId } from "@/sprites"

/** Thanh trên cùng dùng chung cho Trang chủ, Tìm đội, Phòng đội */
export function TopBar({ user, showUser = true, team, isLeader, onBack, onRules, onLogout }: {
  user: UserSession
  /** Trang chủ đã có thẻ hồ sơ to nên ẩn tên người chơi ở đây */
  showUser?: boolean
  team?: { name: string; avatarId: SpriteId } | null
  isLeader?: boolean
  onBack?: () => void
  onRules: () => void
  onLogout: () => void
}) {
  return (
    <div className="flex w-full items-center justify-between gap-3 border-[3.5px] border-[#3b1d37] bg-[#fff6f9] px-3 py-2 shadow-[6px_6px_0px_#3b1d37] retro">
      <div className="flex min-w-0 items-center gap-3">
        {onBack && (
          <RetroButton variant="ghost" size="icon" onClick={onBack} title="Trang chủ" aria-label="Trang chủ">
            <ArrowLeft className="size-5" />
          </RetroButton>
        )}
        {showUser && <>
          <Sprite id={user.avatarId} scale={2} />
          <span className="truncate text-2xl font-bold text-foreground">{user.username}</span>
        </>}
        {team && (
          <span className="flex min-w-0 items-center gap-1.5 text-xl text-muted-foreground" title="Đội của bạn">
            {showUser && <span>·</span>}
            <Tag className="shrink-0">ĐỘI</Tag>
            <Sprite id={team.avatarId} scale={2} />
            <span className="truncate font-bold text-foreground">{team.name}</span>
            {isLeader && <Sprite id="ic_crown" scale={2} alt="Đội trưởng" />}
          </span>
        )}
      </div>
      <div className="flex items-center gap-2">
        <RetroButton variant="ghost" size="icon" onClick={onRules} title="Luật chơi" aria-label="Luật chơi">
          <Info className="size-5" />
        </RetroButton>
        <RetroButton variant="dangerOutline" size="icon" onClick={onLogout} title="Đăng xuất" aria-label="Đăng xuất">
          <LogOut className="size-5" />
        </RetroButton>
      </div>
    </div>
  )
}
