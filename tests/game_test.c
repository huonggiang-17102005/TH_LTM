#include "../server/game.h"
#include "../server/roster.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static char reply[LINE_CAP];
static char last_push[LINE_CAP];
static int last_push_user = -1;

static void fake_push(int user, const char *line) {      /* ghi lại tin push cuối cùng */
    last_push_user = user;
    snprintf(last_push, sizeof last_push, "%s", line);
}

/* Gửi lệnh, so câu trả lời với câu mong đợi */
static void expect(int user, const char *command, time_t now, const char *want) {
    assert(game_handle(user, command, reply, now) == 1);
    if (strcmp(reply, want) != 0) {
        printf("SAI  u%d gui: %s\n  mong doi: %s  nhan duoc: %s", user, command, want, reply);
        fflush(stdout);
        assert(0);
    }
}

int main(void) {
    game_init(fake_push);
    for (int u = 1; u <= 5; u++) {                       /* 5 người: u1..u5 */
        char name[8];
        snprintf(name, sizeof name, "u%d", u);
        game_dev_add_user(u, name);
    }

    /* --- Mời vào đội --- */
    expect(1, "DEV_TEAM|Rong", 0, "OK|1\n");             /* u1 lập đội 1 */
    expect(2, "TEAM_INVITE|u3", 0, "ERR|FORBIDDEN\n");   /* u2 không phải đội trưởng */
    expect(1, "TEAM_INVITE|ai_do", 0, "ERR|USER_NOT_FOUND\n");
    expect(1, "TEAM_INVITE|u2", 0, "OK|1\n");
    assert(last_push_user == 2 && !strcmp(last_push, "INVITE_NEW|1|1|Rong|u1\n"));
    expect(1, "TEAM_INVITE|u2", 0, "ERR|ALREADY_INVITED\n");
    expect(1, "TEAM_INVITE|u3", 0, "OK|2\n");
    expect(1, "TEAM_INVITE|u4", 0, "OK|3\n");
    expect(2, "INVITE_LIST", 0, "OK|1|1|Rong|u1\n");
    expect(3, "INVITE_REPLY|1|1", 0, "ERR|FORBIDDEN\n"); /* u3 trả lời hộ u2 */
    expect(2, "INVITE_REPLY|1|1", 0, "OK\n");
    assert(last_push_user == 1 && !strcmp(last_push, "INVITE_RESULT|1|u2|1\n"));
    expect(3, "INVITE_REPLY|2|1", 0, "OK\n");            /* đội đủ 3 người */
    expect(4, "INVITE_REPLY|3|1", 0, "ERR|TEAM_FULL\n"); /* người thứ 4 bị từ chối */
    expect(4, "INVITE_REPLY|3|0", 0, "OK\n");            /* u4 từ chối */
    expect(2, "INVITE_REPLY|1|1", 0, "ERR|INVITE_NOT_FOUND\n");
    assert(roster_member_count(1) == 3);

    /* --- Bắt đầu trận --- */
    expect(1, "MATCH_START", 0, "ERR|NOT_ENOUGH_TEAMS\n");
    expect(4, "DEV_TEAM|Ho", 0, "OK|2\n");               /* u4 lập đội 2 */
    expect(2, "MATCH_START", 0, "ERR|FORBIDDEN\n");
    expect(1, "SHOP_BUY|1|1", 0, "ERR|MATCH_NOT_RUNNING\n");
    expect(1, "MATCH_START", 0, "OK\n");
    assert(last_push_user == 0 && !strcmp(last_push, "MATCH_STARTED|14400\n"));
    expect(4, "MATCH_START", 0, "ERR|MATCH_RUNNING\n");
    expect(5, "MAP_INFO", 0, "ERR|FORBIDDEN\n");         /* u5 không có đội */
    expect(1, "MAP_INFO", 10, "OK|14390|20|000|000|000|000|000|000|0|0|0\n");

    /* --- Khai thác --- */
    expect(1, "MINE_QUESTION|1|1", 0, "OK|2 + 3 x 4 bằng mấy?|20|14|24|9\n");
    expect(1, "MINE_QUESTION|7|1", 0, "ERR|BAD_ARGS\n");
    expect(1, "MINE_ANSWER|1|1|1", 0, "ERR|WRONG_ANSWER\n");
    expect(1, "MINE_ANSWER|1|1|2", 0, "OK\n");           /* gỗ bãi 1 */
    expect(2, "MINE_ANSWER|1|1|2", 0, "ERR|ALREADY_MINED\n"); /* cùng đội, không nhân đôi */
    expect(1, "MINE_ANSWER|1|2|3", 0, "OK\n");           /* đá bãi 1 */
    expect(1, "MAP_INFO", 10, "OK|14390|20|110|000|000|000|000|000|0|0|0\n");

    /* --- Đồng hồ --- */
    game_tick(29);
    expect(1, "RES_LIST", 29, "OK|1|0|0|0|0|2|0|0|0|0\n");
    game_tick(30);
    assert(!strcmp(last_push, "RES_UPDATE|0|0|0|0\n"));  /* tin cuối là của đội 2 */
    game_tick(30);                                        /* gọi 2 lần vẫn chỉ phát 1 lần */
    expect(1, "RES_LIST", 30, "OK|1|0|0|15|30|2|0|0|0|0\n");
    game_set_castle_owner(2, 2);                          /* đội 2 chiếm lâu đài 2 */
    game_tick(210);                                       /* trễ: phát bù đủ 7 lần */
    expect(1, "RES_LIST", 210, "OK|2|30|0|0|0|1|0|0|105|210\n");

    /* --- Mua --- */
    expect(4, "SHOP_BUY|1|1", 210, "ERR|NOT_ENOUGH\n");
    expect(1, "SHOP_BUY|1|-5", 210, "ERR|BAD_ARGS\n");
    expect(1, "SHOP_BUY|9|1", 210, "ERR|BAD_ARGS\n");
    expect(1, "SHOP_BUY|1|1abc", 210, "ERR|BAD_ARGS\n");
    expect(2, "SHOP_BUY|1|1", 210, "OK\n");               /* Fence: 200 gỗ, 50 đá */
    assert(last_push_user == 3 && !strcmp(last_push, "RES_UPDATE|0|0|55|10\n"));
    expect(3, "SHOP_BUY|1|1", 210, "ERR|NOT_ENOUGH\n");   /* hết tiền: không bị âm */
    expect(1, "INVENTORY", 210, "OK|1|0|0|0|0|0|0\n");

    /* --- Kết thúc --- */
    expect(1, "MATCH_RESULT", 210, "ERR|MATCH_NOT_ENDED\n");
    game_tick(20000);
    assert(last_push_user == 0 && !strcmp(last_push, "MATCH_END\n"));
    expect(1, "SHOP_BUY|1|1", 20000, "ERR|MATCH_NOT_RUNNING\n");
    expect(1, "MATCH_RESULT", 20000, "OK|2|2395|0|0|0|1|0|0|7150|14200\n");
    assert(game_handle(1, "CASTLE_INFO|1", reply, 0) == 0); /* lệnh của D: C không nhận */

    printf("TAT CA DEU DUNG\n");
    return 0;
}