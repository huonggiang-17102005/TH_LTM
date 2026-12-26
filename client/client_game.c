#include "client_game.h"
#include <stdio.h>
#include <string.h>

static int send_game(GameClient c, const char *cmd, const char *args) {
    const char *id = c.request_id;
    if (!c.send_line || !id || !*id || strlen(id) > 63 || strpbrk(id, "|\r\n"))
        return -1;
    char line[160];
    int len = (args && *args)
        ? snprintf(line, sizeof line, "%s|%s|%s\n", cmd, id, args)
        : snprintf(line, sizeof line, "%s|%s\n", cmd, id);
    if (len < 0 || (size_t)len >= sizeof line) return -1;
    return c.send_line(c.context, line);
}

/* Mỗi hàm chỉ làm 1 việc: ghép thành 1 dòng đúng chuẩn CMD|req_id|args rồi nhờ hàm gửi của A */

int client_team_invite(GameClient c, const char *username) {
    if (!username || !*username || strpbrk(username, "|\r\n") || strlen(username) > 31)
        return -1;
    return send_game(c, "TEAM_INVITE", username);
}

int client_invite_reply(GameClient c, int invite_id, int accept) {
    char args[48];
    snprintf(args, sizeof args, "%d|%d", invite_id, accept ? 1 : 0);
    return send_game(c, "INVITE_REPLY", args);
}

int client_mine_question(GameClient c, int mine, int type) {
    char args[48];
    snprintf(args, sizeof args, "%d|%d", mine, type);
    return send_game(c, "MINE_QUESTION", args);
}

int client_mine_answer(GameClient c, int mine, int type, int option) {
    char args[48];
    snprintf(args, sizeof args, "%d|%d|%d", mine, type, option);
    return send_game(c, "MINE_ANSWER", args);
}

int client_shop_buy(GameClient c, int item, int qty) {
    char args[48];
    snprintf(args, sizeof args, "%d|%d", item, qty);
    return send_game(c, "SHOP_BUY", args);
}

/* Các lệnh không có tham số kèm theo */
int client_invite_list(GameClient c)  { return send_game(c, "INVITE_LIST", NULL); }
int client_match_start(GameClient c)  { return send_game(c, "MATCH_START", NULL); }
int client_map_info(GameClient c)     { return send_game(c, "MAP_INFO", NULL); }
int client_inventory(GameClient c)    { return send_game(c, "INVENTORY", NULL); }
int client_res_list(GameClient c)     { return send_game(c, "RES_LIST", NULL); }
int client_match_result(GameClient c) { return send_game(c, "MATCH_RESULT", NULL); }

int client_parse_res_update(const char *line, ResUpdate *out) {
    char extra;
    if (!line || !out) return 0;
    return sscanf(line, "PUSH_RES_UPDATE|0|%ld|%ld|%ld|%ld%c",
                  &out->gold, &out->iron, &out->stone, &out->wood, &extra) == 4;
}

int client_parse_invite_new(const char *line, InviteNew *out) {
    char extra;
    if (!line || !out) return 0;
    return sscanf(line, "PUSH_INVITE_NEW|0|%d|%d|%31[^|]|%31[^|]%c",
                  &out->invite_id, &out->team_id, out->team_name, out->from, &extra) == 4;
}