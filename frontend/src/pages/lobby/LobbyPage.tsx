import { useCallback, useEffect, useState } from "react"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { RetroCard } from "@/components/ui/RetroCard"
import { ErrorAlert } from "@/components/ui/ErrorAlert"
import { Sprite } from "@/components/ui/Sprite"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { CREATURE_AVATARS, SPRITES, type SpriteId } from "@/sprites"
import { wsClient } from "@/lib/wsClient"

export interface UserSession {
  id: string
  username: string
  avatarId: SpriteId
}

interface TeamInfo {
  id: number
  name: string
  leaderId: string
  avatarId: SpriteId
  memberCount: number
}

interface MemberInfo {
  userId: string
  username: string
  avatarId: SpriteId
  isLeader: boolean
}

interface JoinRequestInfo {
  id: number
  userId: string
  username: string
  avatarId: SpriteId
}

interface LobbyPageProps {
  user: UserSession
  onLogout: () => void
  onEnterGame: (team: TeamInfo | null) => void
}

function toSpriteId(raw: string, fallback: SpriteId = "creature_knight"): SpriteId {
  return raw in SPRITES ? (raw as SpriteId) : fallback
}

export default function LobbyPage({ user, onLogout, onEnterGame }: LobbyPageProps) {
  const [teams, setTeams] = useState<TeamInfo[]>([])
  const [myTeam, setMyTeam] = useState<TeamInfo | null>(null)
  const [members, setMembers] = useState<MemberInfo[]>([])
  const [requests, setRequests] = useState<JoinRequestInfo[]>([])

  const [newTeamName, setNewTeamName] = useState("")
  const [selectedAvatar, setSelectedAvatar] = useState<SpriteId>("creature_knight")
  const [errorMsg, setErrorMsg] = useState<string | null>(null)
  const [noticeMsg, setNoticeMsg] = useState<string | null>(null)
  const [loading, setLoading] = useState(false)

  const loadLobbyData = useCallback(async () => {
    try {
      const res = await wsClient.sendCommand("TEAM_LIST")
      const count = Number(res[0] || 0)
      const parsedTeams: TeamInfo[] = []
      for (let i = 1; i <= count && i < res.length; i++) {
        const [id, name, leaderId, avatarId, memberCount] = res[i].split(":")
        parsedTeams.push({
          id: Number(id),
          name,
          leaderId: String(leaderId),
          avatarId: toSpriteId(avatarId, "creature_knight"),
          memberCount: Number(memberCount),
        })
      }
      setTeams(parsedTeams)

      // Tìm đội mà user hiện tại đang tham gia
      let foundTeam: TeamInfo | null = null
      for (const t of parsedTeams) {
        const mRes = await wsClient.sendCommand("TEAM_MEMBERS", [t.id])
        const mCount = Number(mRes[0] || 0)
        const parsedMembers: MemberInfo[] = []
        for (let i = 1; i <= mCount && i < mRes.length; i++) {
          const [uid, uname, uavatar, isLeader] = mRes[i].split(":")
          parsedMembers.push({
            userId: String(uid),
            username: uname,
            avatarId: toSpriteId(uavatar, "creature_slime"),
            isLeader: isLeader === "1",
          })
        }
        if (parsedMembers.some((m) => m.userId === user.id)) {
          foundTeam = t
          setMyTeam(t)
          setMembers(parsedMembers)
          if (t.leaderId === user.id) {
            const rRes = await wsClient.sendCommand("TEAM_REQUESTS", [t.id])
            const rCount = Number(rRes[0] || 0)
            const parsedReqs: JoinRequestInfo[] = []
            for (let i = 1; i <= rCount && i < rRes.length; i++) {
              const [rid, uid, uname, uavatar] = rRes[i].split(":")
              parsedReqs.push({
                id: Number(rid),
                userId: String(uid),
                username: uname,
                avatarId: toSpriteId(uavatar, "creature_slime"),
              })
            }
            setRequests(parsedReqs)
          } else {
            setRequests([])
          }
          break
        }
      }

      if (!foundTeam) {
        setMyTeam(null)
        setMembers([])
        setRequests([])
      }
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : "Không tải được danh sách đội")
    }
  }, [user.id])

  useEffect(() => {
    loadLobbyData()
    const unsub = wsClient.onPush((ev) => {
      if (ev.cmd === "PUSH_JOIN_REQ") {
        const [, , , reqUsername] = ev.data
        setNoticeMsg(`${reqUsername || "Một người chơi"} vừa xin vào đội của bạn!`)
        loadLobbyData()
      } else if (ev.cmd === "PUSH_TEAM_UPDATE") {
        const [, status] = ev.data
        if (status === "approved") setNoticeMsg("Yêu cầu vào đội của bạn đã được duyệt!")
        else if (status === "rejected") setNoticeMsg("Yêu cầu vào đội đã bị từ chối.")
        else if (status === "deleted") setNoticeMsg("Đội trưởng đã giải tán đội.")
        else if (status === "member_left") setNoticeMsg("Một thành viên vừa rời đội.")
        loadLobbyData()
      } else if (ev.cmd === "PUSH_KICKED") {
        setNoticeMsg("Bạn đã bị xóa khỏi đội.")
        loadLobbyData()
      }
    })
    return unsub
  }, [loadLobbyData])

  async function handleCreateTeam(e: React.FormEvent) {
    e.preventDefault()
    if (!newTeamName.trim()) {
      setErrorMsg("Vui lòng nhập tên đội.")
      return
    }
    setLoading(true)
    setErrorMsg(null)
    try {
      await wsClient.sendCommand("TEAM_CREATE", [newTeamName.trim(), selectedAvatar])
      setNewTeamName("")
      setNoticeMsg("Tạo đội thành công!")
      await loadLobbyData()
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : "Không thể tạo đội")
    } finally {
      setLoading(false)
    }
  }

  async function handleJoinRequest(teamId: number) {
    setLoading(true)
    setErrorMsg(null)
    try {
      await wsClient.sendCommand("TEAM_JOIN_REQ", [teamId])
      setNoticeMsg("Đã gửi yêu cầu tham gia đội. Chờ đội trưởng duyệt!")
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : "Không thể gửi yêu cầu")
    } finally {
      setLoading(false)
    }
  }

  async function handleApprove(reqId: number) {
    setLoading(true)
    setErrorMsg(null)
    try {
      await wsClient.sendCommand("TEAM_JOIN_APPROVE", [reqId])
      setNoticeMsg("Đã duyệt thành viên mới!")
      await loadLobbyData()
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : "Không thể duyệt yêu cầu")
    } finally {
      setLoading(false)
    }
  }

  async function handleReject(reqId: number) {
    setLoading(true)
    setErrorMsg(null)
    try {
      await wsClient.sendCommand("TEAM_JOIN_REJECT", [reqId])
      setNoticeMsg("Đã từ chối yêu cầu.")
      await loadLobbyData()
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : "Không thể từ chối")
    } finally {
      setLoading(false)
    }
  }

  async function handleKick(targetUserId: string) {
    if (!myTeam) return
    setLoading(true)
    setErrorMsg(null)
    try {
      await wsClient.sendCommand("TEAM_KICK", [myTeam.id, targetUserId])
      setNoticeMsg("Đã xóa thành viên khỏi đội.")
      await loadLobbyData()
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : "Không thể xóa thành viên")
    } finally {
      setLoading(false)
    }
  }

  async function handleLeave() {
    if (!myTeam) return
    setLoading(true)
    setErrorMsg(null)
    try {
      await wsClient.sendCommand("TEAM_LEAVE", [myTeam.id])
      setNoticeMsg("Bạn đã rời đội.")
      await loadLobbyData()
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : "Không thể rời đội")
    } finally {
      setLoading(false)
    }
  }

  async function handleDeleteTeam() {
    if (!myTeam) return
    setLoading(true)
    setErrorMsg(null)
    try {
      await wsClient.sendCommand("TEAM_DELETE", [myTeam.id])
      setNoticeMsg("Đã giải tán đội.")
      await loadLobbyData()
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : "Không thể xóa đội")
    } finally {
      setLoading(false)
    }
  }

  const isLeader = myTeam !== null && myTeam.leaderId === user.id

  return (
    <RetroBackground className="justify-start pt-6 pb-10">
      <div className="w-full max-w-5xl flex flex-col gap-5">
        {/* Top Bar */}
        <RetroCard className="p-4 flex flex-wrap items-center justify-between gap-4">
          <div className="flex items-center gap-3">
            <Sprite id={user.avatarId} scale={3} />
            <div className="flex flex-col">
              <span className="text-2xl font-bold text-foreground retro leading-none">
                {user.username}
              </span>
              <span className="text-base text-muted-foreground retro">
                {myTeam ? `Đội: ${myTeam.name}` : "Chưa có đội"}
              </span>
            </div>
          </div>

          <div className="flex items-center gap-3">
            <Button
              type="button"
              onClick={() => onEnterGame(myTeam)}
              disabled={!myTeam}
              className="h-auto bg-primary hover:bg-primary/90 rounded-none border-[2.5px] border-foreground shadow-[3px_3px_0px_#3b1d37] px-4 py-1.5 text-xl font-bold text-primary-foreground retro cursor-pointer disabled:opacity-50"
            >
              VÀO TRẬN
            </Button>
            <Button
              type="button"
              variant="outline"
              onClick={onLogout}
              className="h-auto bg-white hover:bg-[#ffe4ef] rounded-none border-[2.5px] border-foreground px-3 py-1.5 text-lg font-bold text-foreground retro cursor-pointer"
            >
              ĐĂNG XUẤT
            </Button>
          </div>
        </RetroCard>

        {/* Thông báo push / lỗi */}
        {noticeMsg && (
          <div className="border-[2.5px] border-foreground bg-[#e6f4ea] px-4 py-2 text-lg font-bold text-foreground retro flex items-center justify-between">
            <span>{noticeMsg}</span>
            <button
              type="button"
              onClick={() => setNoticeMsg(null)}
              className="text-sm underline cursor-pointer"
            >
              Đóng
            </button>
          </div>
        )}
        <ErrorAlert>{errorMsg}</ErrorAlert>

        {/* Main 2-column grid */}
        <div className="grid grid-cols-1 md:grid-cols-2 gap-5 items-start">
          {/* Cột trái: Danh sách đội + Tạo đội */}
          <div className="flex flex-col gap-5">
            {!myTeam && (
              <RetroCard className="p-5 flex flex-col gap-4">
                <h2 className="text-2xl font-bold text-primary retro">
                  TẠO ĐỘI MỚI
                </h2>
                <form onSubmit={handleCreateTeam} className="flex flex-col gap-3">
                  <Input
                    type="text"
                    placeholder="Nhập tên đội (vd: Bạch Hổ)"
                    value={newTeamName}
                    onChange={(e) => setNewTeamName(e.target.value)}
                    className="h-auto bg-white border-[2.5px] border-foreground rounded-none px-3 py-1.5 text-lg retro"
                  />
                  <div className="flex flex-col gap-1.5">
                    <span className="text-base font-bold text-foreground retro">
                      Chọn biểu tượng đội:
                    </span>
                    <div className="flex flex-wrap gap-2">
                      {CREATURE_AVATARS.map((av) => (
                        <button
                          key={av}
                          type="button"
                          onClick={() => setSelectedAvatar(av)}
                          className={`p-1.5 border-[2.5px] cursor-pointer ${
                            selectedAvatar === av
                              ? "border-primary bg-[#fecbdf]"
                              : "border-foreground bg-white"
                          }`}
                        >
                          <Sprite id={av} scale={2} />
                        </button>
                      ))}
                    </div>
                  </div>
                  <Button
                    type="submit"
                    disabled={loading}
                    className="h-auto bg-primary hover:bg-primary/90 rounded-none border-[2.5px] border-foreground shadow-[3px_3px_0px_#3b1d37] py-1.5 text-xl font-bold text-primary-foreground retro cursor-pointer"
                  >
                    TẠO ĐỘI
                  </Button>
                </form>
              </RetroCard>
            )}

            <RetroCard className="p-5 flex flex-col gap-3">
              <div className="flex items-center justify-between">
                <h2 className="text-2xl font-bold text-foreground retro">
                  DANH SÁCH ĐỘI ({teams.length})
                </h2>
                <Button
                  type="button"
                  variant="ghost"
                  onClick={loadLobbyData}
                  className="h-auto px-2 py-1 text-base font-bold retro border-[2px] border-foreground rounded-none bg-white cursor-pointer"
                >
                  LÀM MỚI
                </Button>
              </div>

              {teams.length === 0 ? (
                <p className="text-lg text-muted-foreground retro">
                  Chưa có đội nào. Hãy tạo đội đầu tiên!
                </p>
              ) : (
                <div className="flex flex-col gap-2.5">
                  {teams.map((t) => {
                    const isFull = t.memberCount >= 3
                    const isMine = myTeam?.id === t.id
                    return (
                      <div
                        key={t.id}
                        className="flex items-center justify-between border-[2.5px] border-foreground bg-white p-2.5"
                      >
                        <div className="flex items-center gap-3">
                          <Sprite id={t.avatarId} scale={2} />
                          <div className="flex flex-col">
                            <span className="text-xl font-bold text-foreground retro leading-tight">
                              {t.name}
                            </span>
                            <span className="text-sm text-muted-foreground retro">
                              Thành viên: {t.memberCount}/3
                            </span>
                          </div>
                        </div>

                        {isMine ? (
                          <span className="px-2 py-0.5 bg-[#fecbdf] border-[2px] border-foreground text-base font-bold retro">
                            ĐỘI CỦA BẠN
                          </span>
                        ) : !myTeam ? (
                          <Button
                            type="button"
                            disabled={isFull || loading}
                            onClick={() => handleJoinRequest(t.id)}
                            className="h-auto px-3 py-1 bg-primary text-primary-foreground rounded-none border-[2px] border-foreground text-base font-bold retro cursor-pointer disabled:opacity-50"
                          >
                            {isFull ? "ĐÃ ĐẦY" : "XIN VÀO"}
                          </Button>
                        ) : null}
                      </div>
                    )
                  })}
                </div>
              )}
            </RetroCard>
          </div>

          {/* Cột phải: Chi tiết đội của tôi & Duyệt yêu cầu */}
          <div className="flex flex-col gap-5">
            <RetroCard className="p-5 flex flex-col gap-4">
              <h2 className="text-2xl font-bold text-foreground retro">
                ĐỘI CỦA TÔI
              </h2>

              {!myTeam ? (
                <p className="text-lg text-muted-foreground retro">
                  Bạn chưa tham gia đội nào. Hãy tạo đội mới hoặc gửi yêu cầu tham
                  gia một đội ở danh sách bên cạnh (tối đa 3 thành viên/đội).
                </p>
              ) : (
                <>
                  <div className="flex items-center justify-between border-[2.5px] border-foreground bg-[#fecbdf] p-3">
                    <div className="flex items-center gap-3">
                      <Sprite id={myTeam.avatarId} scale={3} />
                      <div>
                        <div className="text-2xl font-bold text-foreground retro leading-none">
                          {myTeam.name}
                        </div>
                        <div className="text-base text-foreground retro">
                          Sĩ số: {members.length}/3
                        </div>
                      </div>
                    </div>
                    {isLeader ? (
                      <Button
                        type="button"
                        disabled={loading}
                        onClick={handleDeleteTeam}
                        className="h-auto px-3 py-1 bg-destructive text-white rounded-none border-[2px] border-foreground text-base font-bold retro cursor-pointer"
                      >
                        XÓA ĐỘI
                      </Button>
                    ) : (
                      <Button
                        type="button"
                        disabled={loading}
                        onClick={handleLeave}
                        className="h-auto px-3 py-1 bg-white text-foreground rounded-none border-[2px] border-foreground text-base font-bold retro cursor-pointer"
                      >
                        RỜI ĐỘI
                      </Button>
                    )}
                  </div>

                  <div className="flex flex-col gap-2">
                    <span className="text-lg font-bold text-foreground retro">
                      Thành viên:
                    </span>
                    {members.map((m) => (
                      <div
                        key={m.userId}
                        className="flex items-center justify-between border-[2px] border-foreground bg-white px-3 py-2"
                      >
                        <div className="flex items-center gap-2.5">
                          <Sprite id={m.avatarId} scale={2} />
                          <span className="text-lg font-bold text-foreground retro">
                            {m.username}
                          </span>
                          {m.isLeader && (
                            <span className="px-1.5 py-0.5 bg-primary text-primary-foreground text-xs font-bold retro">
                              ĐỘI TRƯỞNG
                            </span>
                          )}
                        </div>
                        {isLeader && !m.isLeader && (
                          <Button
                            type="button"
                            disabled={loading}
                            onClick={() => handleKick(m.userId)}
                            className="h-auto px-2.5 py-0.5 bg-destructive text-white rounded-none border-[2px] border-foreground text-sm font-bold retro cursor-pointer"
                          >
                            XÓA
                          </Button>
                        )}
                      </div>
                    ))}
                  </div>
                </>
              )}
            </RetroCard>

            {isLeader && (
              <RetroCard className="p-5 flex flex-col gap-3">
                <h2 className="text-2xl font-bold text-primary retro">
                  YÊU CẦU THAM GIA ({requests.length})
                </h2>
                {requests.length === 0 ? (
                  <p className="text-lg text-muted-foreground retro">
                    Chưa có yêu cầu nào đang chờ duyệt.
                  </p>
                ) : (
                  <div className="flex flex-col gap-2">
                    {requests.map((r) => (
                      <div
                        key={r.id}
                        className="flex items-center justify-between border-[2px] border-foreground bg-white px-3 py-2"
                      >
                        <div className="flex items-center gap-2.5">
                          <Sprite id={r.avatarId} scale={2} />
                          <span className="text-lg font-bold text-foreground retro">
                            {r.username}
                          </span>
                        </div>
                        <div className="flex items-center gap-2">
                          <Button
                            type="button"
                            disabled={loading}
                            onClick={() => handleApprove(r.id)}
                            className="h-auto px-2.5 py-1 bg-[#38b764] text-white rounded-none border-[2px] border-foreground text-sm font-bold retro cursor-pointer"
                          >
                            DUYỆT
                          </Button>
                          <Button
                            type="button"
                            disabled={loading}
                            onClick={() => handleReject(r.id)}
                            className="h-auto px-2.5 py-1 bg-destructive text-white rounded-none border-[2px] border-foreground text-sm font-bold retro cursor-pointer"
                          >
                            TỪ CHỐI
                          </Button>
                        </div>
                      </div>
                    ))}
                  </div>
                )}
              </RetroCard>
            )}
          </div>
        </div>
      </div>
    </RetroBackground>
  )
}
