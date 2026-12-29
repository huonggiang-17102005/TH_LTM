export const SPRITES = {
  // ===== A: đăng nhập / menu =====
  castle: { src: "/assets/custom/castle.png", size: 16 },

  // ===== B: đội chơi (Tiny Creatures 16x16) =====
  creature_knight: { src: "/assets/creatures/knight.svg", size: 16 },
  creature_slime: { src: "/assets/creatures/slime.svg", size: 16 },
  creature_mage: { src: "/assets/creatures/mage.svg", size: 16 },
  creature_dragon: { src: "/assets/creatures/dragon.svg", size: 16 },
  creature_orc: { src: "/assets/creatures/orc.svg", size: 16 },
  creature_cat: { src: "/assets/creatures/cat.svg", size: 16 },

  // ===== C: bản đồ, tài nguyên (Kenney Tiny Town / Dungeon, CC0; gold, stone, iron tự vẽ) =====
  res_gold: { src: "/assets/resources/gold.svg", size: 16 },
  res_iron: { src: "/assets/resources/iron.svg", size: 16 },
  res_stone: { src: "/assets/resources/stone.svg", size: 16 },
  res_wood: { src: "/assets/resources/wood.png", size: 16 },
  ic_mine: { src: "/assets/icons/mine.png", size: 16 },
  ic_grass: { src: "/assets/icons/grass.png", size: 16 },

  // ===== D: lâu đài, vật phẩm, icon trận đấu (catapult, crown, fence, wood_wall, log, alert tự vẽ) =====
  it_fence: { src: "/assets/items/fence.svg", size: 16 },
  it_wood_wall: { src: "/assets/items/wood_wall.svg", size: 16 },
  it_stone_wall: { src: "/assets/items/stone_wall.png", size: 16 },
  it_legend_wall: { src: "/assets/items/legend_wall.png", size: 16 },
  it_ballista: { src: "/assets/items/ballista.png", size: 16 },
  it_catapult: { src: "/assets/items/catapult.svg", size: 16 },
  it_cannon: { src: "/assets/items/cannon.png", size: 16 },
  ic_def: { src: "/assets/icons/def.png", size: 16 },
  ic_atk: { src: "/assets/icons/atk.png", size: 16 },
  ic_crown: { src: "/assets/icons/crown.svg", size: 16 },
  ic_shop: { src: "/assets/icons/shop.png", size: 16 },
  ic_log: { src: "/assets/icons/log.svg", size: 16 },
  ic_trophy: { src: "/assets/icons/trophy.svg", size: 16 },
  ic_alert: { src: "/assets/icons/alert.svg", size: 16 },
} as const

export type SpriteId = keyof typeof SPRITES

export const CREATURE_AVATARS: SpriteId[] = [
  "creature_knight",
  "creature_slime",
  "creature_mage",
  "creature_dragon",
  "creature_orc",
  "creature_cat",
]

export const AVATAR_NAMES: Partial<Record<SpriteId, string>> = {
  creature_knight: "Hiệp Sĩ",
  creature_slime: "Slime",
  creature_mage: "Pháp Sư",
  creature_dragon: "Rồng Lửa",
  creature_orc: "Chiến Binh Orc",
  creature_cat: "Mèo Tinh Linh",
}

export function toAvatar(raw: string | undefined, fallback: SpriteId = "creature_knight"): SpriteId {
  return raw && raw in SPRITES && raw.startsWith("creature_") ? (raw as SpriteId) : fallback
}
