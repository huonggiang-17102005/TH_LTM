import { useState } from "react"
import { Check, Hourglass, X } from "lucide-react"
import { RetroButton } from "@/components/RetroButton"
import { Dialog, DialogContent, DialogHeader, DialogTitle } from "@/components/ui/8bit/dialog"
import { Sprite } from "@/components/ui/Sprite"
import { call, cooldownSeconds, errorText } from "@/lib/api"
import { MINE_TYPES, RES, TICK_SECONDS, formatTime } from "@/lib/gameData"
import { cn } from "@/lib/utils"

type Question = { type: number; prompt: string; options: string[] }

/** Hộp thoại Bãi: chọn loại → câu hỏi → trả lời. Loại đã mở: mờ + ✓ */
export function MineDialog({ mineId, mined, answerCooldown, onAnswerCooldown, onClose, onSolved }: {
  mineId: number | null
  mined: boolean[]
  answerCooldown: number
  onAnswerCooldown: (seconds: number) => void
  onClose: () => void
  onSolved: (mineId: number, type: number) => void
}) {
  return (
    <Dialog open={mineId !== null} onOpenChange={(o) => !o && onClose()}>
      <DialogContent font="retro" className="p-6 sm:max-w-lg">
        {mineId !== null && (
          <MineBody key={mineId} mineId={mineId} mined={mined}
            answerCooldown={answerCooldown} onAnswerCooldown={onAnswerCooldown} onSolved={onSolved} />
        )}
      </DialogContent>
    </Dialog>
  )
}

function MineBody({ mineId, mined, answerCooldown, onAnswerCooldown, onSolved }: {
  mineId: number
  mined: boolean[]
  answerCooldown: number
  onAnswerCooldown: (seconds: number) => void
  onSolved: (mineId: number, type: number) => void
}) {
  const [question, setQuestion] = useState<Question | null>(null)
  const [result, setResult] = useState<{ ok: boolean; text: string } | null>(null)
  const [busy, setBusy] = useState(false)

  async function open(type: number) {
    setBusy(true)
    setResult(null)
    try {
      const [prompt, ...options] = await call("MINE_QUESTION", mineId, type)
      setQuestion({ type, prompt, options })
    } catch (e) {
      setResult({ ok: false, text: errorText(e) })
    } finally {
      setBusy(false)
    }
  }

  async function answer(q: Question, option: number) {
    setBusy(true)
    try {
      await call("MINE_ANSWER", mineId, q.type, option)
      const t = MINE_TYPES.find((m) => m.id === q.type)!
      setQuestion(null)
      setResult({ ok: true, text: `Đúng! Đội nhận +${t.income} ${RES[t.key].name} mỗi ${TICK_SECONDS}s đến hết trận` })
      onSolved(mineId, q.type)
    } catch (e) {
      const cd = cooldownSeconds(e)
      if (cd !== null) onAnswerCooldown(cd)
      setResult({ ok: false, text: errorText(e) })
    } finally {
      setBusy(false)
    }
  }

  return (
    <>
      <DialogHeader>
        <DialogTitle className="flex items-center justify-center gap-2 text-3xl font-bold text-primary"><Sprite id="ic_mine" scale={2} /> {mineId}</DialogTitle>
      </DialogHeader>
      {answerCooldown > 0 && (
        <p role="status" className="flex items-center gap-2 border-[2px] border-[#8c2f23] bg-[#ffe3e0] px-3 py-2 text-base font-bold text-[#8c2f23] retro">
          <Hourglass className="size-4 shrink-0" />
          Đợi {formatTime(answerCooldown)} mới được trả lời câu hỏi khác
        </p>
      )}
      <div className="grid grid-cols-3 gap-2">
        {MINE_TYPES.map((t, i) => (
          <button key={t.id} type="button" disabled={mined[i] || busy} onClick={() => void open(t.id)} title={RES[t.key].name}
            className={cn("flex items-center justify-center gap-1.5 border-[2.5px] py-2 text-lg font-bold retro",
              mined[i] ? "border-foreground/40 bg-[#e6f4ea] opacity-70" : "cursor-pointer border-foreground bg-white hover:bg-[#ffe4ef]",
              question?.type === t.id && "border-primary bg-[#ffc9de]")}>
            <Sprite id={RES[t.key].sprite} scale={2} />
            {mined[i] ? <Check className="size-5 text-[#1e7b45]" strokeWidth={3} /> : <span className="text-[#1e7b45]">+{t.income}/{TICK_SECONDS}s</span>}
          </button>
        ))}
      </div>

      {question && (
        <div className="flex flex-col gap-3 border-t-[2px] border-dashed border-foreground/40 pt-3">
          <p className="text-xl font-bold text-foreground retro">❓ {question.prompt}</p>
          <div className="grid grid-cols-2 gap-2">
            {question.options.map((o, i) => (
              <RetroButton key={i} variant="secondary" disabled={busy || answerCooldown > 0} onClick={() => void answer(question, i + 1)} className="justify-start text-left">
                {o}
              </RetroButton>
            ))}
          </div>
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
