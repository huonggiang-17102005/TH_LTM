import { useState } from "react"
import { Lock, Mail, Timer, Users, X } from "lucide-react"
import { CardTitle, Tag, Tip } from "@/components/Bits"
import { ConfirmDialog } from "@/components/ConfirmDialog"
import { RetroButton } from "@/components/RetroButton"
import { Input } from "@/components/ui/input"
import { RetroCard } from "@/components/ui/RetroCard"
import { Sprite } from "@/components/ui/Sprite"
import { call, errorText } from "@/lib/api"
import { MIN_TEAMS, TEAM_SIZE_MAX, formatTime } from "@/lib/gameData"
import type { JoinRequestInfo, MatchStatus, MemberInfo, TeamInfo, UserSession } from "@/lib/types"

/** Dải trạng thái trận: luôn ở trên cùng phòng đội */
function MatchBanner({ status, isLeader, leaderName, teamCount, busy, onStart, onEnter, onResult }: {
  status: MatchStatus
  isLeader: boolean
  leaderName: string
  teamCount: number
  busy: boolean
  onStart: () => void
  onEnter: () => void
  onResult: () => void
}) {
  const enough = teamCount >= MIN_TEAMS
  let tag: React.ReactNode
  let text: React.ReactNode
  let action: React.ReactNode = null

  if (status.kind === "playing") {
    tag = <Tag tone="primary">ĐANG ĐẤU</Tag>
    text = <span className="flex items-center gap-1"><Timer className="size-5" />{formatTime(status.secondsLeft)}</span>
    action = <RetroButton variant="primary" size="lg" onClick={onEnter}>VÀO TRẬN</RetroButton>
  } else if (status.kind === "locked") {
    tag = <Tag tone="primary">ĐANG ĐẤU</Tag>
    text = "Đội bạn chơi từ trận sau"
  } else {
    tag = status.kind === "ended" ? <Tag tone="success">XONG</Tag> : <Tag>CHỜ</Tag>
    if (status.kind === "ended")
      action = <RetroButton variant="secondary" onClick={onResult}><Sprite id="ic_trophy" scale={2} /> Kết quả</RetroButton>
    if (isLeader) {
      text = (
        <span className="flex items-center gap-1.5">
          <Users className="size-5" /> {teamCount} đội
          {!enough && <span className="text-muted-foreground">· cần ≥ {MIN_TEAMS}</span>}
          <Tip text="Cần ít nhất 2 đội (đội 1 người vẫn tính). Bắt đầu là TẤT CẢ các đội cùng vào trận 4 giờ." />
        </span>
      )
      action = <>
        {action}
        <RetroButton variant="primary" size="lg" disabled={!enough || busy} onClick={onStart}>
          {!enough && <Lock className="size-5" />} ⚔ {status.kind === "ended" ? "TRẬN MỚI" : "BẮT ĐẦU"}
        </RetroButton>
      </>
    } else {
      text = `Chờ ${leaderName} bắt đầu…`
    }
  }

  return (
    <RetroCard className="flex flex-wrap items-center justify-between gap-3 p-4">
      <span className="flex items-center gap-3 text-xl text-foreground retro">{tag}{text}</span>
      <span className="flex items-center gap-2">{action}</span>
    </RetroCard>
  )
}

export default function TeamRoomPage({ user, team, members, requests, teams, status, onChanged, onNotice, onError, onEnterMatch, onShowResult }: {
  user: UserSession
  team: TeamInfo
  members: MemberInfo[]
  requests: JoinRequestInfo[]
  teams: TeamInfo[]
  status: MatchStatus
  onChanged: () => void
  onNotice: (text: string) => void
  onError: (text: string) => void
  onEnterMatch: () => void
  onShowResult: () => void
}) {
  const [inviteName, setInviteName] = useState("")
  const [busy, setBusy] = useState(false)
  const [confirm, setConfirm] = useState<null | "leave" | "delete">(null)
  // yêu cầu đã duyệt/từ chối: ẩn ngay, không chờ tải lại
  const [handled, setHandled] = useState<Set<number>>(new Set())
  const openRequests = requests.filter((r) => !handled.has(r.id))
  const hide = (id: number) => setHandled((s) => new Set(s).add(id))

  const isLeader = team.leaderId === user.id
  const matchOn = status.kind === "playing" || status.kind === "locked"   // khóa đổi đội khi đang đấu
  const leaderName = members.find((m) => m.isLeader)?.username ?? "đội trưởng"
  const emptySlots = Math.max(0, TEAM_SIZE_MAX - members.length)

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

  const invite = (e: React.FormEvent) => {
    e.preventDefault()
    const n = inviteName.trim()
    if (!n) return
    void run(() => call("TEAM_INVITE", n).then(() => setInviteName("")), `Đã mời ${n}.`)
  }

  const lockedTitle = matchOn ? "Đang thi đấu" : undefined

  return (
    <div className="flex w-full flex-col gap-5">
      <MatchBanner status={status} isLeader={isLeader} leaderName={leaderName} teamCount={teams.length} busy={busy}
        onStart={() => void run(() => call("MATCH_START"))} onEnter={onEnterMatch} onResult={onShowResult} />

      <div className="grid grid-cols-1 items-start gap-5 md:grid-cols-[3fr_2fr]">
        <RetroCard className="flex flex-col gap-3 p-5">
          <CardTitle>
            <Sprite id={team.avatarId} scale={2} /> {team.name}
            <span className="flex items-center gap-1 text-lg font-normal text-muted-foreground"><Users className="size-4" />{members.length}/{TEAM_SIZE_MAX}</span>
          </CardTitle>

          {members.map((m) => (
            <div key={m.userId} className="flex items-center justify-between gap-2 border-[2px] border-foreground bg-white px-3 py-2 retro">
              <span className="flex items-center gap-2.5 text-lg font-bold text-foreground">
                <Sprite id={m.avatarId} scale={2} /> {m.username}
                {m.isLeader && <Sprite id="ic_crown" scale={2} alt="Đội trưởng" />}
              </span>
              {isLeader && !m.isLeader && (
                <RetroButton variant="danger" size="icon" disabled={busy || matchOn} title={lockedTitle ?? "Xóa khỏi đội"}
                  aria-label="Xóa khỏi đội" onClick={() => void run(() => call("TEAM_KICK", team.id, m.userId), `Đã xóa ${m.username}.`)}>
                  {matchOn ? <Lock className="size-4" /> : <X className="size-4" />}
                </RetroButton>
              )}
            </div>
          ))}

          {Array.from({ length: emptySlots }, (_, i) => (
            <div key={`empty-${i}`} className="flex items-center gap-2 border-[2px] border-dashed border-foreground/50 bg-[#fff0f6] px-3 py-2 retro">
              {isLeader && i === 0 && !matchOn ? (
                <form onSubmit={invite} className="flex w-full items-center gap-2">
                  <Input value={inviteName} placeholder="Tên người chơi" maxLength={32} onChange={(e) => setInviteName(e.target.value)}
                    className="h-auto flex-1 rounded-none border-[2px] border-foreground bg-white px-2 py-1 text-lg retro" />
                  <RetroButton type="submit" variant="primary" size="sm" disabled={busy || !inviteName.trim()}>Mời</RetroButton>
                </form>
              ) : (
                <span className="text-lg text-muted-foreground">░ Trống</span>
              )}
            </div>
          ))}
        </RetroCard>

        {isLeader && (
          <RetroCard className="flex flex-col gap-3 p-5">
            <CardTitle><Mail className="size-6" /> {openRequests.length}</CardTitle>
            {openRequests.length === 0 && <p className="text-lg text-muted-foreground retro">Chưa có ai xin vào.</p>}
            {openRequests.map((r) => (
              <div key={r.id} className="flex items-center justify-between gap-2 border-[2px] border-foreground bg-white px-3 py-2 retro">
                <span className="flex items-center gap-2 text-lg font-bold text-foreground"><Sprite id={r.avatarId} scale={2} /> {r.username}</span>
                <span className="flex gap-2">
                  <RetroButton variant="success" size="sm" disabled={busy || matchOn} title={lockedTitle}
                    onClick={() => void run(() => call("TEAM_JOIN_APPROVE", r.id).then(() => hide(r.id)), `Đã duyệt ${r.username}.`)}>Duyệt</RetroButton>
                  <RetroButton variant="dangerOutline" size="sm" disabled={busy}
                    onClick={() => void run(() => call("TEAM_JOIN_REJECT", r.id).then(() => hide(r.id)))}>Từ chối</RetroButton>
                </span>
              </div>
            ))}
          </RetroCard>
        )}
      </div>

      <div className="flex justify-end">
        <RetroButton variant="dangerOutline" disabled={busy || matchOn} title={lockedTitle} onClick={() => setConfirm(isLeader ? "delete" : "leave")}>
          {matchOn && <Lock className="size-4" />} {isLeader ? "Giải tán đội" : "Rời đội"}
        </RetroButton>
      </div>

      <ConfirmDialog
        open={confirm !== null}
        title={confirm === "delete" ? "Giải tán đội?" : "Rời đội?"}
        text={confirm === "delete" ? "Mọi thành viên sẽ bị đưa ra khỏi đội." : undefined}
        confirmLabel={confirm === "delete" ? "Giải tán" : "Rời đội"}
        onCancel={() => setConfirm(null)}
        onConfirm={() => {
          const what = confirm
          setConfirm(null)
          void run(() => call(what === "delete" ? "TEAM_DELETE" : "TEAM_LEAVE", team.id), what === "delete" ? "Đã giải tán đội." : "Đã rời đội.")
        }}
      />
    </div>
  )
}
