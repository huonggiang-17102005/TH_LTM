// Hai hàm nói chuyện với server
export type Request = (command: string) => Promise<string>            // gửi lệnh, chờ câu trả lời
export type Subscribe = (listen: (line: string) => void) => () => void // nghe push, trả về hàm hủy nghe

// Đổi mã lỗi thành câu tiếng Việt cho người chơi đọc
const ERRORS: Record<string, string> = {
  FORBIDDEN: "Bạn không có quyền làm việc này.",
  BAD_ARGS: "Lệnh gửi lên bị sai.",
  MATCH_RUNNING: "Trận đấu đang diễn ra rồi.",
  MATCH_NOT_RUNNING: "Trận đấu chưa diễn ra.",
  MATCH_NOT_ENDED: "Trận đấu chưa kết thúc.",
  NOT_ENOUGH_TEAMS: "Cần ít nhất 2 đội.",
  WRONG_ANSWER: "Sai rồi, thử lại nhé.",
  ALREADY_MINED: "Đội bạn đã khai thác loại này ở bãi này rồi.",
  NOT_ENOUGH: "Không đủ tài nguyên.",
  USER_NOT_FOUND: "Không có người chơi tên này.",
  ALREADY_IN_TEAM: "Người này đã có đội.",
  ALREADY_INVITED: "Bạn đã mời người này rồi.",
  TEAM_FULL: "Đội đã đủ 3 người.",
  INVITE_NOT_FOUND: "Lời mời không còn nữa.",
}

/** Gửi lệnh. Thành công thì trả các phần sau chữ OK. Lỗi thì ném ra câu tiếng Việt. */
export async function ask(request: Request, command: string): Promise<string[]> {
  const [status, ...parts] = (await request(command)).trimEnd().split("|")
  if (status !== "OK") throw new Error(ERRORS[parts[0]] ?? `Lỗi: ${parts[0]}`)
  return parts
}

export function errorText(error: unknown) {
  return error instanceof Error ? error.message : "Mất kết nối với server."
}