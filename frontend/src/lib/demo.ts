import { call, errorCode, errorText } from "@/lib/api"
import { RANK_ORDER, RES } from "@/lib/gameData"
import type { MatchStatus } from "@/lib/types"

/* Công cụ demo (chỉ có trên nhánh demo): kết thúc trận ngay, cộng tài nguyên */

export type DemoScreen = "auth" | "home" | "team" | "match" | "result"

/** Một nút có bấm được không, và nếu không thì vì sao */
export type DemoAction = { enabled: boolean; reason?: string }

const ON: DemoAction = { enabled: true }
const off = (reason: string): DemoAction => ({ enabled: false, reason })

/** Trận có đang diễn ra không (kể cả khi đội mình không tham gia) */
function running(status: MatchStatus) {
  return status.kind === "playing" || status.kind === "locked"
}

/**
 * Nút nào dùng được ở màn nào.
 * - Còn 2 phút, Kết thúc trận: ở mọi màn (cả lobby), miễn là đã đăng nhập và đang có trận.
 * - Cộng tài nguyên: chỉ trong màn trận.
 */
export function demoAvailability(screen: DemoScreen, loggedIn: boolean, status: MatchStatus) {
  if (!loggedIn || screen === "auth") {
    const login = off("Đăng nhập trước")
    return { shorten: login, endMatch: login, addRes: login }
  }
  if (screen === "match") return { shorten: ON, endMatch: ON, addRes: ON }
  const match = running(status) ? ON
    : off(status.kind === "ended" ? "Trận đã kết thúc" : "Chưa có trận nào")
  return { shorten: match, endMatch: match, addRes: off("Chỉ dùng được trong màn trận") }
}

/** Dòng "Trận: …" trong khung demo */
export function demoMatchLabel(screen: DemoScreen, status: MatchStatus): string {
  if (screen === "match") return "● đang diễn ra"
  switch (status.kind) {
    case "playing": return "● đang diễn ra"
    case "locked": return "● đang diễn ra (đội bạn không tham gia)"
    case "ended": return "■ đã kết thúc"
    default: return "○ chưa bắt đầu"
  }
}

export function demoScreenLabel(screen: DemoScreen, hasTeam: boolean): string {
  switch (screen) {
    case "auth": return "Đăng nhập"
    case "home": return "Trang chủ"
    case "team": return hasTeam ? "Phòng đội" : "Tìm đội"
    case "match": return "Trận đấu"
    case "result": return "Kết quả"
  }
}

/** Rút trận đang chạy còn 2 phút (độ dài trận vẫn 4 tiếng). Đồng hồ cập nhật qua push MATCH_TIME. */
export async function demoShorten(): Promise<void> {
  await call("DEMO_SHORTEN")
}

/** Kết thúc trận cho tất cả. Chuyển màn do push MATCH_END lo (App.tsx). */
export async function demoEndMatch(): Promise<void> {
  await call("DEMO_END_MATCH")
}

/** Cộng gói tài nguyên cho đội mình. Trả câu ngắn kiểu "+3000 Sắt · +5000 Đá · +3000 Gỗ". */
export async function demoAddRes(): Promise<string> {
  const [gold, iron, stone, wood] = (await call("DEMO_ADD_RES")).map(Number)
  const added = { gold, iron, stone, wood }
  return RANK_ORDER.filter((k) => added[k] > 0).map((k) => `+${added[k]} ${RES[k].name}`).join(" · ")
}

/** Câu báo lỗi cho lệnh demo */
export function demoErrorText(error: unknown): string {
  if (errorCode(error) === "ERR_UNKNOWN_CMD") return "Server đang chạy bản cũ: build lại (make quiz_server) rồi chạy lại."
  if (errorCode(error) === "MATCH_NOT_RUNNING") return "Không có trận nào đang diễn ra."
  if (errorCode(error) === "ALREADY_SHORT") return "Trận đã còn dưới 2 phút."
  return errorText(error)
}
