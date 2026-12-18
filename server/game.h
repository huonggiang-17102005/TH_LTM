#ifndef GAME_H
#define GAME_H

#include <time.h>
#include "../common/game_protocol.h"

/* Hàm gửi tin cho một người. user = 0 nghĩa là gửi cho tất cả. Phần của A làm hàm này. */
typedef void (*PushFn)(int user, const char *line);

extern int g_tick_seconds;    /* bình thường là 30, khi thử cho nhỏ lại */
extern int g_match_seconds;   /* bình thường là 14400 */

void game_init(PushFn push);

/* Nhận 1 dòng lệnh (đã bỏ \n) của người dùng user.
   Trả 1 nếu là lệnh của C và đã viết câu trả lời vào reply. Trả 0 nếu là lệnh của người khác. */
int game_handle(int user, const char *line, char reply[LINE_CAP], time_t now);

/* Đồng hồ gọi mỗi giây */
void game_tick(time_t now);

/* Phần của D gọi khi một đội chiếm được lâu đài */
void game_set_castle_owner(int castle, int team);

/* Lệnh tạm khi chưa có phần của A và B */
void game_dev_add_user(int user, const char *name);

#endif