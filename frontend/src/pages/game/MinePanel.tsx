import { useState } from "react"
import { Button } from "@/components/ui/8bit/button"
import { RetroCard } from "@/components/ui/RetroCard"
import { ask, errorText, type Request } from "./gameApi"

const TYPES = [{ id: 1, name: "Gỗ" }, { id: 2, name: "Đá" }, { id: 3, name: "Sắt" }]

type Question = { type: number; prompt: string; options: string[] }

type MinePanelProps = {
  mineId: number
  request: Request
  onSolved: () => void                     // báo cho trang cha: trả lời đúng rồi
}

export function MinePanel({ mineId, request, onSolved }: MinePanelProps) {
  const [question, setQuestion] = useState<Question | null>(null)
  const [message, setMessage] = useState("")

  async function openQuestion(type: number) {
    setMessage("")
    try {
      const [prompt, ...options] = await ask(request, `MINE_QUESTION|${mineId}|${type}`)
      setQuestion({ type, prompt, options })
    } catch (error) {
      setMessage(errorText(error))
    }
  }

  async function answer(q: Question, option: number) {
    try {
      await ask(request, `MINE_ANSWER|${mineId}|${q.type}|${option}`)
      setQuestion(null)
      setMessage("Đúng rồi! Từ lần phát tới, đội bạn sẽ nhận tài nguyên.")
      onSolved()
    } catch (error) {
      setMessage(errorText(error))
    }
  }

  return (
    <RetroCard>
      <h2 className="text-xl">Bãi {mineId}: chọn loại tài nguyên</h2>
      <div className="flex gap-5 py-3">
        {TYPES.map((t) => <Button key={t.id} onClick={() => openQuestion(t.id)}>{t.name}</Button>)}
      </div>
      {question && (
        <>
          <p>{question.prompt}</p>
          <div className="flex flex-wrap gap-5 py-3">
            {question.options.map((text, i) => (
              <Button key={i} onClick={() => answer(question, i + 1)}>{text}</Button>
            ))}
          </div>
        </>
      )}
      {message && <p role="status">{message}</p>}
    </RetroCard>
  )
}