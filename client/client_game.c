#include "client_game.h"
#include <stdio.h>
#include <string.h>

/* Mỗi hàm chỉ làm 1 việc: ghép thành 1 dòng rồi nhờ hàm gửi của A */

int client_team_invite(GameClient c, const char *username) {
    char line[64];
    if (strchr(username, '|') || strlen(username) > 31) return -1;   /* tên có | sẽ làm hỏng lệnh */
    snprintf(line, sizeof line, "TEAM_INVITE|%s\n", username);
    return c.send_line(c.context, line);
}

int client_invite_reply(GameClient c, int invite_id, int accept) {
    char line[64];
    snprintf(line, sizeof line, "INVITE_REPLY|%d|%d\n", invite_id, accept ? 1 : 0);
    return c.send_line(c.context, line);
}

int client_mine_question(GameClient c, int mine, int type) {
    char line[64];
    snprintf(line, sizeof line, "MINE_QUESTION|%d|%d\n", mine, type);
    return c.send_line(c.context, line);
}

int client_mine_answer(GameClient c, int mine, int type, int option) {
    char line[64];
    snprintf(line, sizeof line, "MINE_ANSWER|%d|%d|%d\n", mine, type, option);
    return c.send_line(c.context, line);
}

int client_shop_buy(GameClient c, int item, int qty) {
    char line[64];
    snprintf(line, sizeof line, "SHOP_BUY|%d|%d\n", item, qty);
    return c.send_line(c.context, line);
}

/* Các lệnh không có thông tin kèm theo */
int client_invite_list(GameClient c)  { return c.send_line(c.context, "INVITE_LIST\n"); }
int client_match_start(GameClient c)  { return c.send_line(c.context, "MATCH_START\n"); }
int client_map_info(GameClient c)     { return c.send_line(c.context, "MAP_INFO\n"); }
int client_inventory(GameClient c)    { return c.send_line(c.context, "INVENTORY\n"); }
int client_res_list(GameClient c)     { return c.send_line(c.context, "RES_LIST\n"); }
int client_match_result(GameClient c) { return c.send_line(c.context, "MATCH_RESULT\n"); }

int client_parse_res_update(const char *line, ResUpdate *out) {
    char extra;
    return sscanf(line, "RES_UPDATE|%ld|%ld|%ld|%ld%c",
                  &out->gold, &out->iron, &out->stone, &out->wood, &extra) == 4;
}

int client_parse_invite_new(const char *line, InviteNew *out) {
    char extra;
    return sscanf(line, "INVITE_NEW|%d|%d|%31[^|]|%31[^|]%c",
                  &out->invite_id, &out->team_id, out->team_name, out->from, &extra) == 4;
}