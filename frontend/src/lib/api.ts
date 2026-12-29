import { ANSWER_COOLDOWN_SECONDS } from "@/lib/gameData"
import { ServerError, wsClient } from "@/lib/wsClient"

/** Mã lỗi server → câu tiếng Việt ngắn cho người chơi */
const ERROR_TEXT: Record<string, string> = {
  // đăng nhập, tài khoản
  ERR_AUTH: "Sai tên đăng nhập hoặc mật khẩu.",
  ERR_EXISTS: "Tên đăng nhập đã có người dùng.",
  ERR_ALREADY_ONLINE: "Tài khoản đang đăng nhập ở nơi khác.",
  ERR_UNAUTHORIZED: "Phiên đăng nhập đã hết. Hãy đăng nhập lại.",
  ERR_BAD_ARGS: "Thông tin gửi lên chưa hợp lệ.",
  ERR_FORBIDDEN: "Bạn không có quyền làm việc này.",
  ERR_INTERNAL: "Máy chủ gặp lỗi. Thử lại sau.",
  ERR_UNKNOWN_CMD: "Máy chủ chưa hỗ trợ thao tác này.",
  // đội
  ERR_TEAM_NOT_FOUND: "Không tìm thấy đội.",
  ERR_TEAM_EXISTS: "Tên đội đã có hoặc bạn đã ở trong một đội.",
  ERR_TEAM_FULL: "Đội đã đủ 3 người.",
  ERR_NOT_FOUND: "Không tìm thấy.",
  ERR_FULL: "Đã đầy.",
  // trận đấu (game.c)
  FORBIDDEN: "Bạn không có quyền làm việc này.",
  BAD_ARGS: "Thông tin gửi lên chưa hợp lệ.",
  MATCH_RUNNING: "Trận đấu đang diễn ra.",
  MATCH_NOT_RUNNING: "Trận đấu không diễn ra.",
  MATCH_NOT_ENDED: "Trận đấu chưa kết thúc.",
  NOT_ENOUGH_TEAMS: "Cần ít nhất 2 đội.",
  WRONG_ANSWER: "Sai rồi! Đợi 1 phút để trả lời câu hỏi khác.",
  ANSWER_COOLDOWN: "Đang chờ phạt 1 phút sau khi trả lời sai.",
  ALREADY_MINED: "Đội bạn đã khai thác loại này.",
  NOT_ENOUGH: "Không đủ tài nguyên.",
  USER_NOT_FOUND: "Không có người chơi tên này.",
  ALREADY_IN_TEAM: "Người này đã có đội.",
  ALREADY_INVITED: "Đã mời người này rồi.",
  TEAM_FULL: "Đội đã đủ 3 người.",
  INVITE_NOT_FOUND: "Lời mời không còn nữa.",
  TOO_MANY_INVITES: "Quá nhiều lời mời. Thử lại sau.",
  STORAGE: "Máy chủ chưa lưu được. Thử lại.",
  // lâu đài (castle.c)
  CASTLE_NOT_FOUND: "Không tìm thấy lâu đài.",
  ITEM_UNAVAILABLE: "Đội bạn không còn vật phẩm này.",
  STALE_CASTLE: "Lâu đài vừa thay đổi. Đã tải lại.",
  NO_WALL: "Tường này đã bị phá.",
  CASTLE_DEFENDED: "Phải phá hết tường trước.",
  QUESTION_UNAVAILABLE: "Lâu đài chưa có câu hỏi.",
}

export function errorCode(error: unknown): string {
  return error instanceof ServerError ? error.code : ""
}

export function cooldownSeconds(error: unknown): number | null {
  if (!(error instanceof ServerError)) return null
  if (error.code === "WRONG_ANSWER") return ANSWER_COOLDOWN_SECONDS
  if (error.code === "ANSWER_COOLDOWN") {
    const sec = Number(error.message)
    return Number.isFinite(sec) && sec > 0 ? Math.ceil(sec) : ANSWER_COOLDOWN_SECONDS
  }
  return null
}

export function errorText(error: unknown): string {
  if (error instanceof ServerError) {
    if (error.code === "ANSWER_COOLDOWN") {
      const sec = Number(error.message)
      return Number.isFinite(sec) && sec > 0
        ? `Vui lòng đợi ${Math.ceil(sec)}s mới được trả lời câu hỏi khác.`
        : ERROR_TEXT.ANSWER_COOLDOWN
    }
    return ERROR_TEXT[error.code] ?? error.message
  }
  if (error instanceof Error) return error.message
  return "Mất kết nối với máy chủ."
}

/** Gửi một lệnh, trả về các phần sau OK|reqId. Lỗi thì ném ServerError. */
export function call(cmd: string, ...args: (string | number)[]): Promise<string[]> {
  return wsClient.sendCommand(cmd, args)
}

/** Nghe push theo tên (không có tiền tố PUSH_). Trả về hàm hủy. */
export function onPush(listener: (name: string, data: string[]) => void): () => void {
  return wsClient.onPush(({ cmd, data }) => listener(cmd.replace(/^PUSH_/, ""), data))
}
