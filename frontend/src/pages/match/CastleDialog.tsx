import { useState } from "react"
import { Check, Hourglass, Lock, X } from "lucide-react"
import { Tag, Tip } from "@/components/Bits"
import { RetroButton } from "@/components/RetroButton"
import { Dialog, DialogContent, DialogHeader, DialogTitle } from "@/components/ui/8bit/dialog"
import { Sprite } from "@/components/ui/Sprite"
import { call, cooldownSeconds, errorCode, errorText } from "@/lib/api"
import { CASTLE_GOLD, TICK_SECONDS, WALLS, WEAPONS, formatTime } from "@/lib/gameData"
import type { TeamInfo } from "@/lib/types"
import { cn } from "@/lib/utils"
import type { CastleState } from "./matchData"

type Props = {
  castle: CastleState | null
  myTeamId: number
  teams: TeamInfo[]
  bag: number[]
  answerCooldown: number
  onAnswerCooldown: (seconds: number) => void
  onClose: () => void
  /** tải lại dữ liệu trận (sau mỗi thao tác, hoặc khi STALE_CASTLE) */
  onChanged: () => void
  onLog: (text: string, tone: "info" | "good" | "bad") => void
}

export function CastleDialog(props: Props) {
  return (
    <Dialog open={props.castle !== null} onOpenChange={(o) => !o && props.onClose()}>
      <DialogContent font="retro" className="p-6 sm:max-w-lg">
        {props.castle && <CastleBody key={props.castle.id} {...props} castle={props.castle} />}
      </DialogContent>
    </Dialog>
  )
}

type Question = { rev: number; prompt: string; options: string[] }

function CastleBody({ castle, myTeamId, teams, bag, answerCooldown, onAnswerCooldown, onChanged, onLog }: Props & { castle: CastleState }) {
  const [question, setQuestion] = useState<Question | null>(null)
  const [weapon, setWeapon] = useState<number | null>(null)
  const [result, setResult] = useState<{ ok: boolean; text: string } | null>(null)
  const [busy, setBusy] = useState(false)

  const owner = teams.find((t) => t.id === castle.owner)
  const isMine = castle.owner === myTeamId
  const hasWalls = castle.walls.some((n) => n > 0)
  // vũ khí đang chọn; hết thì tự chuyển sang loại còn
  const usable = WEAPONS.filter((w) => (bag[w.id - 1] ?? 0) > 0)
  const weaponItem = usable.find((w) => w.id === weapon) ?? usable[0]

  async function run(action: () => Promise<{ ok: boolean; text: string } | void>) {
    setBusy(true)
    setResult(null)
    try {
      const r = await action()
      if (r) setResult(r)
    } catch (e) {
      const code = errorCode(e)
      setResult({ ok: false, text: errorText(e) })
      if (code === "STALE_CASTLE") setQuestion(null)
    } finally {
      setBusy(false)
      onChanged()
    }
  }

  const equip = (wallId: number) => run(async () => {
    await call("CASTLE_EQUIP", castle.id, wallId)
    const w = WALLS.find((x) => x.id === wallId)!
    onLog(`Gắn ${w.name} vào 🏰${castle.id}`, "info")
    return { ok: true, text: `+1 ${w.name}` }
  })

  const attack = (wallId: number) => run(async () => {
    if (!weaponItem) return
    const [destroyed] = await call("CASTLE_ATTACK", castle.id, weaponItem.id, wallId, castle.rev)
    const w = WALLS.find((x) => x.id === wallId)!
    const ok = destroyed === "1"
    onLog(`${weaponItem.name} → ${w.name} 🏰${castle.id}: ${ok ? "phá được" : "thất bại"}`, ok ? "good" : "bad")
    return { ok, text: ok ? `Đã phá ${w.name}` : `${w.name} còn nguyên, mất ${weaponItem.name}` }
  })

  const loadQuestion = () => run(async () => {
    const [rev, prompt, ...options] = await call("CASTLE_QUESTION", castle.id)
    setQuestion({ rev: Number(rev), prompt, options })
  })

  const capture = (q: Question, option: number) => run(async () => {
    try {
      await call("CASTLE_CAPTURE", castle.id, q.rev, option)
    } catch (e) {
      const cd = cooldownSeconds(e)
      if (cd !== null) {
        onAnswerCooldown(cd)
        return { ok: false, text: errorText(e) }
      }
      throw e
    }
    setQuestion(null)   // nhật ký ghi theo push CASTLE_CAPTURED (gửi cho mọi người)
    return { ok: true, text: `🏰${castle.id} là của đội bạn · +${CASTLE_GOLD} vàng/lượt` }
  })

  return (
    <>
      <DialogHeader>
        <DialogTitle className="flex items-center justify-center gap-2 text-3xl font-bold text-primary"><Sprite id="castle" scale={3} /> {castle.id}</DialogTitle>
      </DialogHeader>

      {/* Phần đầu: chủ + tường đang có */}
      <div className="flex flex-col gap-2 border-b-[2px] border-dashed border-foreground/40 pb-3 text-lg text-foreground retro">
        <span className="flex items-center gap-2">
          {owner ? <><Sprite id={owner.avatarId} scale={2} /> <b>{owner.name}</b>{isMine && <Tag tone="primary">ĐỘI BẠN</Tag>}</> : <Tag tone="muted">VÔ CHỦ</Tag>}
          <span className="ml-auto flex items-center gap-1 text-base text-muted-foreground">
            +{CASTLE_GOLD}<Sprite id="res_gold" scale={1} />/{TICK_SECONDS}s
          </span>
        </span>
        <span className="flex flex-wrap items-center gap-3">
          <Sprite id="ic_def" scale={2} alt="Tường" />
          {hasWalls
            ? WALLS.map((w, i) => castle.walls[i] > 0 && (
              <span key={w.id} className="flex items-center gap-1"><Sprite id={w.sprite} scale={2} />{w.short} ×{castle.walls[i]}</span>
            ))
            : <span className="text-muted-foreground">0</span>}
        </span>
      </div>

      {/* B. Của mình: gắn tường */}
      {isMine && (
        <div className="flex flex-col gap-2">
          <span className="flex items-center gap-1.5 text-lg font-bold text-primary retro">
            Gắn tường <Tip text="Mỗi tường là 1 lớp riêng, 🛡 không cộng dồn. Đội khác phải phá hết mới chiếm được." />
          </span>
          <div className="grid grid-cols-4 gap-2">
            {WALLS.map((w) => {
              const have = bag[w.id - 1] ?? 0
              return (
                <button key={w.id} type="button" disabled={busy || have === 0} onClick={() => void equip(w.id)} title={w.name}
                  className={cn("flex flex-col items-center gap-0.5 border-[2.5px] border-foreground py-2 text-base font-bold retro",
                    have > 0 ? "cursor-pointer bg-white hover:bg-[#ffe4ef]" : "bg-[#f3e6ec] opacity-60")}>
                  <Sprite id={w.sprite} scale={2} />
                  <span>{w.short}</span>
                  <span className="flex items-center gap-0.5 text-sm font-normal">{have === 0 && <Lock className="size-3" />}×{have}</span>
                </button>
              )
            })}
          </div>
        </div>
      )}

      {/* C. Đội khác, còn tường: chọn vũ khí, bấm tường */}
      {!isMine && hasWalls && (
        <div className="flex flex-col gap-3">
          <div className="grid grid-cols-3 gap-2" role="radiogroup" aria-label="Vũ khí">
            {WEAPONS.map((w) => {
              const have = bag[w.id - 1] ?? 0
              return (
                <button key={w.id} type="button" role="radio" aria-checked={weapon === w.id} disabled={have === 0 || busy}
                  onClick={() => setWeapon(w.id)} title={w.name}
                  className={cn("flex flex-col items-center gap-0.5 border-[2.5px] py-2 text-base font-bold retro",
                    have === 0 ? "border-foreground bg-[#f3e6ec] opacity-60" : "cursor-pointer border-foreground bg-white hover:bg-[#ffe4ef]",
                    weaponItem?.id === w.id && "border-primary bg-[#ffc9de]")}>
                  <Sprite id={w.sprite} scale={2} />
                  <span className="flex items-center gap-0.5"><Sprite id="ic_atk" scale={1} />{w.power}</span>
                  <span className="flex items-center gap-0.5 text-sm font-normal">{have === 0 && <Lock className="size-3" />}×{have}</span>
                </button>
              )
            })}
          </div>
          {weaponItem ? (
            <>
              <div className="flex flex-wrap gap-2">
                {WALLS.map((w, i) => castle.walls[i] > 0 && (
                  <RetroButton key={w.id} variant={weaponItem.power >= w.power ? "primary" : "ghost"} disabled={busy} onClick={() => void attack(w.id)}
                    title={weaponItem.power >= w.power ? "Phá được" : "Không phá được"}>
                    <Sprite id={w.sprite} scale={2} /> {w.short}
                    <span className="flex items-center gap-0.5 text-base"><Sprite id="ic_def" scale={1} />{w.power}</span>
                    {weaponItem.power >= w.power ? <Check className="size-4" strokeWidth={3} /> : <X className="size-4" strokeWidth={3} />}
                  </RetroButton>
                ))}
              </div>
              <span className="flex items-center gap-1.5 text-base text-[#8c2f23] retro"><Sprite id="ic_alert" scale={1} /> Thua vẫn mất vũ khí</span>
            </>
          ) : (
            <span className="flex items-center gap-1.5 text-lg text-muted-foreground retro">
              <Lock className="size-4" /> Chưa có vũ khí → <Sprite id="ic_shop" scale={2} />
            </span>
          )}
        </div>
      )}

      {/* A / D. Vô chủ hoặc hết tường: chiếm bằng câu hỏi */}
      {!isMine && !hasWalls && (
        <div className="flex flex-col gap-3">
          {answerCooldown > 0 && (
            <p role="status" className="flex items-center gap-2 border-[2px] border-[#8c2f23] bg-[#ffe3e0] px-3 py-2 text-base font-bold text-[#8c2f23] retro">
              <Hourglass className="size-4 shrink-0" />
              Đợi {formatTime(answerCooldown)} mới được trả lời câu hỏi khác
            </p>
          )}
          {question ? (
            <>
              <p className="text-xl font-bold text-foreground retro">❓ {question.prompt}</p>
              <div className="grid grid-cols-2 gap-2">
                {question.options.map((o, i) => (
                  <RetroButton key={i} variant="secondary" disabled={busy || answerCooldown > 0} onClick={() => void capture(question, i + 1)} className="justify-start text-left">{o}</RetroButton>
                ))}
              </div>
            </>
          ) : (
            <RetroButton variant="primary" size="lg" disabled={busy} onClick={() => void loadQuestion()}>❓ CHIẾM</RetroButton>
          )}
        </div>
      )}

      {result && (
        <p role="status" className={cn("flex items-center gap-1.5 text-lg font-bold retro", result.ok ? "text-[#1e7b45]" : "text-[#8c2f23]")}>
          {result.ok ? <Check className="size-5" /> : <X className="size-5" />} {result.text}
        </p>
      )}
    </>
  )
}
