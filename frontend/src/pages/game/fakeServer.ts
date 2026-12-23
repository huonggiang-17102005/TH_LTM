const listeners = new Set<(line: string) => void>()
const mined = new Set<string>()             // "1-1" = bãi 1, gỗ
let wood = 0
let stone = 0
let fences = 0
let secondsLeft = 120

function send(line: string) {
  listeners.forEach((listen) => listen(line))
}

setInterval(() => {                           // giả làm đồng hồ: 5 giây phát một lần
  secondsLeft = Math.max(0, secondsLeft - 5)
  wood += 30 * [...mined].filter((key) => key.endsWith("-1")).length
  stone += 15 * [...mined].filter((key) => key.endsWith("-2")).length
  send(`RES_UPDATE|0|0|${stone}|${wood}`)
  if (secondsLeft === 0) send("MATCH_END")
}, 5000)

setTimeout(() => send("INVITE_NEW|7|1|Rong|an"), 2000)   // giả làm có người mời

const QUESTIONS: Record<string, string> = {
  "1": "OK|2 + 3 x 4 bằng mấy?|20|14|24|9",
  "2": "OK|Thủ đô của Việt Nam là?|Huế|Đà Nẵng|Hà Nội|Cần Thơ",
  "3": "OK|1 byte có bao nhiêu bit?|8|4|16|10",
}
const ANSWERS: Record<string, string> = { "1": "2", "2": "3", "3": "1" }

export async function fakeRequest(command: string): Promise<string> {
  const [name, a, b, c] = command.split("|")
  if (name === "MAP_INFO") {
    const mines = [1, 2, 3, 4, 5, 6].map((m) => [1, 2, 3].map((t) => (mined.has(`${m}-${t}`) ? 1 : 0)).join(""))
    return `OK|${secondsLeft}|5|${mines.join("|")}|0|2|0`
  }
  if (name === "INVENTORY") return `OK|${fences}|0|0|0|0|0|0`
  if (name === "MINE_QUESTION") return QUESTIONS[b] ?? "ERR|BAD_ARGS"
  if (name === "MINE_ANSWER") {
    if (mined.has(`${a}-${b}`)) return "ERR|ALREADY_MINED"
    if (ANSWERS[b] !== c) return "ERR|WRONG_ANSWER"
    mined.add(`${a}-${b}`)
    return "OK"
  }
  if (name === "SHOP_BUY") {
    if (a !== "1" || wood < 200 || stone < 50) return "ERR|NOT_ENOUGH"
    wood -= 200
    stone -= 50
    fences += 1
    send(`RES_UPDATE|0|0|${stone}|${wood}`)
    return "OK"
  }
  if (name === "RES_LIST" || name === "MATCH_RESULT") return `OK|2|10|0|0|0|1|0|0|${stone}|${wood}`
  if (name === "INVITE_LIST") return "OK|7|1|Rong|an"
  if (name === "INVITE_REPLY") return "OK"
  return "ERR|BAD_ARGS"
}

export function fakeSubscribe(listen: (line: string) => void) {
  listeners.add(listen)
  return () => { listeners.delete(listen) }
}