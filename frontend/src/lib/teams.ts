import { call, errorCode } from "@/lib/api"
import type { InviteInfo, JoinRequestInfo, MatchStatus, MemberInfo, TeamInfo } from "@/lib/types"
import { toAvatar } from "@/sprites"

/** TEAM_LIST → count|id:tên:đội_trưởng:avatar:sĩ_số|... */
export async function loadTeams(): Promise<TeamInfo[]> {
  const res = await call("TEAM_LIST")
  const count = Number(res[0] || 0)
  const teams: TeamInfo[] = []
  for (let i = 1; i <= count && i < res.length; i++) {
    const [id, name, leaderId, avatarId, memberCount] = res[i].split(":")
    teams.push({ id: Number(id), name, leaderId: Number(leaderId), avatarId: toAvatar(avatarId), memberCount: Number(memberCount) })
  }
  return teams
}

/** TEAM_MEMBERS → count|uid:tên:avatar:là_đội_trưởng|... */
export async function loadMembers(teamId: number): Promise<MemberInfo[]> {
  const res = await call("TEAM_MEMBERS", teamId)
  const count = Number(res[0] || 0)
  const members: MemberInfo[] = []
  for (let i = 1; i <= count && i < res.length; i++) {
    const [uid, username, avatar, isLeader] = res[i].split(":")
    members.push({ userId: Number(uid), username, avatarId: toAvatar(avatar, "creature_slime"), isLeader: isLeader === "1" })
  }
  return members
}

/** TEAM_REQUESTS → count|id:uid:tên:avatar|... (chỉ đội trưởng gọi được) */
export async function loadRequests(teamId: number): Promise<JoinRequestInfo[]> {
  const res = await call("TEAM_REQUESTS", teamId)
  const count = Number(res[0] || 0)
  const list: JoinRequestInfo[] = []
  for (let i = 1; i <= count && i < res.length; i++) {
    const [id, uid, username, avatar] = res[i].split(":")
    list.push({ id: Number(id), userId: Number(uid), username, avatarId: toAvatar(avatar, "creature_slime") })
  }
  return list
}

/** INVITE_LIST → id|đội|tên_đội|người_mời|id|... */
export async function loadInvites(): Promise<InviteInfo[]> {
  return parseInvites(await call("INVITE_LIST"))
}

export function parseInvites(parts: string[]): InviteInfo[] {
  const list: InviteInfo[] = []
  for (let i = 0; i + 3 < parts.length; i += 4)
    list.push({ id: Number(parts[i]), teamId: Number(parts[i + 1]), teamName: parts[i + 2], from: parts[i + 3] })
  return list
}

/** Tìm đội của mình: server không có lệnh riêng nên hỏi thành viên từng đội */
export async function findMyTeam(userId: number, teams: TeamInfo[]) {
  for (const team of teams) {
    const members = await loadMembers(team.id)
    if (members.some((m) => m.userId === userId)) return { team, members }
  }
  return null
}

/**
 * Hỏi server trận đang ở trạng thái nào (backend không có lệnh riêng):
 * MAP_INFO chạy được → đang chơi; FORBIDDEN → có trận nhưng mình không chơi;
 * MATCH_NOT_RUNNING → chưa có trận, hoặc đã xong nếu MATCH_RESULT chạy được.
 */
export async function loadMatchStatus(): Promise<MatchStatus> {
  try {
    const [left] = await call("MAP_INFO")
    return { kind: "playing", secondsLeft: Number(left) }
  } catch (error) {
    if (errorCode(error) === "FORBIDDEN") return { kind: "locked" }
    if (errorCode(error) !== "MATCH_NOT_RUNNING") throw error
  }
  try {
    await call("MATCH_RESULT")
    return { kind: "ended" }
  } catch {
    return { kind: "waiting" }
  }
}
