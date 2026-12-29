import type { SpriteId } from "@/sprites"

/* Số liệu theo đề bài, khớp với server/game.c và server/castle.c.
   Chỉ để HIỂN THỊ: server mới là nơi tính thật. */

export const MINE_COUNT = 6
export const CASTLE_COUNT = 3
export const TEAM_SIZE_MAX = 3
export const MIN_TEAMS = 2
export const TICK_SECONDS = 30
export const ANSWER_COOLDOWN_SECONDS = 60
export const CASTLE_GOLD = 5

export type ResKey = "gold" | "iron" | "stone" | "wood"
export type Resources = Record<ResKey, number>
export const EMPTY_RES: Resources = { gold: 0, iron: 0, stone: 0, wood: 0 }

export const RES: Record<ResKey, { name: string; sprite: SpriteId }> = {
  gold: { name: "Vàng", sprite: "res_gold" },
  iron: { name: "Sắt", sprite: "res_iron" },
  stone: { name: "Đá", sprite: "res_stone" },
  wood: { name: "Gỗ", sprite: "res_wood" },
}
/** Thứ tự xếp hạng theo đề: vàng → sắt → đá → gỗ */
export const RANK_ORDER: ResKey[] = ["gold", "iron", "stone", "wood"]

/** 3 loại ở bãi. id khớp enum WOOD=1, STONE=2, IRON=3 của server */
export const MINE_TYPES = [
  { id: 1, key: "wood" as const, income: 30 },
  { id: 2, key: "stone" as const, income: 15 },
  { id: 3, key: "iron" as const, income: 5 },
]

export type ItemKind = "wall" | "weapon"
export type Item = {
  id: number
  kind: ItemKind
  name: string
  short: string
  sprite: SpriteId
  power: number
  price: Partial<Resources>
}

/** 7 vật phẩm. id khớp ITEM_* của server */
export const ITEMS: Item[] = [
  { id: 1, kind: "wall", name: "Rào", short: "Rào", sprite: "it_fence", power: 200, price: { wood: 200, stone: 50 } },
  { id: 2, kind: "wall", name: "Tường gỗ", short: "T.gỗ", sprite: "it_wood_wall", power: 1000, price: { wood: 1000, stone: 100, iron: 100 } },
  { id: 3, kind: "wall", name: "Tường đá", short: "T.đá", sprite: "it_stone_wall", power: 3000, price: { wood: 200, stone: 1000, iron: 200 } },
  { id: 4, kind: "wall", name: "Tường huyền thoại", short: "T.HT", sprite: "it_legend_wall", power: 8000, price: { wood: 1000, stone: 2000, iron: 1000 } },
  { id: 5, kind: "weapon", name: "Nỏ", short: "Nỏ", sprite: "it_ballista", power: 1000, price: { wood: 1500, iron: 200 } },
  { id: 6, kind: "weapon", name: "Máy bắn đá", short: "Máy bắn đá", sprite: "it_catapult", power: 3000, price: { wood: 400, stone: 1500, iron: 300 } },
  { id: 7, kind: "weapon", name: "Đại bác", short: "Đại bác", sprite: "it_cannon", power: 8000, price: { wood: 500, stone: 2500, iron: 1800 } },
]
export const WALLS = ITEMS.filter((i) => i.kind === "wall")
export const WEAPONS = ITEMS.filter((i) => i.kind === "weapon")
export const itemById = (id: number) => ITEMS.find((i) => i.id === id)

export function canAfford(res: Resources, price: Partial<Resources>) {
  return (Object.keys(price) as ResKey[]).every((k) => res[k] >= (price[k] ?? 0))
}

export function formatTime(totalSeconds: number) {
  const s = Math.max(0, Math.floor(totalSeconds))
  const h = Math.floor(s / 3600)
  const m = Math.floor((s % 3600) / 60)
  const sec = s % 60
  const pad = (n: number) => String(n).padStart(2, "0")
  return h > 0 ? `${h}:${pad(m)}:${pad(sec)}` : `${pad(m)}:${pad(sec)}`
}
