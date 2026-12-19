import { Sprite } from "@/components/ui/Sprite"
import type { SpriteId } from "@/sprites"

interface ItemIconProps {
  id: SpriteId
  label?: string
  count?: number
  scale?: number
  className?: string
}

export function ItemIcon({
  id,
  label,
  count,
  scale = 2,
  className = "",
}: ItemIconProps) {
  return (
    <div
      className={`inline-flex items-center gap-1.5 border-[2px] border-foreground bg-white px-2 py-1 retro ${className}`}
      title={label}
    >
      <Sprite id={id} scale={scale} alt={label || id} />
      {label && <span className="text-base font-bold text-foreground">{label}</span>}
      {typeof count === "number" && (
        <span className="text-base font-bold text-primary">x{count}</span>
      )}
    </div>
  )
}
