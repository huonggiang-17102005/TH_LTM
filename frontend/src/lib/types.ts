import type { SpriteId } from "@/sprites"

export interface UserSession {
  id: number
  username: string
  avatarId: SpriteId
}

export interface TeamInfo {
  id: number
  name: string
  leaderId: number
  avatarId: SpriteId
  memberCount: number
}

export interface MemberInfo {
  userId: number
  username: string
  avatarId: SpriteId
  isLeader: boolean
}

export interface JoinRequestInfo {
  id: number
  userId: number
  username: string
  avatarId: SpriteId
}

export interface InviteInfo {
  id: number
  teamId: number
  teamName: string
  from: string
}

/**
 * Trạng thái trận nhìn từ phía người chơi:
 * - waiting:  chưa có trận
 * - playing:  đang có trận và đội mình có trong trận
 * - locked:   đang có trận nhưng mình không chơi (chưa có đội / đội tạo sau)
 * - ended:    trận vừa kết thúc, còn xem được kết quả
 */
export type MatchStatus =
  | { kind: "waiting" }
  | { kind: "playing"; secondsLeft: number }
  | { kind: "locked" }
  | { kind: "ended" }
