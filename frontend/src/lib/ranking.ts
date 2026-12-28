import type { Resources } from "@/lib/gameData"

export type TeamScore = Resources & { teamId: number }
export type RankedTeam = TeamScore & { rank: number }

/** Đọc RES_LIST / MATCH_RESULT: đội|vàng|sắt|đá|gỗ|đội|... (đúng thứ tự server đã xếp) */
export function parseScores(parts: string[]): TeamScore[] {
  const rows: TeamScore[] = []
  for (let i = 0; i + 4 < parts.length; i += 5) {
    const [teamId, gold, iron, stone, wood] = parts.slice(i, i + 5).map(Number)
    rows.push({ teamId, gold, iron, stone, wood })
  }
  return rows
}

const sameScore = (a: TeamScore, b: TeamScore) =>
  a.gold === b.gold && a.iron === b.iron && a.stone === b.stone && a.wood === b.wood

/**
 * Gán hạng kiểu huy chương (1, 1, 3). GIỮ NGUYÊN thứ tự server gửi:
 * server đã xếp theo vàng → sắt → đá → gỗ; khi bằng nhau hoàn toàn server xếp
 * theo ID đội (không phải luật đề), nên giao diện cho đồng hạng.
 */
export function rankTeams(rows: TeamScore[]): RankedTeam[] {
  return rows.map((row, i) => {
    let rank = i + 1
    for (let j = i - 1; j >= 0 && sameScore(rows[j], row); j--) rank = j + 1
    return { ...row, rank }
  })
}

export const winners = (ranked: RankedTeam[]) => ranked.filter((t) => t.rank === 1)
