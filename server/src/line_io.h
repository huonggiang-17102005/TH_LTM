#ifndef LINE_IO_H
#define LINE_IO_H

#include <stddef.h>
#include "../../common/protocol_auth.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LINE_BUF_CAPACITY (PROTO_MAX_LINE * 2)

#define LINE_OK            1
#define LINE_NEED_MORE     0
#define LINE_ERR_INVALID  -1
#define LINE_ERR_TOO_LONG -2

/* Bộ đệm tích lũy dữ liệu TCP theo từng kết nối để tách dòng theo '\n' */
typedef struct {
    char buf[LINE_BUF_CAPACITY];
    size_t len;
    int discard_oversize; /* cờ bỏ qua phần còn lại của dòng vượt quá PROTO_MAX_LINE */
} LineBuffer;

/* Cấu trúc một bản tin sau khi tách các trường ngăn cách bởi '|' */
typedef struct {
    char *cmd;
    char *req_id;
    int argc;
    char *argv[PROTO_MAX_ARGS];
} ProtoMsg;

void line_buf_init(LineBuffer *lb);

/* Nạp mảng byte vừa nhận từ recv() vào bộ đệm */
int line_buf_feed(LineBuffer *lb, const char *data, size_t data_len);

/* Lấy ra 1 dòng hoàn chỉnh (đã bỏ '\r' và '\n').
 * Trả về:
 *   LINE_OK (1)           : lấy được 1 dòng hợp lệ vào out_line
 *   LINE_NEED_MORE (0)    : chưa gặp '\n' (gói tin đang bị vỡ, chờ nhận thêm)
 *   LINE_ERR_TOO_LONG (-2): dòng vừa kết thúc vượt quá kích thước cho phép
 */
int line_buf_pop_line(LineBuffer *lb, char *out_line, size_t out_sz);

/* Gửi đủ len byte qua socket TCP (lặp send() tới khi hết dữ liệu) */
int net_send_all(int sock_fd, const char *data, size_t len);

/* Gửi một chuỗi lệnh kết thúc bằng '\n' */
int net_send_line(int sock_fd, const char *line);

/* Đọc dữ liệu từ socket vào LineBuffer.
 * Trả về số byte đọc được (> 0), 0 nếu phía bên kia đóng kết nối, -1 nếu lỗi.
 */
int net_recv_feed(int sock_fd, LineBuffer *lb);

/* Tách dòng lệnh dạng CMD|req_id|arg1|arg2... trực tiếp trên vùng nhớ của line.
 * Trả về 0 nếu hợp lệ (có ít nhất CMD và req_id), -1 nếu sai định dạng.
 */
int proto_parse_line(char *line, ProtoMsg *out_msg);

#ifdef __cplusplus
}
#endif

#endif /* LINE_IO_H */
