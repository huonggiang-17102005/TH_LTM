import { useEffect, useState } from "react"
import { RetroCard } from "@/components/ui/RetroCard"
import { ask, errorText, type Request } from "@/pages/game/gameApi"
import { ResourceTable } from "@/pages/game/ResourceTable"

export default function ResultPage({ request }: { request: Request }) {
  const [parts, setParts] = useState<string[]>([])
  const [message, setMessage] = useState("")

  useEffect(() => {
    ask(request, "MATCH_RESULT").then(setParts).catch((error) => setMessage(errorText(error)))
  }, [request])

  return (
    <main className="mx-auto max-w-3xl p-4 text-[#3b1d37]">
      <RetroCard>
        <h1 className="text-3xl">Kết quả trận đấu</h1>
        {parts.length > 0 && <p className="py-3">Đội #{parts[0]} chiến thắng!</p>}
        <ResourceTable parts={parts} />
        {message && <p role="alert">{message}</p>}
      </RetroCard>
    </main>
  )
}