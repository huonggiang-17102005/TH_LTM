import { call } from "@/lib/api"
import { CASTLE_COUNT, CASTLE_GOLD, MINE_TYPES, type Resources } from "@/lib/gameData"
import { parseScores, type TeamScore } from "@/lib/ranking"

export type CastleState = { id: number; owner: number; rev: number; walls: number[] }   // walls[0..3] = số Rào, T.gỗ, T.đá, T.HT

export type MatchSnapshot = {
  left: number
  nextPay: number
  /** mined[bãi-1][0..2] = đội mình đã mở Gỗ / Đá / Sắt chưa */
  mined: boolean[][]
  castles: CastleState[]
  bag: number[]           // bag[itemId-1]
  scores: TeamScore[]
}

export async function loadCastle(id: number): Promise<CastleState> {
  const [owner, rev, ...walls] = (await call("CASTLE_INFO", id)).map(Number)
  return { id, owner, rev, walls: walls.slice(0, 4) }
}

/** Hỏi server mọi thứ màn trận cần (không có lệnh gộp nên gọi nhiều lệnh) */
export async function loadSnapshot(): Promise<MatchSnapshot> {
  const [left, nextPay, ...rest] = await call("MAP_INFO")
  const [bag, ranking, ...castles] = await Promise.all([
    call("INVENTORY"),
    call("RES_LIST"),
    ...Array.from({ length: CASTLE_COUNT }, (_, i) => loadCastle(i + 1)),
  ])
  return {
    left: Number(left),
    nextPay: Number(nextPay),
    mined: rest.slice(0, 6).map((s) => [0, 1, 2].map((i) => s[i] === "1")),
    castles: castles as CastleState[],
    bag: (bag as string[]).map(Number),
    scores: parseScores(ranking as string[]),
  }
}

/** Tài nguyên đội mình nhận mỗi lượt phát (30s) */
export function incomePerTick(mined: boolean[][], castles: CastleState[], myTeamId: number): Resources {
  const income: Resources = { gold: 0, iron: 0, stone: 0, wood: 0 }
  for (const mine of mined)
    MINE_TYPES.forEach((t, i) => { if (mine[i]) income[t.key] += t.income })
  income.gold = castles.filter((c) => c.owner === myTeamId).length * CASTLE_GOLD
  return income
}

export type LogEntry = { id: number; time: string; text: string; tone: "info" | "good" | "bad" }
