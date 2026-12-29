/* Test cho các tính năng demo (make test_game_demo).
   Phần giả lập roster chép từ game_test.c. */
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
    assert(fake_create_team(1, "Rong") == 1);            /* đội 1: u1 (trưởng), u2 */
    assert(roster_add_member(1, 2));
    assert(fake_create_team(4, "Ho") == 2);              /* đội 2: u4. u5 không có đội */

    /* --- Chưa có trận --- */
    expect(5, "DEMO_END_MATCH", 0, "ERR|MATCH_NOT_RUNNING\n");
    expect(5, "DEMO_SHORTEN", 0, "ERR|MATCH_NOT_RUNNING\n");
    expect(1, "DEMO_ADD_RES", 0, "ERR|MATCH_NOT_RUNNING\n");

    /* --- Thời gian vẫn là luật thật: 4 tiếng, 30 giây phát một lần --- */
    expect(1, "MATCH_START", 0, "OK\n");
    assert(last_push_user == 0 && !strcmp(last_push, "MATCH_STARTED|14400\n"));
    expect(1, "MAP_INFO", 5, "OK|14395|25|000|000|000|000|000|000|0|0|0\n");

    /* --- Cộng tài nguyên --- */
    expect(1, "DEMO_ADD_RES|-5|0|0|0", 5, "ERR|BAD_ARGS\n");
    expect(1, "DEMO_ADD_RES|1|2|3", 5, "ERR|BAD_ARGS\n");
    expect(1, "DEMO_ADD_RES|0|0|0|100001", 5, "ERR|BAD_ARGS\n");
    expect(1, "DEMO_ADD_RES|1|2|3|4x", 5, "ERR|BAD_ARGS\n");
    expect(5, "DEMO_ADD_RES", 5, "ERR|FORBIDDEN\n");     /* không có đội: chỉ dùng trong trận */
    expect(2, "DEMO_ADD_RES", 5, "OK|0|3000|5000|3000\n");  /* thành viên thường cũng dùng được */
    assert(last_push_user == 2 && !strcmp(last_push, "RES_UPDATE|0|3000|5000|3000\n"));
    expect(1, "SHOP_BUY|7|1", 5, "OK\n");                /* đủ mua Cannon... */
    expect(1, "SHOP_BUY|4|1", 5, "OK\n");                /* ...và Legend Wall */
    expect(1, "INVENTORY", 5, "OK|0|0|0|1|0|0|1\n");
    expect(1, "DEMO_ADD_RES|7|0|0|0", 5, "OK|7|0|0|0\n");
    expect(4, "MINE_ANSWER|1|1|2", 5, "OK\n");           /* đội 2 mở bãi gỗ */
    game_tick(30);                                        /* lần phát đầu tiên sau 30 giây */
    expect(1, "RES_LIST", 30, "OK|1|7|200|500|1500|2|0|0|0|30\n");

    /* --- Rút trận còn 2 phút (u5 ở lobby, không có đội, vẫn bấm được) --- */
    expect(5, "DEMO_SHORTEN|x", 100, "ERR|BAD_ARGS\n");
    expect(5, "DEMO_SHORTEN", 100, "OK\n");
    assert(last_push_user == 0 && !strcmp(last_push, "MATCH_TIME|120\n"));
    expect(1, "MAP_INFO", 100, "OK|120|30|000|000|000|000|000|000|0|0|0\n");
    expect(1, "DEMO_SHORTEN", 100, "ERR|ALREADY_SHORT\n");
    game_tick(100);                                       /* khoảng bị bỏ qua không được phát bù */
    expect(1, "RES_LIST", 100, "OK|1|7|200|500|1500|2|0|0|0|30\n");
    game_tick(130);                                       /* vẫn phát đều 30 giây một lần */
    expect(1, "RES_LIST", 130, "OK|1|7|200|500|1500|2|0|0|0|60\n");
    game_tick(219);
    assert(strcmp(last_push, "MATCH_END\n") != 0);
    game_tick(220);                                       /* đúng 2 phút sau: hết trận */
    assert(last_push_user == 0 && !strcmp(last_push, "MATCH_END\n"));
    expect(1, "MATCH_RESULT", 220, "OK|1|7|200|500|1500|2|0|0|0|150\n"); /* 4 lượt trong 2 phút */

    /* --- Trận mới vẫn dài 4 tiếng; kết thúc ngay từ lobby --- */
    expect(1, "MATCH_START", 300, "OK\n");
    assert(!strcmp(last_push, "MATCH_STARTED|14400\n"));
    expect(5, "DEMO_END_MATCH|x", 320, "ERR|BAD_ARGS\n");
    expect(5, "DEMO_END_MATCH", 320, "OK\n");
    assert(last_push_user == 0 && !strcmp(last_push, "MATCH_END\n"));
    expect(1, "DEMO_END_MATCH", 320, "ERR|MATCH_NOT_RUNNING\n");
    expect(1, "DEMO_SHORTEN", 320, "ERR|MATCH_NOT_RUNNING\n");
    expect(1, "DEMO_ADD_RES", 320, "ERR|MATCH_NOT_RUNNING\n");
    expect(1, "SHOP_BUY|1|1", 320, "ERR|MATCH_NOT_RUNNING\n");
    last_push[0] = 0;
    game_tick(1000);                                      /* trận đã chốt: đồng hồ không phát nữa */
    assert(last_push[0] == 0);

    printf("TAT CA DEU DUNG (DEMO)\n");
    return 0;
}
