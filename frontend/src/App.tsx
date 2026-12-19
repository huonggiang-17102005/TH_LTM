import { useState } from "react"
import LoginPage from "@/pages/login/LoginPage"
import RegisterPage from "@/pages/login/RegisterPage"
import MenuPage from "@/pages/menu/MenuPage"
import LobbyPage, { type UserSession } from "@/pages/lobby/LobbyPage"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { RetroCard } from "@/components/ui/RetroCard"
import { Button } from "@/components/ui/button"
import { wsClient } from "@/lib/wsClient"
import { SPRITES, type SpriteId } from "@/sprites"

type Screen = "login" | "register" | "menu" | "lobby" | "game" | "result"

export default function App() {
  const [screen, setScreen] = useState<Screen>("login")
  const [user, setUser] = useState<UserSession | null>(null)
  const [activeTeamName, setActiveTeamName] = useState<string>("")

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
        onLogout={() => {
          setUser(null)
          setScreen("login")
        }}
      />
    )
  }

  if (screen === "lobby" && user) {
    return (
      <LobbyPage
        user={user}
        onLogout={() => {
          setUser(null)
          setScreen("login")
        }}
        onEnterGame={(team) => {
          setActiveTeamName(team?.name || "")
          setScreen("game")
        }}
      />
    )
  }

  if (screen === "game" && user) {
    return (
      <RetroBackground>
        <RetroCard className="p-6 max-w-md w-full flex flex-col gap-4 text-center">
          <h1 className="text-3xl font-bold text-primary retro">
            MÀN HÌNH TRẬN ĐẤU
          </h1>
          <p className="text-lg text-foreground retro">
            Đội <strong>{activeTeamName}</strong> đã sẵn sàng! (Phần bản đồ{" "}
            <code>&lt;GameMap&gt;</code> &amp; chiến đấu do C và D gắn vào đây.)
          </p>
          <Button
            type="button"
            onClick={() => setScreen("lobby")}
            className="h-auto bg-primary text-primary-foreground rounded-none border-[2.5px] border-foreground py-2 text-xl font-bold retro cursor-pointer"
          >
            QUAY LẠI PHÒNG CHỜ
          </Button>
        </RetroCard>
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
