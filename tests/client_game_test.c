#include "../client/client_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static char sent[160];

/* Hàm gửi giả: không gửi qua mạng, chỉ ghi lại dòng sắp gửi */
static int fake_send(void *context, const char *line) {
    (void)context;
    snprintf(sent, sizeof sent, "%s", line);
    return 0;
}

int main(void) {
    GameClient c = {NULL, fake_send, "r1"};
    assert(client_shop_buy(c, 3, 2) == 0);
    assert(!strcmp(sent, "SHOP_BUY|r1|3|2\n"));
    assert(client_invite_reply(c, 7, 1) == 0);
    assert(!strcmp(sent, "INVITE_REPLY|r1|7|1\n"));
    assert(client_team_invite(c, "u2") == 0);
    assert(!strcmp(sent, "TEAM_INVITE|r1|u2\n"));
    assert(client_team_invite(c, "a|b") == -1);
    assert(client_match_start((GameClient){NULL, fake_send, ""}) == -1);
    assert(client_match_start((GameClient){NULL, fake_send, "r|1"}) == -1);

    ResUpdate r;
    assert(client_parse_res_update("PUSH_RES_UPDATE|0|1|2|3|4", &r) && r.gold == 1 && r.wood == 4);
    assert(!client_parse_res_update("RES_UPDATE|1|2|3|4", &r));
    assert(!client_parse_res_update("MATCH_END", &r));
    InviteNew inv;
    assert(client_parse_invite_new("PUSH_INVITE_NEW|0|1|1|Rong|u1", &inv) && !strcmp(inv.from, "u1"));
    assert(!client_parse_invite_new("INVITE_NEW|1|1|Rong|u1", &inv));

    assert(client_match_start(c) == 0);
    assert(!strcmp(sent, "MATCH_START|r1\n"));
    printf("CLIENT DUNG HET\n");
    return 0;
}