import type { ReactNode } from "react"
import { Group, Layer, Rect, Stage, Text } from "react-konva"

const TILE = 48                 // 1 ô = ảnh 16px phóng 3 lần
const COLS = 16
const ROWS = 10

// Vị trí 6 bãi, tính bằng ô (cột, hàng)
const MINES = [
  { id: 1, col: 1, row: 1 }, { id: 2, col: 7, row: 1 }, { id: 3, col: 13, row: 1 },
  { id: 4, col: 1, row: 7 }, { id: 5, col: 7, row: 7 }, { id: 6, col: 13, row: 7 },
]

type GameMapProps = {
  mined: string[]                          // mined[0] = "100" nghĩa là bãi 1 đã mở gỗ
  onMineClick: (mineId: number) => void
  children?: ReactNode                     // chỗ để D cắm <CastleLayer /> vào
}

export function GameMap({ mined, onMineClick, children }: GameMapProps) {
  return (
    <Stage width={COLS * TILE} height={ROWS * TILE}>
      <Layer imageSmoothingEnabled={false}>
        <Rect width={COLS * TILE} height={ROWS * TILE} fill="#8fd16f" />
        {MINES.map((mine) => {
          const opened = (mined[mine.id - 1] ?? "000").split("").filter((x) => x === "1").length
          return (
            <Group
              key={mine.id}
              x={mine.col * TILE}
              y={mine.row * TILE}
              onClick={() => onMineClick(mine.id)}
              onTap={() => onMineClick(mine.id)}
            >
              <Rect width={TILE * 2} height={TILE * 2} fill={opened ? "#e0b04a" : "#b98b5e"}
                stroke="#3b1d37" strokeWidth={3} />
              <Text text={`Bãi ${mine.id}\n${opened}/3`} width={TILE * 2} height={TILE * 2}
                align="center" verticalAlign="middle" fontSize={18} fill="#3b1d37" />
            </Group>
          )
        })}
      </Layer>
      {children}
    </Stage>
  )
}