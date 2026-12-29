#include "../server/game.h"
#include "../server/roster.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* ===== Bản giả phần của B, CHỈ dùng trong file test này =====
   game.c cần hỏi "ai là ai, ai ở đội nào" qua các hàm trong roster.h.
   Test tự làm các hàm đó bằng mảng trong RAM, nên chạy được khi B chưa xong.
   Server thật không dùng đoạn này: nó dùng hàm thật của B. */

static char user_name[MAX_USERS + 1][NAME_CAP];   /* "" = chưa có người */
static int user_team[MAX_USERS + 1];              /* 0 = chưa có đội */
static int team_leader[MAX_TEAMS + 1];            /* 0 = đội chưa tồn tại */
static char team_name[MAX_TEAMS + 1][NAME_CAP];

static int valid_user(int user) { return user >= 1 && user <= MAX_USERS && user_name[user][0]; }

int roster_find_user(const char *name) {
    for (int u = 1; u <= MAX_USERS; u++)
        if (user_name[u][0] && strcmp(user_name[u], name) == 0) return u;
    return 0;
}

const char *roster_user_name(int user) { return valid_user(user) ? user_name[user] : ""; }
int roster_team_of(int user) { return valid_user(user) ? user_team[user] : 0; }
int roster_team_members(int team, int *users, int capacity) {
    int count = 0;
    for (int user = 1; user <= MAX_USERS && count < capacity; ++user)
        if (roster_team_of(user) == team) users[count++] = user;
    return count;
}
int roster_team_exists(int team) { return team >= 1 && team <= MAX_TEAMS && team_leader[team]; }
const char *roster_team_name(int team) { return roster_team_exists(team) ? team_name[team] : ""; }

int roster_is_leader(int user) {
    int team = roster_team_of(user);
    return team && team_leader[team] == user;
}

int roster_member_count(int team) {
    int count = 0;
    for (int u = 1; u <= MAX_USERS; u++)
        if (team && user_team[u] == team) count++;
    return count;
}

int roster_add_member(int team, int user) {
    if (!roster_team_exists(team) || !valid_user(user) || user_team[user]) return 0;
    user_team[user] = team;
    return 1;
}

/* Hai hàm chỉ test có: thêm người và lập đội */
static void fake_add_user(int user, const char *name) {
    snprintf(user_name[user], NAME_CAP, "%s", name);
}

static int fake_create_team(int leader, const char *name) {   /* trả mã đội mới */
    for (int t = 1; t <= MAX_TEAMS; t++) {
        if (team_leader[t]) continue;
        team_leader[t] = leader;
        snprintf(team_name[t], NAME_CAP, "%s", name);
        user_team[leader] = t;
        return t;
    }
    return 0;
}

/* ===== Hết bản giả ===== */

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
        fake_add_user(u, name);
    }

    /* --- Mời vào đội --- */
    assert(fake_create_team(1, "Rong") == 1);            /* u1 lập đội 1 */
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
    assert(fake_create_team(4, "Ho") == 2);              /* u4 lập đội 2 */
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
    expect(1, "MINE_ANSWER|1|1|2", 0, "ERR|ANSWER_COOLDOWN|60\n");   /* trả lời sai bị khóa 1 phút */
    expect(1, "MINE_ANSWER|1|2|3", 15, "ERR|ANSWER_COOLDOWN|45\n");  /* không được trả lời câu khác trong 1 phút */
    expect(2, "MINE_ANSWER|1|1|2", 0, "OK\n");           /* đồng đội khác vẫn trả lời được gỗ bãi 1 */
    expect(2, "MINE_ANSWER|1|1|2", 0, "ERR|ALREADY_MINED\n"); /* cùng đội, không nhân đôi */
    expect(2, "MINE_ANSWER|1|2|3", 0, "OK\n");           /* đá bãi 1 */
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
    expect(1, "CASTLE_INFO|1", 20000, "ERR|MATCH_NOT_RUNNING\n");

    /* A new match uses C's shop stock and D's combat state under one lock. */
    expect(1, "MATCH_START", 21000, "OK\n");
    assert(game_handle(1, "CASTLE_QUESTION|1", reply, 21000));
    unsigned revision;
    char command[LINE_CAP];
    assert(sscanf(reply, "OK|%u|", &revision) == 1);
    /* Trả lời sai câu hỏi chiếm lâu đài -> đợi 1 phút mới trả lời được câu khác (cả bãi lẫn lâu đài) */
    snprintf(command, sizeof command, "CASTLE_CAPTURE|1|%u|1", revision);
    expect(1, command, 21000, "ERR|WRONG_ANSWER\n");
    expect(1, "MINE_ANSWER|1|1|2", 21020, "ERR|ANSWER_COOLDOWN|40\n");
    snprintf(command, sizeof command, "CASTLE_CAPTURE|1|%u|2", revision);
    expect(1, command, 21059, "ERR|ANSWER_COOLDOWN|1\n");
    assert(game_handle(1, command, reply, 21060) && !strncmp(reply, "OK|1|", 5));
    assert(!strcmp(last_push, "CASTLE_CAPTURED|1|1\n"));
    expect(1, "MINE_ANSWER|1|1|2", 21060, "OK\n");
    expect(1, "MINE_ANSWER|1|2|3", 21060, "OK\n");
    expect(4, "MINE_ANSWER|1|1|2", 21060, "OK\n");
    expect(4, "MINE_ANSWER|1|3|1", 21060, "OK\n");
    game_tick(22500);
    expect(1, "SHOP_BUY|1|1", 22500, "OK\n");
    expect(4, "SHOP_BUY|5|1", 22500, "OK\n");
    assert(game_handle(1, "CASTLE_EQUIP|1|1", reply, 22500));
    assert(sscanf(reply, "OK|1|%u|1|0|0|0", &revision) == 1);
    expect(1, "INVENTORY", 22500, "OK|0|0|0|0|0|0|0\n");
    expect(4, "CASTLE_QUESTION|1", 22500, "ERR|CASTLE_DEFENDED\n");
    snprintf(command, sizeof command, "CASTLE_ATTACK|1|5|1|%u", revision);
    expect(4, command, 22500, "OK|1\n");
    assert(!strcmp(last_push, "CASTLE_ATTACKED|1|2|5|1|1\n"));
    expect(4, "INVENTORY", 22500, "OK|0|0|0|0|0|0|0\n");
    assert(game_handle(4, "CASTLE_QUESTION|1", reply, 22500));
    assert(sscanf(reply, "OK|%u|", &revision) == 1);
    snprintf(command, sizeof command, "CASTLE_CAPTURE|1|%u|3", revision);
    assert(game_handle(4, command, reply, 22500) && !strncmp(reply, "OK|2|", 5));
    expect(4, "MAP_INFO", 22500, "OK|12900|30|101|000|000|000|000|000|2|0|0\n");
    game_tick(22530);
    expect(1, "RES_LIST", 22530, "OK|1|250|0|715|1330|2|5|55|0|30\n");

    printf("TAT CA DEU DUNG\n");
    return 0;
}
