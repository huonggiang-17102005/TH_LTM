#include "../client/client_game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static char sent[64];

/* Hàm gửi giả: không gửi qua mạng, chỉ ghi lại dòng sắp gửi */
static int fake_send(void *context, const char *line) {
    (void)context;
    snprintf(sent, sizeof sent, "%s", line);
    return 0;
}

int main(void) {
    GameClient c = {NULL, fake_send};
    client_shop_buy(c, 3, 2);
    assert(!strcmp(sent, "SHOP_BUY|3|2\n"));
    client_invite_reply(c, 7, 1);
    assert(!strcmp(sent, "INVITE_REPLY|7|1\n"));
    assert(client_team_invite(c, "a|b") == -1);
    ResUpdate r;
    assert(client_parse_res_update("RES_UPDATE|1|2|3|4", &r) && r.gold == 1 && r.wood == 4);
    assert(!client_parse_res_update("MATCH_END", &r));
    InviteNew inv;
    assert(client_parse_invite_new("INVITE_NEW|1|1|Rong|u1", &inv) && !strcmp(inv.from, "u1"));

    client_match_start(c);
    assert(!strcmp(sent, "MATCH_START\n"));
    printf("CLIENT DUNG HET\n");
    return 0;
}