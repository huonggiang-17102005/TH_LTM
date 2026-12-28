import { useState } from "react"
import { Logo } from "@/components/Bits"
import { RetroButton } from "@/components/RetroButton"
import { TopBar } from "@/components/TopBar"
import { Dialog, DialogContent, DialogFooter, DialogHeader, DialogTitle } from "@/components/ui/8bit/dialog"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { RetroCard } from "@/components/ui/RetroCard"
import { Sprite } from "@/components/ui/Sprite"
import type { MatchStatus, TeamInfo, UserSession } from "@/lib/types"
import { AVATAR_NAMES, CREATURE_AVATARS, type SpriteId } from "@/sprites"

export default function HomePage({ user, myTeam, onPlay, onRules, onLogout, onChangeAvatar }: {
  user: UserSession
  myTeam: TeamInfo | null
  status: MatchStatus
  onPlay: () => void
  onRules: () => void
  onLogout: () => void
  onChangeAvatar: (avatar: SpriteId) => void
}) {
  const [profileOpen, setProfileOpen] = useState(false)

  return (
    <RetroBackground className="justify-start gap-6 pt-6">
      <div className="w-full max-w-3xl">
        <TopBar user={user} showUser={false} team={myTeam} isLeader={myTeam?.leaderId === user.id} onRules={onRules} onLogout={onLogout} />
      </div>

      <Logo />

      <RetroCard className="flex w-full max-w-[400px] flex-col items-center gap-4 p-6">
        <button type="button" onClick={() => setProfileOpen(true)} title="Đổi linh vật"
          className="border-[2.5px] border-foreground bg-white p-2 cursor-pointer hover:bg-[#fff0f6]">
          <Sprite id={user.avatarId} scale={4} />
        </button>
        <span className="text-3xl font-bold text-foreground retro">{user.username}</span>

        <RetroButton variant="primary" size="lg" className="w-full py-3" onClick={onPlay}>⚔ CHƠI</RetroButton>
      </RetroCard>

      <Dialog open={profileOpen} onOpenChange={setProfileOpen}>
        <DialogContent font="retro" className="p-6 sm:max-w-sm">
          <DialogHeader>
            <DialogTitle className="text-center text-2xl font-bold text-primary">LINH VẬT</DialogTitle>
          </DialogHeader>
          <div className="grid grid-cols-3 gap-2">
            {CREATURE_AVATARS.map((av) => (
              <button key={av} type="button" onClick={() => onChangeAvatar(av)}
                className={`flex flex-col items-center gap-1 border-[2px] p-2 cursor-pointer ${av === user.avatarId ? "border-primary bg-[#ffc9de]" : "border-foreground bg-white hover:bg-[#fff0f6]"}`}>
                <Sprite id={av} scale={3} />
                <span className="text-sm font-bold text-foreground retro">{AVATAR_NAMES[av]}</span>
              </button>
            ))}
          </div>
          <DialogFooter>
            <RetroButton variant="primary" className="w-full" onClick={() => setProfileOpen(false)}>XONG</RetroButton>
          </DialogFooter>
        </DialogContent>
      </Dialog>
    </RetroBackground>
  )
}
