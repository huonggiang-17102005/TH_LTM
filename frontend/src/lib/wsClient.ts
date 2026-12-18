import type { RealtimeChannel } from "@supabase/supabase-js"
import { isSupabaseConfigured, supabase } from "@/lib/supabase"

export interface PushEvent {
  type: "push"
  cmd: string
  data: string[]
}

interface ResponseEvent {
  type: "response"
  ok: boolean
  reqId: string
  data?: string[]
  code?: string
  message?: string
}

type PushListener = (event: PushEvent) => void

function toAuthEmail(usernameOrEmail: string): string {
  const clean = usernameOrEmail.trim()
  if (clean.includes("@")) return clean
  return `${clean.toLowerCase()}@quizcastle.local`
}

class WsClient {
  private ws: WebSocket | null = null
  private connectPromise: Promise<void> | null = null
  private pending = new Map<
    string,
    { resolve: (data: string[]) => void; reject: (err: Error) => void }
  >()
  private listeners = new Set<PushListener>()
  private seq = 1
  private url: string
  private realtimeChannel: RealtimeChannel | null = null

  constructor() {
    this.url =
      (import.meta as unknown as { env?: Record<string, string> }).env
        ?.VITE_WS_URL || "ws://localhost:8080"
  }

  private emitPush(cmd: string, data: string[]) {
    const ev: PushEvent = { type: "push", cmd, data }
    for (const fn of this.listeners) {
      fn(ev)
    }
  }

  private ensureSupabaseRealtime() {
    const sb = supabase
    if (!sb || this.realtimeChannel) return

    this.realtimeChannel = sb
      .channel("quiz-castle-lobby")
      .on(
        "postgres_changes",
        { event: "*", schema: "public", table: "teams" },
        (payload) => {
          if (payload.eventType === "DELETE") {
            const oldRow = payload.old as { id?: number }
            this.emitPush("PUSH_TEAM_UPDATE", [String(oldRow.id || 0), "deleted"])
          } else {
            const row = payload.new as { id?: number }
            this.emitPush("PUSH_TEAM_UPDATE", [String(row.id || 0), "updated"])
          }
        }
      )
      .on(
        "postgres_changes",
        { event: "*", schema: "public", table: "team_members" },
        (payload) => {
          if (payload.eventType === "DELETE") {
            const oldRow = payload.old as { team_id?: number; user_id?: string }
            this.emitPush("PUSH_TEAM_UPDATE", [
              String(oldRow.team_id || 0),
              "member_left",
              String(oldRow.user_id || ""),
            ])
          } else {
            const row = payload.new as { team_id?: number }
            this.emitPush("PUSH_TEAM_UPDATE", [String(row.team_id || 0), "approved"])
          }
        }
      )
      .on(
        "postgres_changes",
        { event: "INSERT", schema: "public", table: "team_join_requests" },
        async (payload) => {
          const row = payload.new as {
            id?: number
            team_id?: number
            user_id?: string
          }
          let username = "Người chơi"
          if (supabase && row.user_id) {
            const { data } = await sb
              .from("profiles")
              .select("username")
              .eq("id", row.user_id)
              .maybeSingle()
            if (data?.username) username = data.username
          }
          this.emitPush("PUSH_JOIN_REQ", [
            String(row.id || 0),
            String(row.team_id || 0),
            String(row.user_id || ""),
            username,
          ])
        }
      )
      .on(
        "postgres_changes",
        { event: "UPDATE", schema: "public", table: "team_join_requests" },
        (payload) => {
          const row = payload.new as { team_id?: number; status?: string }
          this.emitPush("PUSH_TEAM_UPDATE", [
            String(row.team_id || 0),
            String(row.status || "updated"),
          ])
        }
      )
      .subscribe()
  }

  connect(): Promise<void> {
    if (isSupabaseConfigured && supabase) {
      this.ensureSupabaseRealtime()
      return Promise.resolve()
    }

    if (this.ws && this.ws.readyState === WebSocket.OPEN) {
      return Promise.resolve()
    }
    if (this.connectPromise) {
      return this.connectPromise
    }

    this.connectPromise = new Promise((resolve, reject) => {
      const socket = new WebSocket(this.url)
      this.ws = socket

      socket.onopen = () => {
        this.connectPromise = null
        resolve()
      }

      socket.onerror = () => {
        this.connectPromise = null
        reject(new Error("Không thể kết nối tới Gateway WebSocket"))
      }

      socket.onclose = () => {
        this.connectPromise = null
        for (const [, p] of this.pending) {
          p.reject(new Error("Mất kết nối tới Gateway"))
        }
        this.pending.clear()
      }

      socket.onmessage = (ev) => {
        try {
          const msg = JSON.parse(String(ev.data)) as ResponseEvent | PushEvent
          if (msg.type === "response") {
            const p = this.pending.get(msg.reqId)
            if (p) {
              this.pending.delete(msg.reqId)
              if (msg.ok) {
                p.resolve(msg.data || [])
              } else {
                p.reject(new Error(msg.message || msg.code || "Lỗi server"))
              }
            }
          } else if (msg.type === "push") {
            for (const fn of this.listeners) {
              fn(msg)
            }
          }
        } catch {
          // ignore malformed frames
        }
      }
    })

    return this.connectPromise
  }

  private async handleSupabaseCommand(
    cmd: string,
    args: string[]
  ): Promise<string[]> {
    const sb = supabase
    if (!sb) throw new Error("Supabase chưa được cấu hình")
    this.ensureSupabaseRealtime()

    const requireUser = async () => {
      const { data, error } = await sb.auth.getUser()
      if (error || !data.user) throw new Error("Bạn chưa đăng nhập")
      return data.user
    }

    switch (cmd) {
      case "AUTH_REGISTER": {
        const [username, password, avatarId = "creature_knight"] = args
        if (!username || !password) throw new Error("Thiếu tên đăng nhập hoặc mật khẩu")
        const { data, error } = await sb.auth.signUp({
          email: toAuthEmail(username),
          password,
          options: {
            data: { username: username.trim(), avatar_id: avatarId },
          },
        })
        if (error) throw new Error(error.message)
        if (!data.user) throw new Error("Không thể tạo tài khoản")
        return [data.user.id, username.trim(), avatarId]
      }

      case "AUTH_LOGIN": {
        const [username, password] = args
        if (!username || !password) throw new Error("Thiếu tên đăng nhập hoặc mật khẩu")
        const { data, error } = await sb.auth.signInWithPassword({
          email: toAuthEmail(username),
          password,
        })
        if (error || !data.user) {
          throw new Error(error?.message || "Sai tài khoản hoặc mật khẩu")
        }
        const { data: profile } = await sb
          .from("profiles")
          .select("username, avatar_id")
          .eq("id", data.user.id)
          .maybeSingle()
        return [
          data.user.id,
          profile?.username ||
            (data.user.user_metadata?.username as string) ||
            username.trim(),
          profile?.avatar_id ||
            (data.user.user_metadata?.avatar_id as string) ||
            "creature_knight",
        ]
      }

      case "AUTH_LOGOUT": {
        await sb.auth.signOut()
        return []
      }

      case "TEAM_LIST": {
        const { data: teams, error } = await sb
          .from("teams")
          .select("id, name, leader_id, avatar_id, team_members(count)")
          .order("id", { ascending: true })
        if (error) throw new Error(error.message)
        const rows = (teams || []).map((t) => {
          const countArr = t.team_members as unknown as Array<{ count: number }>
          const memberCount = countArr?.[0]?.count ?? 0
          return `${t.id}:${t.name}:${t.leader_id}:${t.avatar_id}:${memberCount}`
        })
        return [String(rows.length), ...rows]
      }

      case "TEAM_MEMBERS": {
        const teamId = Number(args[0])
        const { data: team } = await sb
          .from("teams")
          .select("leader_id")
          .eq("id", teamId)
          .maybeSingle()
        const { data: members, error } = await sb
          .from("team_members")
          .select("user_id, profiles(username, avatar_id)")
          .eq("team_id", teamId)
        if (error) throw new Error(error.message)
        const rows = (members || []).map((m) => {
          const prof = m.profiles as unknown as {
            username?: string
            avatar_id?: string
          } | null
          const isLeader = team && m.user_id === team.leader_id ? "1" : "0"
          return `${m.user_id}:${prof?.username || "player"}:${
            prof?.avatar_id || "creature_slime"
          }:${isLeader}`
        })
        return [String(rows.length), ...rows]
      }

      case "TEAM_REQUESTS": {
        const teamId = Number(args[0])
        const { data: reqs, error } = await sb
          .from("team_join_requests")
          .select("id, user_id, profiles(username, avatar_id)")
          .eq("team_id", teamId)
          .eq("status", "pending")
          .order("id", { ascending: true })
        if (error) throw new Error(error.message)
        const rows = (reqs || []).map((r) => {
          const prof = r.profiles as unknown as {
            username?: string
            avatar_id?: string
          } | null
          return `${r.id}:${r.user_id}:${prof?.username || "player"}:${
            prof?.avatar_id || "creature_slime"
          }`
        })
        return [String(rows.length), ...rows]
      }

      case "TEAM_CREATE": {
        const user = await requireUser()
        const [name, avatarId = "creature_knight"] = args
        if (!name?.trim()) throw new Error("Tên đội không được để trống")
        const { data: team, error: teamErr } = await sb
          .from("teams")
          .insert({
            name: name.trim(),
            leader_id: user.id,
            avatar_id: avatarId,
          })
          .select("id")
          .single()
        if (teamErr) throw new Error(teamErr.message)
        const { error: memErr } = await sb
          .from("team_members")
          .insert({ team_id: team.id, user_id: user.id })
        if (memErr) throw new Error(memErr.message)
        return [String(team.id)]
      }

      case "TEAM_JOIN_REQ": {
        const user = await requireUser()
        const teamId = Number(args[0])
        const { error } = await sb.from("team_join_requests").insert({
          team_id: teamId,
          user_id: user.id,
          status: "pending",
        })
        if (error) throw new Error(error.message)
        return ["ok"]
      }

      case "TEAM_JOIN_APPROVE": {
        const reqId = Number(args[0])
        const { data: reqRow, error: fetchErr } = await sb
          .from("team_join_requests")
          .select("id, team_id, user_id")
          .eq("id", reqId)
          .single()
        if (fetchErr || !reqRow) throw new Error("Không tìm thấy yêu cầu")

        const { count } = await sb
          .from("team_members")
          .select("user_id", { count: "exact", head: true })
          .eq("team_id", reqRow.team_id)
        if ((count ?? 0) >= 3) throw new Error("Đội đã đủ 3 thành viên")

        const { error: addErr } = await sb
          .from("team_members")
          .insert({ team_id: reqRow.team_id, user_id: reqRow.user_id })
        if (addErr) throw new Error(addErr.message)

        const { error: updErr } = await sb
          .from("team_join_requests")
          .update({ status: "approved" })
          .eq("id", reqId)
        if (updErr) throw new Error(updErr.message)
        return ["ok"]
      }

      case "TEAM_JOIN_REJECT": {
        const reqId = Number(args[0])
        const { error } = await sb
          .from("team_join_requests")
          .update({ status: "rejected" })
          .eq("id", reqId)
        if (error) throw new Error(error.message)
        return ["ok"]
      }

      case "TEAM_KICK": {
        const teamId = Number(args[0])
        const targetUserId = args[1]
        const { error } = await sb
          .from("team_members")
          .delete()
          .eq("team_id", teamId)
          .eq("user_id", targetUserId)
        if (error) throw new Error(error.message)
        return ["ok"]
      }

      case "TEAM_LEAVE": {
        const user = await requireUser()
        const teamId = Number(args[0])
        const { error } = await sb
          .from("team_members")
          .delete()
          .eq("team_id", teamId)
          .eq("user_id", user.id)
        if (error) throw new Error(error.message)
        return ["ok"]
      }

      case "TEAM_DELETE": {
        const teamId = Number(args[0])
        const { error } = await sb.from("teams").delete().eq("id", teamId)
        if (error) throw new Error(error.message)
        return ["ok"]
      }

      default:
        throw new Error(`Lệnh chưa được hỗ trợ trên Supabase: ${cmd}`)
    }
  }

  async sendCommand(cmd: string, args: (string | number)[] = []): Promise<string[]> {
    const strArgs = args.map((a) => String(a))
    if (isSupabaseConfigured && supabase) {
      return this.handleSupabaseCommand(cmd, strArgs)
    }

    await this.connect()
    if (!this.ws || this.ws.readyState !== WebSocket.OPEN) {
      throw new Error("WebSocket chưa sẵn sàng")
    }
    const reqId = `r${this.seq++}`
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        if (this.pending.has(reqId)) {
          this.pending.delete(reqId)
          reject(new Error(`Hết thời gian chờ phản hồi (${cmd})`))
        }
      }, 8000)

      this.pending.set(reqId, {
        resolve: (data) => {
          clearTimeout(timer)
          resolve(data)
        },
        reject: (err) => {
          clearTimeout(timer)
          reject(err)
        },
      })

      this.ws!.send(
        JSON.stringify({
          reqId,
          cmd,
          args: strArgs,
        })
      )
    })
  }

  onPush(listener: PushListener): () => void {
    this.listeners.add(listener)
    return () => {
      this.listeners.delete(listener)
    }
  }
}

export const wsClient = new WsClient()
