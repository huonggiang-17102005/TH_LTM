#ifndef PROTOCOL_TEAM_H
#define PROTOCOL_TEAM_H

/* Giao thức text dạng dòng: CMD|req_id|arg1|arg2...\n
 * Dải lệnh của Người B (Quản lý Đội chơi)
 */

#define CMD_TEAM_CREATE       "TEAM_CREATE"
#define CMD_TEAM_DELETE       "TEAM_DELETE"
#define CMD_TEAM_LIST         "TEAM_LIST"
#define CMD_TEAM_MEMBERS      "TEAM_MEMBERS"
#define CMD_TEAM_JOIN_REQ     "TEAM_JOIN_REQ"
#define CMD_TEAM_REQUESTS     "TEAM_REQUESTS"
#define CMD_TEAM_JOIN_APPROVE "TEAM_JOIN_APPROVE"
#define CMD_TEAM_JOIN_REJECT  "TEAM_JOIN_REJECT"
#define CMD_TEAM_LEAVE        "TEAM_LEAVE"
#define CMD_TEAM_KICK         "TEAM_KICK"

/* Server -> Client Push */
#define PUSH_JOIN_REQ         "PUSH_JOIN_REQ"
#define PUSH_TEAM_UPDATE      "PUSH_TEAM_UPDATE"
#define PUSH_KICKED           "PUSH_KICKED"

/* Mã lỗi chuẩn */
#define ERR_TEAM_NOT_FOUND    "ERR_TEAM_NOT_FOUND"
#define ERR_TEAM_EXISTS       "ERR_TEAM_EXISTS"
#define ERR_TEAM_FULL         "ERR_TEAM_FULL"
#define ERR_FORBIDDEN         "ERR_FORBIDDEN"
#define ERR_BAD_ARGS          "ERR_BAD_ARGS"
#define ERR_INTERNAL          "ERR_INTERNAL"

#endif /* PROTOCOL_TEAM_H */
