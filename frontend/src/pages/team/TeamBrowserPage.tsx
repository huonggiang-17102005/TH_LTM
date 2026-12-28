import { useEffect, useState } from "react"
import { Clock, Mail, RefreshCw, Timer, Users } from "lucide-react"
import { CardTitle, Tag } from "@/components/Bits"
import { RetroButton } from "@/components/RetroButton"
import { Input } from "@/components/ui/input"
import { RetroCard } from "@/components/ui/RetroCard"
import { Sprite } from "@/components/ui/Sprite"
import { call, errorText, onPush } from "@/lib/api"
import { TEAM_SIZE_MAX, formatTime } from "@/lib/gameData"
import type { InviteInfo, MatchStatus, TeamInfo } from "@/lib/types"
import { AVATAR_NAMES, CREATURE_AVATARS, type SpriteId } from "@/sprites"

export default function TeamBrowserPage({ teams, invites, status, onChanged, onNotice, onError }: {
  teams: TeamInfo[]
  invites: InviteInfo[]
  status: MatchStatus
  onChanged: () => void
  onNotice: (text: string) => void
  onError: (text: string) => void
}) {
  const [name, setName] = useState("")
  const [avatar, setAvatar] = useState<SpriteId>("creature_knight")
  const [pending, setPending] = useState<Set<number>>(new Set())   // đội mình đã xin vào (chỉ nhớ trong phiên)
  const [busy, setBusy] = useState(false)

  // bị từ chối → đội đó hiện lại nút xin vào ngay
  useEffect(() => onPush((name, data) => {
    if (name === "TEAM_UPDATE" && data[1] === "rejected") {
      const teamId = Number(data[0])
      setPending((s) => {
        const next = new Set(s)
        next.delete(teamId)
        return next
      })
    }
  }), [])

  async function run(action: () => Promise<unknown>, success?: string) {
    setBusy(true)
    try {
      await action()
      if (success) onNotice(success)
      onChanged()
    } catch (e) {
      onError(errorText(e))
    } finally {
      setBusy(false)
    }
  }

  const createTeam = (e: React.FormEvent) => {
    e.preventDefault()
    const n = name.trim()
    if (!n) return onError("Nhập tên đội.")
    if (n.includes("|") || n.includes(":")) return onError("Tên đội không được có | hoặc :")
    void run(() => call("TEAM_CREATE", n, avatar).then(() => setName("")), "Đã tạo đội. Bạn là đội trưởng!")
  }

  const requestJoin = (teamId: number) =>
    run(() => call("TEAM_JOIN_REQ", teamId).then(() => setPending((s) => new Set(s).add(teamId))), "Đã xin vào. Chờ đội trưởng duyệt.")

  const replyInvite = (id: number, accept: boolean) =>
    run(() => call("INVITE_REPLY", id, accept ? 1 : 0), accept ? "Đã vào đội!" : undefined)

  return (
    <div className="flex w-full flex-col gap-5">
      {invites.length > 0 && (
        <RetroCard className="flex flex-col gap-3 p-4">
          <CardTitle><Mail className="size-6" /> {invites.length}</CardTitle>
          {invites.map((inv) => (
            <div key={inv.id} className="flex flex-wrap items-center justify-between gap-3 border-[2px] border-foreground bg-white px-3 py-2 text-lg retro">
              <span><b>{inv.teamName}</b> · {inv.from}</span>
              <span className="flex gap-2">
                <RetroButton variant="success" size="sm" disabled={busy} onClick={() => void replyInvite(inv.id, true)}>Đồng ý</RetroButton>
                <RetroButton variant="dangerOutline" size="sm" disabled={busy} onClick={() => void replyInvite(inv.id, false)}>Từ chối</RetroButton>
              </span>
            </div>
          ))}
        </RetroCard>
      )}

      <div className="grid grid-cols-1 items-start gap-5 md:grid-cols-[3fr_2fr]">
        <RetroCard className="flex flex-col gap-3 p-5">
          <CardTitle right={
            <RetroButton variant="ghost" size="icon" onClick={onChanged} title="Làm mới" aria-label="Làm mới"><RefreshCw className="size-4" /></RetroButton>
          }>ĐỘI ({teams.length})</CardTitle>

          {teams.length === 0 && <p className="text-lg text-muted-foreground retro">Chưa có đội nào.</p>}
          {teams.map((t) => {
            const full = t.memberCount >= TEAM_SIZE_MAX
            return (
              <div key={t.id} className="flex items-center justify-between gap-3 border-[2.5px] border-foreground bg-white p-2.5 retro">
                <span className="flex min-w-0 items-center gap-3">
                  <Sprite id={t.avatarId} scale={2} />
                  <span className="truncate text-xl font-bold text-foreground">{t.name}</span>
                </span>
                <span className="flex shrink-0 items-center gap-3">
                  <span className="flex items-center gap-1 text-lg text-muted-foreground" title="Sĩ số"><Users className="size-4" />{t.memberCount}/{TEAM_SIZE_MAX}</span>
                  {pending.has(t.id)
                    ? <span title="Chờ đội trưởng duyệt" className="text-primary"><Clock className="size-5" /></span>
                    : full
                      ? <Tag tone="muted">ĐẦY</Tag>
                      : <RetroButton variant="primary" size="sm" disabled={busy} onClick={() => void requestJoin(t.id)}>Xin vào</RetroButton>}
                </span>
              </div>
            )
          })}
        </RetroCard>

        <RetroCard className="flex flex-col gap-3 p-5">
          <CardTitle>TẠO ĐỘI</CardTitle>
          <form onSubmit={createTeam} className="flex flex-col gap-3">
            <Input type="text" placeholder="Tên đội" value={name} maxLength={32} onChange={(e) => setName(e.target.value)}
              className="h-auto rounded-none border-[2.5px] border-foreground bg-white px-3 py-1.5 text-lg retro" />
            <div className="grid grid-cols-6 gap-1.5" role="radiogroup" aria-label="Biểu tượng đội">
              {CREATURE_AVATARS.map((av) => (
                <button key={av} type="button" role="radio" aria-checked={avatar === av} title={AVATAR_NAMES[av]} onClick={() => setAvatar(av)}
                  className={`flex justify-center border-[2.5px] p-1 cursor-pointer ${avatar === av ? "border-primary bg-[#fecbdf]" : "border-foreground bg-white"}`}>
                  <Sprite id={av} scale={2} />
                </button>
              ))}
            </div>
            <RetroButton type="submit" variant="primary" disabled={busy}>TẠO</RetroButton>
          </form>
        </RetroCard>
      </div>

      {(status.kind === "playing" || status.kind === "locked") && (
        <div className="flex items-center gap-2 border-[2.5px] border-foreground bg-[#fff0f6] px-4 py-2 text-lg text-foreground retro">
          <Tag tone="primary">ĐANG ĐẤU</Tag>
          {status.kind === "playing" && <span className="flex items-center gap-1"><Timer className="size-4" />{formatTime(status.secondsLeft)}</span>}
          <span>· đội mới chơi từ trận sau</span>
        </div>
      )}
    </div>
  )
}
