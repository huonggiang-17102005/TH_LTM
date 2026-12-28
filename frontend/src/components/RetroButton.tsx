import { cn } from "@/lib/utils"

/* Nút theo đúng kiểu đang dùng ở Login / Menu / Lobby của FE cũ */
const VARIANT = {
  primary:
    "bg-primary hover:bg-primary/90 text-primary-foreground border-[3px] border-foreground shadow-[3px_3px_0px_#3b1d37] active:translate-y-0.5 active:shadow-none",
  secondary:
    "bg-[#ffc9de] hover:bg-[#ffaecb] text-foreground border-[2.5px] border-foreground shadow-[3px_3px_0px_#3b1d37] active:translate-y-0.5 active:shadow-none",
  ghost: "bg-white hover:bg-[#ffe4ef] text-foreground border-[2px] border-foreground",
  success: "bg-[#38b764] hover:bg-[#38b764]/90 text-white border-[2px] border-foreground",
  danger: "bg-destructive hover:bg-destructive/90 text-white border-[2px] border-foreground",
  dangerOutline: "bg-white hover:bg-[#fce8eb] text-[#8c2f23] border-[2.5px] border-[#8c2f23]",
} as const

const SIZE = {
  lg: "px-4 py-2 text-2xl tracking-wider",
  md: "px-3 py-1.5 text-lg",
  sm: "px-2.5 py-0.5 text-base",
  icon: "p-1.5 text-lg",
} as const

export interface RetroButtonProps extends React.ButtonHTMLAttributes<HTMLButtonElement> {
  variant?: keyof typeof VARIANT
  size?: keyof typeof SIZE
}

export function RetroButton({ variant = "secondary", size = "md", className, type = "button", ...props }: RetroButtonProps) {
  return (
    <button
      type={type}
      className={cn(
        "inline-flex items-center justify-center gap-1.5 rounded-none font-bold retro leading-none cursor-pointer transition-all select-none",
        "disabled:opacity-50 disabled:cursor-not-allowed disabled:active:translate-y-0 disabled:shadow-none",
        VARIANT[variant],
        SIZE[size],
        className,
      )}
      {...props}
    />
  )
}
