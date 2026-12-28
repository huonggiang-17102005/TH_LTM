import { useCallback, useEffect, useRef, useState } from "react"
import { errorText, onPush } from "@/lib/api"
import { findMyTeam, loadInvites, loadMatchStatus, loadRequests, loadTeams } from "@/lib/teams"
import type { InviteInfo, JoinRequestInfo, MatchStatus, MemberInfo, TeamInfo } from "@/lib/types"

export type TeamState = {
  teams: TeamInfo[]
  myTeam: TeamInfo | null
  members: MemberInfo[]
  requests: JoinRequestInfo[]
  invites: InviteInfo[]
  status: MatchStatus
  loaded: boolean
}

const EMPTY: TeamState = {
  teams: [], myTeam: null, members: [], requests: [], invites: [], status: { kind: "waiting" }, loaded: false,
}

/**
 * Dữ liệu đội + trạng thái trận. Tự tải lại khi có push liên quan, và hỏi lại định kỳ
 * khi `polling` bật (server không báo cho mọi thành viên khi đội thay đổi).
 */
export function useTeam(userId: number | null, polling: boolean, onNotice: (text: string) => void) {
  // lưu kèm userId: đổi tài khoản thì dữ liệu cũ tự bị bỏ qua
  const [stored, setState] = useState<TeamState & { userId: number | null }>({ ...EMPTY, userId: null })
  const state = stored.userId === userId ? stored : EMPTY
  const [error, setError] = useState<string | null>(null)
  const noticeRef = useRef(onNotice)
  useEffect(() => {
    noticeRef.current = onNotice
  }, [onNotice])

  // nhiều lần tải có thể chạy chồng nhau (push, hỏi định kỳ, sau thao tác):
  // chỉ lần gọi mới nhất được ghi state, kẻo kết quả cũ (còn yêu cầu chờ duyệt) đè lên
  const seqRef = useRef(0)

  const reload = useCallback(async () => {
    if (!userId) return
    const seq = ++seqRef.current
    try {
      const teams = await loadTeams()
      const mine = await findMyTeam(userId, teams)
      const isLeader = mine?.team.leaderId === userId
      const [requests, invites, status] = await Promise.all([
        mine && isLeader ? loadRequests(mine.team.id) : Promise.resolve([]),
        mine ? Promise.resolve([]) : loadInvites(),
        loadMatchStatus(),
      ])
      if (seq !== seqRef.current) return
      setState({ userId, teams, myTeam: mine?.team ?? null, members: mine?.members ?? [], requests, invites, status, loaded: true })
      setError(null)
    } catch (e) {
      if (seq === seqRef.current) setError(errorText(e))
    }
  }, [userId])

  useEffect(() => {
    if (!userId) return
    void Promise.resolve().then(reload)
    return onPush((name, data) => {
      const say = (text: string) => noticeRef.current(text)
      if (name === "JOIN_REQ") say(`${data[3] || "Có người"} xin vào đội`)
      if (name === "TEAM_UPDATE") {
        const status = data[1]
        if (status === "approved") say("Bạn đã được duyệt vào đội!")
        if (status === "rejected") say("Yêu cầu vào đội bị từ chối.")
        if (status === "deleted") say("Đội đã bị giải tán.")
        if (status === "member_left") say("Một thành viên đã rời đội.")
      }
      if (name === "KICKED") say("Bạn đã bị xóa khỏi đội.")
      if (name === "INVITE_NEW") say(`${data[3]} mời bạn vào đội ${data[2]}`)
      if (name === "INVITE_RESULT") say(`${data[1]} đã ${data[2] === "1" ? "vào đội" : "từ chối lời mời"}`)
      if (["JOIN_REQ", "TEAM_UPDATE", "KICKED", "INVITE_NEW", "INVITE_RESULT", "MATCH_STARTED", "MATCH_END"].includes(name))
        void reload()
    })
  }, [userId, reload])

  useEffect(() => {
    if (!userId || !polling) return
    const timer = setInterval(() => void reload(), 8000)
    return () => clearInterval(timer)
  }, [userId, polling, reload])

  return { ...state, error, reload }
}
