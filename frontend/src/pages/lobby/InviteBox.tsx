import { useEffect, useState } from "react"
import { Button } from "@/components/ui/8bit/button"
import { Input } from "@/components/ui/8bit/input"
import { RetroCard } from "@/components/ui/RetroCard"
import { ask, errorText, type Request, type Subscribe } from "@/pages/game/gameApi"

type Invite = { id: string; teamName: string; from: string }

/** Đọc danh sách lời mời: id|đội|tên_đội|người_mời|id|... (4 phần một lời mời) */
/** Gộp lời mời mới vào danh sách cũ, lời mời nào đã có thì bỏ qua (không hiện 2 lần) */
function merge(old: Invite[], added: Invite[]) {
  return [...old, ...added.filter((x) => !old.some((y) => y.id === x.id))]
}

function toInvites(parts: string[]): Invite[] {
  const list: Invite[] = []
  for (let i = 0; i + 3 < parts.length; i += 4) list.push({ id: parts[i], teamName: parts[i + 2], from: parts[i + 3] })
  return list
}

export function InviteBox({ request, subscribe }: { request: Request; subscribe: Subscribe }) {
  const [invites, setInvites] = useState<Invite[]>([])
  const [name, setName] = useState("")
  const [message, setMessage] = useState("")

  useEffect(() => {
    // Vừa vào: xem có ai mời mình lúc mình offline không
    ask(request, "INVITE_LIST").then((parts) => setInvites((old) => merge(old, toInvites(parts))))
      .catch((error) => setMessage(errorText(error)))
    // Có lời mời mới (push) hoặc có người trả lời lời mời của mình
    return subscribe((line) => {
      const [event, ...parts] = line.trimEnd().split("|")
      if (event === "INVITE_NEW") setInvites((old) => merge(old, toInvites(parts)))
      if (event === "INVITE_RESULT") setMessage(`${parts[1]} đã ${parts[2] === "1" ? "đồng ý" : "từ chối"} vào đội.`)
    })
  }, [request, subscribe])

  async function invite() {
    try {
      await ask(request, `TEAM_INVITE|${name.trim()}`)
      setMessage(`Đã gửi lời mời tới ${name.trim()}.`)
      setName("")
    } catch (error) {
      setMessage(errorText(error))
    }
  }

  async function reply(id: string, accept: boolean) {
    try {
      await ask(request, `INVITE_REPLY|${id}|${accept ? 1 : 0}`)
      setMessage(accept ? "Bạn đã vào đội!" : "Đã từ chối.")
    } catch (error) {
      setMessage(errorText(error))
    }
    setInvites((old) => old.filter((x) => x.id !== id))   // trả lời xong thì bỏ khỏi danh sách
  }

  return (
    <RetroCard className="grid gap-4">
      <h2 className="text-xl">Lời mời</h2>
      <div className="flex gap-4">
        <Input value={name} placeholder="Tên người muốn mời" onChange={(e) => setName(e.target.value)} />
        <Button disabled={!name.trim() || name.includes("|")} onClick={invite}>Mời</Button>
      </div>
      {invites.map((x) => (
        <div key={x.id} className="flex items-center justify-between gap-4">
          <span>{x.from} mời bạn vào đội {x.teamName}</span>
          <span className="flex gap-4">
            <Button onClick={() => reply(x.id, true)}>Đồng ý</Button>
            <Button onClick={() => reply(x.id, false)}>Từ chối</Button>
          </span>
        </div>
      ))}
      {message && <p role="status">{message}</p>}
    </RetroCard>
  )
}