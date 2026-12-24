import { Group, Layer, Rect, Text } from "react-konva"

export function CastleLayer({ owners, onSelect }: {
  owners: number[]
  onSelect: (id: number) => void
}) {
  return (
    <Layer>
      {owners.map((owner, index) => {
        const id = index + 1
        return (
          <Group key={id} x={48 + index * 288} y={192}
            onClick={() => onSelect(id)} onTap={() => onSelect(id)}>
            <Rect width={96} height={96} fill={owner ? "#fabf64" : "#f9e7ca"}
              stroke="#3b1d37" strokeWidth={3} />
            <Text text={`Lâu đài ${id}\n${owner ? `Đội #${owner}` : "Vô chủ"}`}
              width={96} height={96} align="center" verticalAlign="middle"
              fontSize={16} fill="#3b1d37" />
          </Group>
        )
      })}
    </Layer>
  )
}
