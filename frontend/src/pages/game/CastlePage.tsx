import { useEffect, useState } from "react"
import { Button } from "@/components/ui/8bit/button"
import { RetroCard } from "@/components/ui/RetroCard"
import { Sprite } from "@/components/ui/Sprite"
import { wsClient } from "@/lib/wsClient"

const walls = [
  { id: 1, name: "Fence", power: 200 },
  { id: 2, name: "Wood wall", power: 1000 },
  { id: 3, name: "Stone wall", power: 3000 },
  { id: 4, name: "Legend wall", power: 8000 },
]

const weapons = [
  { id: 5, name: "Ballista", power: 1000 },
  { id: 6, name: "Catapult", power: 3000 },
  { id: 7, name: "Cannon", power: 8000 },
]

const errors: Record<string, string> = {
  FORBIDDEN: "Đội của bạn không thể thực hiện thao tác này.",
  CASTLE_NOT_FOUND: "Không tìm thấy lâu đài trong trận.",
  ITEM_UNAVAILABLE: "Đội của bạn không còn vật phẩm này.",
  STALE_CASTLE: "Lâu đài vừa thay đổi. Hãy thử lại.",
  NO_WALL: "Lớp phòng thủ đã bị phá.",
  CASTLE_DEFENDED: "Hãy phá hết lớp phòng thủ trước khi chiếm lâu đài.",
  WRONG_ANSWER: "Đáp án chưa đúng. Bạn có thể thử lại.",
  QUESTION_UNAVAILABLE: "Lâu đài chưa có bộ câu hỏi.",
  MATCH_NOT_RUNNING: "Trận đấu không diễn ra.",
  STORAGE: "Máy chủ chưa thể lưu thao tác. Hãy thử lại.",
}

type CastlePageProps = {
  castleId: number
  teamId: number
  teamNames?: Readonly<Record<number, string>>
  inventory?: Readonly<Record<number, number>>
  request?: (command: string) => Promise<string>
  subscribe?: (receive: (line: string) => void) => () => void
  onInventoryChanged?: () => void
  onBack?: () => void
}

type CastleInfo = { owner: number; revision: number; counts: number[] }
type Question = { revision: number; prompt: string; options: string[] }

async function sendCastleCommand(command: string) {
  const [name, ...args] = command.split("|")
  const fields = await wsClient.sendCommand(name, args)
  return ["OK", ...fields].join("|")
}

function listenForCastleAttack(receive: (line: string) => void) {
  return wsClient.onPush(({ cmd, data }) => {
    if (cmd === "PUSH_CASTLE_ATTACKED") receive(["CASTLE_ATTACKED", ...data].join("|"))
  })
}

async function castleRequest(request: NonNullable<CastlePageProps["request"]>, command: string) {
  const [status, ...fields] = (await request(command)).trimEnd().split("|")
  if (status === "ERR") throw new Error(errors[fields[0]] ?? "Máy chủ từ chối thao tác.")
  if (status !== "OK") throw new Error("Phản hồi lâu đài không hợp lệ.")
  return fields
}

function describeError(error: unknown) {
  return error instanceof Error ? errors[error.message] ?? error.message : "Không thể kết nối máy chủ."
}

export default function CastlePage(props: CastlePageProps) {
  return <CastleDetail key={`${props.teamId}:${props.castleId}`} {...props} />
}

function CastleDetail({
  castleId, teamId, teamNames, inventory, request = sendCastleCommand,
  subscribe = listenForCastleAttack, onInventoryChanged, onBack,
}: CastlePageProps) {
  const [info, setInfo] = useState<CastleInfo | null>(null)
  const [question, setQuestion] = useState<Question | null>(null)
  const [refresh, setRefresh] = useState(0)
  const [busy, setBusy] = useState(false)
  const [message, setMessage] = useState("")
  const [error, setError] = useState("")
  const [loadError, setLoadError] = useState("")
  const [weapon, setWeapon] = useState(weapons[0].id)

  useEffect(() => {
    let active = true
    void castleRequest(request, `CASTLE_INFO|${castleId}`)
      .then((fields) => {
        const [owner, revision, ...counts] = fields.map(Number)
        if (fields.length !== 6 || fields.some((field) => !/^\d+$/.test(field))) {
          throw new Error("Thông tin phòng thủ không hợp lệ.")
        }
        if (active) {
          setInfo({ owner, revision, counts })
          setLoadError("")
        }
      })
      .catch((failure: unknown) => {
        if (active) setLoadError(describeError(failure))
      })
    return () => { active = false }
  }, [castleId, refresh, request])

  useEffect(() => subscribe((line) => {
    const [event, id, attacker, , wall, destroyed] = line.trimEnd().split("|")
    if (event === "CASTLE_CAPTURED" && Number(id) === castleId) {
      setRefresh((value) => value + 1)
      return
    }
    if (event !== "CASTLE_ATTACKED" || Number(id) !== castleId) return
    const wallName = walls.find((item) => item.id === Number(wall))?.name ?? "lớp phòng thủ"
    const attackerName = teamNames?.[Number(attacker)] ?? `Đội #${attacker}`
    setMessage(destroyed === "1"
      ? `${attackerName} đã phá ${wallName}.`
      : `${attackerName} tấn công ${wallName}. Lớp phòng thủ vẫn còn.`)
    setRefresh((value) => value + 1)
  }), [castleId, subscribe, teamNames])

  async function perform(command: string, onSuccess: (fields: string[]) => void) {
    setBusy(true)
    setError("")
    setMessage("")
    try {
      onSuccess(await castleRequest(request, command))
    } catch (failure) {
      setError(describeError(failure))
    } finally {
      setRefresh((value) => value + 1)
      setBusy(false)
    }
  }

  const isOwner = info?.owner === teamId
  const defended = info?.counts.some((count) => count > 0)
  const currentQuestion = question?.revision === info?.revision ? question : null
  const hasItem = (id: number) => inventory === undefined || (inventory[id] ?? 0) > 0

  return (
    <main className="mx-auto grid max-w-3xl gap-6 px-5 py-8 text-[#3b1d37]">
      {onBack && <Button className="justify-self-start" onClick={onBack}>Về bản đồ</Button>}
      <RetroCard>
        <div className="flex items-center gap-5">
          <Sprite id="castle" scale={4} />
          <div>
            <h1 className="text-3xl font-bold">Lâu đài #{castleId}</h1>
            {info && <p>{info.owner ? teamNames?.[info.owner] ?? `Đội #${info.owner}` : "Chưa có chủ"}</p>}
          </div>
        </div>
        {info && (
          <dl className="mt-5 grid gap-2 sm:grid-cols-2">
            {walls.map((wall, index) => (
              <div key={wall.id} className="flex justify-between gap-2 border-b border-[#3b1d37]/30 py-2">
                <dt>{wall.name} · {wall.power} DEF</dt>
                <dd>×{info.counts[index]}</dd>
              </div>
            ))}
          </dl>
        )}
        {!info && !loadError && <p role="status" className="mt-4">Đang tải lâu đài…</p>}
        <Button className="mt-5" onClick={() => setRefresh((value) => value + 1)} disabled={busy}>
          Làm mới
        </Button>
      </RetroCard>

      {info && !loadError && isOwner && (
        <RetroCard>
          <h2 className="mb-4 text-xl font-bold">Trang bị phòng thủ</h2>
          <div className="flex flex-wrap gap-4">
            {walls.map((wall) => (
              <Button key={wall.id} disabled={busy || !hasItem(wall.id)} onClick={() => {
                void perform(`CASTLE_EQUIP|${castleId}|${wall.id}`, () => {
                  setMessage(`Đã trang bị ${wall.name}.`)
                  onInventoryChanged?.()
                })
              }}>
                {wall.name}{inventory && ` · ${inventory[wall.id] ?? 0}`}
              </Button>
            ))}
          </div>
        </RetroCard>
      )}

      {info && !loadError && !isOwner && (defended ? (
        <RetroCard>
          <h2 className="mb-4 text-xl font-bold">Tấn công phòng thủ</h2>
          <label className="grid gap-2">
            Vũ khí dùng một lần
            <select
              className="w-full border border-[#3b1d37] bg-white p-2"
              value={weapon}
              disabled={busy}
              onChange={(event) => setWeapon(Number(event.target.value))}
            >
              {weapons.map((item) => (
                <option key={item.id} value={item.id}>
                  {item.name} · {item.power} ATK{inventory && ` · Có ${inventory[item.id] ?? 0}`}
                </option>
              ))}
            </select>
          </label>
          <div className="mt-5 flex flex-wrap gap-4">
            {walls.map((wall, index) => info.counts[index] > 0 && (
              <Button key={wall.id} disabled={busy || !hasItem(weapon)} onClick={() => {
                void perform(`CASTLE_ATTACK|${castleId}|${weapon}|${wall.id}|${info.revision}`, ([destroyed]) => {
                  setMessage(destroyed === "1" ? `Đã phá một ${wall.name}.` : "ATK thấp hơn DEF. Vũ khí đã được sử dụng.")
                  onInventoryChanged?.()
                })
              }}>
                Tấn công {wall.name}
              </Button>
            ))}
          </div>
        </RetroCard>
      ) : (
        <RetroCard>
          <h2 className="mb-4 text-xl font-bold">Chiếm lâu đài</h2>
          {currentQuestion ? (
            <>
              <p className="mb-4">{currentQuestion.prompt}</p>
              <div className="flex flex-wrap gap-4">
                {currentQuestion.options.map((option, index) => (
                  <Button key={index} disabled={busy} onClick={() => {
                    void perform(`CASTLE_CAPTURE|${castleId}|${currentQuestion.revision}|${index + 1}`, () => {
                      setQuestion(null)
                      setMessage("Đội của bạn đã chiếm lâu đài.")
                    })
                  }}>{option}</Button>
                ))}
              </div>
            </>
          ) : (
            <Button disabled={busy} onClick={() => {
              void perform(`CASTLE_QUESTION|${castleId}`, ([revision, prompt, ...options]) => {
                if (!/^\d+$/.test(revision) || !prompt || options.length !== 4) {
                  throw new Error("Câu hỏi chiếm lâu đài không hợp lệ.")
                }
                setQuestion({ revision: Number(revision), prompt, options })
              })
            }}>Xem câu hỏi</Button>
          )}
        </RetroCard>
      ))}
      {message && <p role="status">{message}</p>}
      {(error || loadError) && <p role="alert" className="text-red-800">{error || loadError}</p>}
    </main>
  )
}
