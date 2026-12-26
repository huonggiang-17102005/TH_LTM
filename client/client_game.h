#ifndef CLIENT_GAME_H
#define CLIENT_GAME_H

/* Cùng kiểu với CastleClient của D. send_line là hàm gửi một dòng do A viết. */
typedef struct {
    void *context;
    int (*send_line)(void *context, const char *line);
    const char *request_id;
} GameClient;

int client_team_invite(GameClient c, const char *username);
int client_invite_reply(GameClient c, int invite_id, int accept);
int client_invite_list(GameClient c);
int client_match_start(GameClient c);
int client_map_info(GameClient c);
int client_mine_question(GameClient c, int mine, int type);
int client_mine_answer(GameClient c, int mine, int type, int option);
int client_shop_buy(GameClient c, int item, int qty);
int client_inventory(GameClient c);
int client_res_list(GameClient c);
int client_match_result(GameClient c);

/* Đọc push. Trả 1 nếu đúng loại và đọc được. line đã bỏ \n */
typedef struct { long gold, iron, stone, wood; } ResUpdate;
typedef struct { int invite_id, team_id; char team_name[32], from[32]; } InviteNew;

int client_parse_res_update(const char *line, ResUpdate *out);
int client_parse_invite_new(const char *line, InviteNew *out);

#endif