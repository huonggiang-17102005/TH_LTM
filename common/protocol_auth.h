#ifndef PROTOCOL_AUTH_H
#define PROTOCOL_AUTH_H

/* Giao thức text dạng dòng: CMD|req_id|arg1|arg2...\n
 * Dải lệnh & mã lỗi cốt lõi của Người A (Lõi mạng, Xác thực & Phiên)
 */

#define SERVER_DEFAULT_PORT   9000
#define PROTO_MAX_LINE        4096
#define PROTO_MAX_ARGS        16

/* Lệnh xác thực & phiên (không yêu cầu đăng nhập trước cho REGISTER/LOGIN/PING) */
#define CMD_AUTH_REGISTER     "AUTH_REGISTER"
#define CMD_AUTH_LOGIN        "AUTH_LOGIN"
#define CMD_AUTH_LOGOUT       "AUTH_LOGOUT"
#define CMD_PING              "PING"

/* Server -> Client Push của tầng phiên */
#define PUSH_FORCE_LOGOUT     "PUSH_FORCE_LOGOUT"

/* Mã lỗi chuẩn tầng Lõi mạng & Tài khoản */
#define ERR_AUTH              "ERR_AUTH"
#define ERR_EXISTS            "ERR_EXISTS"
#define ERR_ALREADY_ONLINE    "ERR_ALREADY_ONLINE"
#define ERR_UNAUTHORIZED      "ERR_UNAUTHORIZED"
#define ERR_UNKNOWN_CMD       "ERR_UNKNOWN_CMD"

#ifndef ERR_BAD_ARGS
#define ERR_BAD_ARGS          "ERR_BAD_ARGS"
#endif

#ifndef ERR_FORBIDDEN
#define ERR_FORBIDDEN         "ERR_FORBIDDEN"
#endif

#ifndef ERR_INTERNAL
#define ERR_INTERNAL          "ERR_INTERNAL"
#endif

#endif /* PROTOCOL_AUTH_H */
