import { useState } from "react"
import { Eye, EyeOff } from "lucide-react"
import { Logo, Notice, Tabs, Tip } from "@/components/Bits"
import { RetroButton } from "@/components/RetroButton"
import { ErrorAlert } from "@/components/ui/ErrorAlert"
import { Input } from "@/components/ui/input"
import { RetroBackground } from "@/components/ui/RetroBackground"
import { RetroCard } from "@/components/ui/RetroCard"
import { Sprite } from "@/components/ui/Sprite"
import { CREATURE_AVATARS, AVATAR_NAMES, type SpriteId } from "@/sprites"

const USERNAME_RULE = /^[A-Za-z0-9_]{3,32}$/
const INPUT_CLASS =
  "w-full h-auto bg-white border-[2.5px] border-foreground rounded-none px-3 py-1.5 text-lg retro text-foreground placeholder:text-muted-foreground shadow-none focus-visible:ring-0 focus-visible:border-primary"

function PasswordInput({ id, value, onChange, autoComplete }: {
  id: string
  value: string
  onChange: (v: string) => void
  autoComplete: string
}) {
  const [show, setShow] = useState(false)
  return (
    <div className="relative">
      <Input id={id} type={show ? "text" : "password"} value={value} onChange={(e) => onChange(e.target.value)}
        className={`${INPUT_CLASS} pr-10`} autoComplete={autoComplete} required />
      <button type="button" onClick={() => setShow((s) => !s)} aria-label={show ? "Ẩn mật khẩu" : "Hiện mật khẩu"}
        className="absolute right-2.5 top-1/2 -translate-y-1/2 text-foreground/75 hover:text-primary cursor-pointer">
        {show ? <Eye className="size-5" /> : <EyeOff className="size-5" />}
      </button>
    </div>
  )
}

export default function AuthPage({ notice, onLogin, onRegister }: {
  notice?: string | null
  /** trả về câu lỗi, hoặc null nếu thành công */
  onLogin: (username: string, password: string) => Promise<string | null>
  onRegister: (username: string, password: string, avatar: SpriteId) => Promise<string | null>
}) {
  const [tab, setTab] = useState<"login" | "register">("login")
  const [username, setUsername] = useState("")
  const [password, setPassword] = useState("")
  const [confirm, setConfirm] = useState("")
  const [avatar, setAvatar] = useState<SpriteId>("creature_knight")
  const [error, setError] = useState<string | null>(null)
  const [info, setInfo] = useState<string | null>(notice ?? null)
  const [busy, setBusy] = useState(false)

  function switchTab(next: "login" | "register") {
    setTab(next)
    setError(null)
    setPassword("")
    setConfirm("")
  }

  async function submit(e: React.FormEvent) {
    e.preventDefault()
    const name = username.trim()
    if (!USERNAME_RULE.test(name)) return setError("Tên: 3–32 ký tự, chỉ chữ, số, _")
    if (!password) return setError("Nhập mật khẩu.")
    if (tab === "register" && password !== confirm) return setError("Mật khẩu nhập lại không khớp.")
    setBusy(true)
    setError(null)
    if (tab === "login") {
      const err = await onLogin(name, password)
      if (err) setError(err)
    } else {
      const err = await onRegister(name, password, avatar)
      if (err) setError(err)
      else {
        switchTab("login")
        setInfo("Tạo tài khoản xong. Đăng nhập nhé!")
      }
    }
    setBusy(false)
  }

  return (
    <RetroBackground>
      <Logo />
      <RetroCard className="flex w-full max-w-[380px] flex-col gap-5 p-6">
        <Tabs value={tab} onChange={switchTab}
          items={[{ value: "login", label: "ĐĂNG NHẬP" }, { value: "register", label: "ĐĂNG KÝ" }]} />

        {info && <Notice onClose={() => setInfo(null)}>{info}</Notice>}

        <form onSubmit={submit} className="flex flex-col gap-4">
          <div className="flex flex-col gap-1.5">
            <label htmlFor="username" className="flex items-center gap-2 text-lg font-bold text-foreground retro">
              Tên đăng nhập <Tip text="3–32 ký tự: chữ, số hoặc dấu _" />
            </label>
            <Input id="username" type="text" placeholder="vd: hiepsi_01" value={username}
              onChange={(e) => setUsername(e.target.value)} className={INPUT_CLASS} autoComplete="username" required />
          </div>

          <div className="flex flex-col gap-1.5">
            <label htmlFor="password" className="text-lg font-bold text-foreground retro">Mật khẩu</label>
            <PasswordInput id="password" value={password} onChange={setPassword}
              autoComplete={tab === "login" ? "current-password" : "new-password"} />
          </div>

          {tab === "register" && <>
            <div className="flex flex-col gap-1.5">
              <label htmlFor="confirm" className="text-lg font-bold text-foreground retro">Nhập lại mật khẩu</label>
              <PasswordInput id="confirm" value={confirm} onChange={setConfirm} autoComplete="new-password" />
            </div>
            <div className="grid grid-cols-6 gap-1.5" role="radiogroup" aria-label="Linh vật">
              {CREATURE_AVATARS.map((av) => (
                <button key={av} type="button" role="radio" aria-checked={avatar === av} title={AVATAR_NAMES[av]}
                  onClick={() => setAvatar(av)}
                  className={`flex justify-center border-[2.5px] p-1 cursor-pointer ${avatar === av ? "border-primary bg-[#fecbdf]" : "border-foreground bg-white"}`}>
                  <Sprite id={av} scale={2} />
                </button>
              ))}
            </div>
          </>}

          <ErrorAlert>{error}</ErrorAlert>

          <RetroButton type="submit" variant="primary" size="lg" className="mt-1 w-full" disabled={busy}>
            {tab === "login" ? "VÀO GAME" : "TẠO TÀI KHOẢN"}
          </RetroButton>
        </form>
      </RetroCard>
    </RetroBackground>
  )
}
