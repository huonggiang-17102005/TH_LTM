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

  // ===== C: bản đồ, tài nguyên =====

  // ===== D: lâu đài, vũ khí =====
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
