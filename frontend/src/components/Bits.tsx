import { Info } from "lucide-react"
import { Sprite } from "@/components/ui/Sprite"
import { RES, type ResKey } from "@/lib/gameData"
import { cn } from "@/lib/utils"
import type { SpriteId } from "@/sprites"

/** ⓘ: chữ luật đầy đủ nằm trong tooltip, không in thẳng ra màn */
export function Tip({ text, className }: { text: string; className?: string }) {
  return (
    <span className={cn("relative inline-flex group align-middle", className)} tabIndex={0} aria-label={text}>
      <Info className="size-4 text-muted-foreground group-hover:text-primary cursor-help" />
      <span
        role="tooltip"
        className="pointer-events-none absolute left-1/2 top-full z-50 mt-1 hidden w-max max-w-64 -translate-x-1/2 border-[2px] border-foreground bg-[#fff6f9] px-2 py-1 text-base leading-tight text-foreground shadow-[3px_3px_0px_#3b1d37] retro whitespace-normal group-hover:block group-focus:block"
      >
        {text}
      </span>
    </span>
  )
}

/** Icon tài nguyên + số. Không ghi chữ "Gỗ", "Đá"... (tooltip có tên) */
export function ResAmount({ res, value, scale = 2, className, sign }: {
  res: ResKey
  value: number | string
  scale?: number
  className?: string
  sign?: boolean
}) {
  const shown = typeof value === "number" ? `${sign && value > 0 ? "+" : ""}${value.toLocaleString("vi-VN")}` : value
  return (
    <span className={cn("inline-flex items-center gap-1 tabular-nums", className)} title={RES[res].name}>
      <Sprite id={RES[res].sprite} scale={scale} alt={RES[res].name} />
      <span>{shown}</span>
    </span>
  )
}

/** Huy hiệu trạng thái 1–2 chữ: CHỜ, ĐANG ĐẤU, ĐẦY, XONG... */
export function Tag({ children, tone = "default", className }: {
  children: React.ReactNode
  tone?: "default" | "primary" | "success" | "danger" | "muted"
  className?: string
}) {
  const toneClass = {
    default: "bg-[#fecbdf] text-foreground",
    primary: "bg-primary text-primary-foreground",
    success: "bg-[#38b764] text-white",
    danger: "bg-destructive text-white",
    muted: "bg-[#ffe4ef] text-muted-foreground",
  }[tone]
  return (
    <span className={cn("inline-flex items-center gap-1 border-[2px] border-foreground px-1.5 py-0.5 text-sm font-bold leading-none retro", toneClass, className)}>
      {children}
    </span>
  )
}

/** Sprite đội + tên đội: dùng mọi nơi thay cho "Đội #id" */
export function TeamTag({ name, avatar, scale = 2, className, you }: {
  name: string
  avatar: SpriteId
  scale?: number
  className?: string
  you?: boolean
}) {
  return (
    <span className={cn("inline-flex items-center gap-1.5 font-bold", className)}>
      <Sprite id={avatar} scale={scale} alt="" />
      <span className="truncate">{name}</span>
      {you && <span className="text-primary">◄</span>}
    </span>
  )
}

/** Logo QUIZ CASTLE (giữ nguyên kiểu màn Đăng nhập / Menu cũ) */
export function Logo({ small }: { small?: boolean }) {
  return (
    <div className={cn("flex items-center justify-center gap-4", small ? "mb-3" : "mb-6")}>
      <Sprite id="castle" scale={small ? 3 : 5} />
      <div className="flex flex-col text-left leading-[0.85] font-black tracking-widest text-primary retro">
        <span className={cn(small ? "text-4xl" : "text-6xl md:text-7xl", "drop-shadow-[3px_3px_0_#ffffff]")}>QUIZ</span>
        <span className={cn(small ? "text-4xl" : "text-6xl md:text-7xl", "drop-shadow-[3px_3px_0_#ffffff]")}>CASTLE</span>
      </div>
    </div>
  )
}

/** Dải thông báo (kiểu dải xanh ở Lobby cũ) */
export function Notice({ children, onClose, tone = "success" }: {
  children: React.ReactNode
  onClose?: () => void
  tone?: "success" | "info"
}) {
  return (
    <div className={cn(
      "flex items-center justify-between gap-3 border-[2.5px] border-foreground px-4 py-2 text-lg font-bold text-foreground retro",
      tone === "success" ? "bg-[#e6f4ea]" : "bg-[#fff0f6]",
    )}>
      <span>{children}</span>
      {onClose && <button type="button" onClick={onClose} className="text-sm underline cursor-pointer" aria-label="Đóng">✕</button>}
    </div>
  )
}

/** Tiêu đề khung: icon + chữ ngắn */
export function CardTitle({ children, right }: { children: React.ReactNode; right?: React.ReactNode }) {
  return (
    <div className="flex items-center justify-between gap-2">
      <h2 className="flex items-center gap-2 text-2xl font-bold text-primary retro">{children}</h2>
      {right}
    </div>
  )
}

/** Tab đơn giản theo phong cách tab Đăng nhập / Đăng ký cũ */
export function Tabs<T extends string>({ value, onChange, items, className }: {
  value: T
  onChange: (v: T) => void
  items: { value: T; label: React.ReactNode; title?: string }[]
  className?: string
}) {
  return (
    <div className={cn("flex border-[2.5px] border-foreground bg-[#fecbdf]", className)} role="tablist">
      {items.map((item, i) => (
        <button
          key={item.value}
          type="button"
          role="tab"
          aria-selected={value === item.value}
          title={item.title}
          onClick={() => onChange(item.value)}
          className={cn(
            "flex flex-1 items-center justify-center gap-1.5 py-1.5 text-lg font-bold retro cursor-pointer",
            i > 0 && "border-l-[2.5px] border-foreground",
            value === item.value ? "bg-primary text-primary-foreground" : "text-foreground hover:bg-[#ffaecb]",
          )}
        >
          {item.label}
        </button>
      ))}
    </div>
  )
}
