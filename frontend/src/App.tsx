import { useCallback, useEffect, useRef, useState } from "react"
import { DemoPanel } from "@/components/DemoPanel"
import { RulesDialog } from "@/components/RulesDialog"
import { Toasts, type Toast } from "@/components/Toasts"
import { TopBar } from "@/components/TopBar"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { call, errorText, onPush } from "@/lib/api"
import { loadMatchStatus } from "@/lib/teams"
import type { UserSession } from "@/lib/types"
import AuthPage from "@/pages/auth/AuthPage"
import HomePage from "@/pages/home/HomePage"
import MatchPage from "@/pages/match/MatchPage"
import ResultPage from "@/pages/result/ResultPage"
import TeamBrowserPage from "@/pages/team/TeamBrowserPage"
import TeamRoomPage from "@/pages/team/TeamRoomPage"
import { useTeam } from "@/pages/team/useTeam"
import { toAvatar } from "@/sprites"

type Screen = "auth" | "home" | "team" | "match" | "result"

export default function App() {
  const [screen, setScreen] = useState<Screen>("auth")
  const [user, setUser] = useState<UserSession | null>(null)
  const [authNotice, setAuthNotice] = useState<string | null>(null)
  const [rulesOpen, setRulesOpen] = useState(false)
  const [toasts, setToasts] = useState<Toast[]>([])
  const toastId = useRef(0)
  const screenRef = useRef(screen)
  useEffect(() => { screenRef.current = screen }, [screen])

  const closeToast = useCallback((id: number) => setToasts((l) => l.filter((t) => t.id !== id)), [])
  const notify = useCallback((text: string, tone: Toast["tone"] = "info", action?: Toast["action"]) => {
    const id = ++toastId.current
    setToasts((l) => [...l.slice(-3), { id, text, tone, action }])
    setTimeout(() => closeToast(id), action ? 8000 : 4000)
  }, [closeToast])
  const notice = useCallback((text: string) => notify(text, "info"), [notify])
  const showError = useCallback((text: string) => notify(text, "error"), [notify])

  const team = useTeam(user?.id ?? null, screen === "home" || screen === "team", notice)
  const isLeader = !!team.myTeam && team.myTeam.leaderId === user?.id

  const resetToAuth = useCallback((message: string | null) => {
    setUser(null)
    setScreen("auth")
    setAuthNotice(message)
  }, [])

  // Push dùng ở mọi màn: bắt đầu / kết thúc trận, bị đăng xuất, mất kết nối
  useEffect(() => {
    if (!user) return
    return onPush((name) => {
      if (name === "MATCH_STARTED") {
        void loadMatchStatus().then((s) => {
          if (s.kind === "playing") {
            notify("⚔ Trận bắt đầu!", "success")
            setScreen("match")
          } else notify("⚔ Một trận đã bắt đầu", "info")
        }).catch(() => undefined)
      }
      if (name === "MATCH_TIME") notify("⏱ Trận chỉ còn 2 phút!", "alert")
      if (name === "MATCH_END") {
        if (screenRef.current === "match") setScreen("result")
        else notify("🏆 Trận đã kết thúc", "info", { label: "Xem", run: () => setScreen("result") })
      }
      if (name === "FORCE_LOGOUT") resetToAuth("Tài khoản vừa đăng nhập ở nơi khác.")
      if (name === "DISCONNECTED") resetToAuth("Mất kết nối với máy chủ. Hãy đăng nhập lại.")
    })
  }, [user, notify, resetToAuth])

  async function handleLogin(username: string, password: string): Promise<string | null> {
    try {
      const [id, uname, avatar] = await call("AUTH_LOGIN", username, password)
      setUser({ id: Number(id), username: uname || username, avatarId: toAvatar(avatar) })
      setAuthNotice(null)
      const status = await loadMatchStatus().catch(() => null)
      setScreen(status?.kind === "playing" ? "match" : "home")
      return null
    } catch (e) {
      return errorText(e)
    }
  }

  async function handleRegister(username: string, password: string, avatar: string): Promise<string | null> {
    try {
      await call("AUTH_REGISTER", username, password, avatar)
      return null
    } catch (e) {
      return errorText(e)
    }
  }

  async function handleLogout() {
    try {
      await call("AUTH_LOGOUT")
    } catch {
      // mất kết nối thì coi như đã đăng xuất
    }
    resetToAuth(null)
  }

  const goTeam = () => {
    setScreen("team")
    void team.reload()
  }

  let page: React.ReactNode
  if (!user || screen === "auth") {
    page = <AuthPage key={authNotice ?? ""} notice={authNotice} onLogin={handleLogin} onRegister={handleRegister} />
  } else if (screen === "home") {
    page = (
      <HomePage user={user} myTeam={team.myTeam} status={team.status} onRules={() => setRulesOpen(true)} onLogout={() => void handleLogout()}
        onChangeAvatar={(avatarId) => setUser((u) => (u ? { ...u, avatarId } : u))}
        onPlay={() => (team.status.kind === "playing" && team.myTeam ? setScreen("match") : goTeam())} />
    )
  } else if (screen === "match" && team.myTeam) {
    page = (
      <MatchPage myTeam={team.myTeam} teams={team.teams} notify={notify} onRules={() => setRulesOpen(true)}
        onExit={goTeam} onEnded={() => setScreen("result")} />
    )
  } else if (screen === "result") {
    page = <ResultPage teams={team.teams} myTeamId={team.myTeam?.id ?? null} onBack={goTeam} />
  } else {
    // "team", hoặc "match" khi chưa tải xong đội
    page = (
      <RetroBackground className="justify-start gap-5 pt-6">
        <div className="flex w-full max-w-4xl flex-col gap-5">
          <TopBar user={user} team={team.myTeam} isLeader={isLeader} onBack={() => setScreen("home")}
            onRules={() => setRulesOpen(true)} onLogout={() => void handleLogout()} />
          {!team.loaded
            ? <p className="text-2xl text-foreground retro">Đang tải…</p>
            : team.myTeam
              ? <TeamRoomPage user={user} team={team.myTeam} members={team.members} requests={team.requests} teams={team.teams}
                  status={team.status} onChanged={() => void team.reload()} onNotice={notice} onError={showError}
                  onEnterMatch={() => setScreen("match")} onShowResult={() => setScreen("result")} />
              : <TeamBrowserPage teams={team.teams} invites={team.invites} status={team.status}
                  onChanged={() => void team.reload()} onNotice={notice} onError={showError} />}
          {team.error && <p role="alert" className="text-lg text-[#8c2f23] retro">{team.error}</p>}
        </div>
      </RetroBackground>
    )
  }

  return (
    <>
      {page}
      <RulesDialog open={rulesOpen} onClose={() => setRulesOpen(false)} />
      <Toasts items={toasts} onClose={closeToast} />
      <DemoPanel screen={user ? screen : "auth"} loggedIn={!!user} hasTeam={!!team.myTeam}
        status={team.status} notify={notify} />
    </>
  )
}
