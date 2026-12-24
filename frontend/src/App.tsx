import { useCallback, useState } from "react"
import LoginPage from "@/pages/login/LoginPage"
import RegisterPage from "@/pages/login/RegisterPage"
import MenuPage from "@/pages/menu/MenuPage"
import LobbyPage, { type UserSession } from "@/pages/lobby/LobbyPage"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { Button } from "@/components/ui/button"
import { wsClient } from "@/lib/wsClient"
import { SPRITES, type SpriteId } from "@/sprites"
import GamePage from "@/pages/game/GamePage"
import ResultPage from "@/pages/result/ResultPage"
import type { Request, Subscribe } from "@/pages/game/gameApi"

type Screen = "login" | "register" | "menu" | "lobby" | "game" | "result"

const gameRequest: Request = async (command) => {
  const [cmd, ...args] = command.split("|")
  try {
    return ["OK", ...await wsClient.sendCommand(cmd, args)].join("|")
  } catch (error) {
    if (error instanceof Error && /^[A-Z][A-Z_]*$/.test(error.message)) return `ERR|${error.message}`
    throw error
  }
}

const gameSubscribe: Subscribe = (listen) => wsClient.onPush(({ cmd, data }) =>
  listen([cmd.replace(/^PUSH_/, ""), ...data].join("|")),
)

export default function App() {
  const [screen, setScreen] = useState<Screen>("login")
  const [user, setUser] = useState<UserSession | null>(null)
  const [activeTeam, setActiveTeam] = useState<{ id: number; leaderId: number } | null>(null)
  const goToResult = useCallback(() => setScreen("result"), [])
  const goToLobby = useCallback(() => setScreen("lobby"), [])

  async function handleLogin(username: string, password: string) {
    try {
      const res = await wsClient.sendCommand("AUTH_LOGIN", [username, password])
      const [id, uname, avatarId] = res
      setUser({
        id: Number(id),
        username: uname || username,
        avatarId:
          avatarId && avatarId in SPRITES
            ? (avatarId as SpriteId)
            : "creature_knight",
      })
      setScreen("menu")
    } catch (err) {
      alert(err instanceof Error ? err.message : "Đăng nhập thất bại")
    }
  }

  async function handleRegister(username: string, password: string) {
    try {
      await wsClient.sendCommand("AUTH_REGISTER", [
        username,
        password,
        "creature_knight",
      ])
      setScreen("login")
    } catch (err) {
      alert(err instanceof Error ? err.message : "Đăng ký thất bại")
    }
  }

  async function handleLogout() {
    try {
      await wsClient.sendCommand("AUTH_LOGOUT")
      setActiveTeam(null)
      setUser(null)
      setScreen("login")
    } catch (err) {
      alert(err instanceof Error ? err.message : "Đăng xuất thất bại")
    }
  }

  if (screen === "register") {
    return (
      <RegisterPage
        onGoToLogin={() => setScreen("login")}
        onRegister={handleRegister}
      />
    )
  }

  if (screen === "menu" && user) {
    return (
      <MenuPage
        user={user}
        onGoToLobby={() => setScreen("lobby")}
        onChangeAvatar={(avatarId) =>
          setUser((prev) => (prev ? { ...prev, avatarId } : prev))
        }
        onLogout={handleLogout}
      />
    )
  }

  if (screen === "lobby" && user) {
    return (
      <LobbyPage
        user={user}
        onLogout={handleLogout}
        onEnterGame={(team) => {
          if (!team) return
          setActiveTeam(team)
          setScreen("game")
        }}
      />
    )
  }

  if (screen === "game" && user && activeTeam) {
    return <GamePage request={gameRequest} subscribe={gameSubscribe} onEnd={goToResult}
      teamId={activeTeam.id} canStart={activeTeam.leaderId === user.id} onBack={goToLobby} />
  }

  if (screen === "result" && user) {
    return (
      <RetroBackground>
        <div><ResultPage request={gameRequest} /><Button onClick={goToLobby}>Về sảnh đội</Button></div>
      </RetroBackground>
    )
  }

  return (
    <LoginPage
      onGoToRegister={() => setScreen("register")}
      onLogin={handleLogin}
    />
  )
}
