#include "game.h"
#include "castle.h"
#include "roster.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { long gold, iron, stone, wood; } Res;

typedef struct {
    int playing;                        /* 1 = đội này có mặt trong trận */
    Res res;                            /* tài nguyên đang có */
    int items[ITEM_COUNT + 1];          /* items[ITEM_BALLISTA] = số Ballista đang có */
    int mined[MINE_COUNT + 1][4];       /* mined[bãi][loại] = 1 nghĩa là đã trả lời đúng */
} TeamState;

/* Một tin nhắn chờ gửi đi (push) */
typedef struct { int user; char line[LINE_CAP]; } Push;
typedef struct { Push list[MAX_USERS + 2]; int count; } PushList;

/* Bảng giá theo đề bài. Thứ tự: vàng, sắt, đá, gỗ. Ô số 0 bỏ trống */
static const Res PRICE[ITEM_COUNT + 1] = {
    [ITEM_FENCE]       = {0, 0, 50, 200},
    [ITEM_WOOD_WALL]   = {0, 100, 100, 1000},
    [ITEM_STONE_WALL]  = {0, 200, 1000, 200},
    [ITEM_LEGEND_WALL] = {0, 1000, 2000, 1000},
    [ITEM_BALLISTA]    = {0, 200, 0, 1500},
    [ITEM_CATAPULT]    = {0, 300, 1500, 400},
    [ITEM_CANNON]      = {0, 1800, 2500, 500},
};

static enum { WAITING, RUNNING, ENDED } state = WAITING;
static time_t start_time;               /* giây bắt đầu trận */
static int ticks_paid;                  /* đã phát tài nguyên mấy lần */
static TeamState teams[MAX_TEAMS + 1];  /* teams[2] = đội số 2 */
static CastleState castles[CASTLE_COUNT + 1];
static time_t answer_unlock_at[MAX_USERS + 1]; /* hết thời gian chờ phạt trả lời sai của từng user */
static uint32_t castle_revision;
static PushFn push_fn;

int g_tick_seconds = TICK_SECONDS;
int g_match_seconds = MATCH_SECONDS;
int g_answer_cooldown_seconds = ANSWER_COOLDOWN_SECONDS;

static long answer_cooldown_left(int user, time_t now) {
    if (user < 1 || user > MAX_USERS || g_answer_cooldown_seconds <= 0) return 0;
    return answer_unlock_at[user] > now ? (long)(answer_unlock_at[user] - now) : 0;
}

static void start_answer_cooldown(int user, time_t now) {
    if (user >= 1 && user <= MAX_USERS && g_answer_cooldown_seconds > 0)
        answer_unlock_at[user] = now + g_answer_cooldown_seconds;
}

void game_init(PushFn push) { push_fn = push; }

/* Lấy một ô trống trong danh sách tin chờ gửi */
static Push *new_push(PushList *out, int user) {
    if (out->count == MAX_USERS + 2) return NULL;
    Push *p = &out->list[out->count++];
    p->user = user;
    return p;
}

/* Thêm cùng một tin cho mọi thành viên của một đội */
static void push_to_team(PushList *out, int team, const char *line) {
    int users[TEAM_SIZE_MAX];
    int count = roster_team_members(team, users, TEAM_SIZE_MAX);
    for (int i = 0; i < count; i++) {
        Push *p = new_push(out, users[i]);
        if (p) snprintf(p->line, LINE_CAP, "%s", line);
    }
}

/* Chốt trận: từ giờ không ai khai thác, mua hay đánh được nữa. Báo cho tất cả */
static void end_match(PushList *out) {
    state = ENDED;
    Push *p = new_push(out, 0);
    if (p) snprintf(p->line, LINE_CAP, "MATCH_END\n");
}

/* Đội của người này, nếu đội đang chơi. Không thì NULL */
static TeamState *my_team(int user) {
    int id = roster_team_of(user);
    return (id > 0 && id <= MAX_TEAMS && teams[id].playing) ? &teams[id] : NULL;
}

static const char *cmd_match_start(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)reply;
    if (*args) return "BAD_ARGS";
    if (!roster_is_leader(user)) return "FORBIDDEN";
    if (state == RUNNING) return "MATCH_RUNNING";

    int count = 0;
    for (int t = 1; t <= MAX_TEAMS; t++)
        if (roster_team_exists(t)) count++;
    if (count < MIN_TEAMS) return "NOT_ENOUGH_TEAMS";

    /* Khởi tạo bản đồ: mọi đội về 0, chưa mở bãi nào, 3 lâu đài chưa có chủ */
    memset(teams, 0, sizeof teams);
    memset(answer_unlock_at, 0, sizeof answer_unlock_at);
    for (int t = 1; t <= MAX_TEAMS; t++) teams[t].playing = roster_team_exists(t);
    memset(castles, 0, sizeof castles);
    for (int c = 1; c <= CASTLE_COUNT; ++c) {
        castles[c].question = (unsigned)(c - 1);
        castles[c].revision = ++castle_revision;
    }
    start_time = now;
    ticks_paid = 0;
    state = RUNNING;

    Push *p = new_push(out, 0);                         /* 0 = gửi cho tất cả */
    if (p) snprintf(p->line, LINE_CAP, "MATCH_STARTED|%d\n", g_match_seconds);
    return NULL;
}

static const char *cmd_map_info(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)out;
    if (*args) return "BAD_ARGS";
    if (state != RUNNING) return "MATCH_NOT_RUNNING";
    TeamState *t = my_team(user);
    if (!t) return "FORBIDDEN";

    int played = (int)(now - start_time);
    int len = snprintf(reply, LINE_CAP, "OK|%d|%d", g_match_seconds - played,
                       g_tick_seconds - played % g_tick_seconds);
    for (int m = 1; m <= MINE_COUNT; m++)
        len += snprintf(reply + len, LINE_CAP - len, "|%d%d%d",
                        t->mined[m][WOOD], t->mined[m][STONE], t->mined[m][IRON]);
    for (int c = 1; c <= CASTLE_COUNT; c++)
        len += snprintf(reply + len, LINE_CAP - len, "|%d", castles[c].owner_team);
    snprintf(reply + len, LINE_CAP - len, "\n");
    return NULL;
}

typedef struct { const char *prompt, *option[4]; int answer; } Question;

/* 6 bãi x 3 câu (gỗ, đá, sắt) = 18 câu. Không được dùng dấu | trong câu hỏi! */
static const Question QUESTIONS[MINE_COUNT + 1][4] = {
    [1] = {[WOOD]  = {"2 + 3 x 4 bằng mấy?", {"20", "14", "24", "9"}, 2},
           [STONE] = {"Thủ đô của Việt Nam là?", {"Huế", "Đà Nẵng", "Hà Nội", "Cần Thơ"}, 3},
           [IRON]  = {"1 byte có bao nhiêu bit?", {"8", "4", "16", "10"}, 1}},
    [2] = {[WOOD]  = {"Con vật nào biết bay?", {"Chó", "Cá chép", "Mèo", "Chim sẻ"}, 4},
           [STONE] = {"Nước sôi ở bao nhiêu độ C?", {"50", "100", "80", "120"}, 2},
           [IRON]  = {"Cổng mặc định của HTTP là?", {"21", "22", "80", "443"}, 3}},
    [3] = {[WOOD]  = {"Một tuần có mấy ngày?", {"7", "5", "6", "8"}, 1},
           [STONE] = {"15 x 4 bằng mấy?", {"45", "50", "55", "60"}, 4},
           [IRON]  = {"Địa chỉ IPv4 dài bao nhiêu bit?", {"16", "32", "64", "128"}, 2}},
    [4] = {[WOOD]  = {"Hình tam giác có mấy cạnh?", {"4", "5", "3", "6"}, 3},
           [STONE] = {"Hành tinh gần Mặt Trời nhất?", {"Sao Thủy", "Sao Kim", "Trái Đất", "Sao Hỏa"}, 1},
           [IRON]  = {"Cổng mặc định của HTTPS là?", {"80", "25", "53", "443"}, 4}},
    [5] = {[WOOD]  = {"Số nào là số chẵn?", {"3", "8", "5", "9"}, 2},
           [STONE] = {"Căn bậc hai của 81 là?", {"7", "8", "9", "18"}, 3},
           [IRON]  = {"Giao thức nào bắt tay 3 bước?", {"TCP", "UDP", "IP", "ICMP"}, 1}},
    [6] = {[WOOD]  = {"Một năm có mấy tháng?", {"10", "11", "13", "12"}, 4},
           [STONE] = {"Ký hiệu hóa học của sắt?", {"Ag", "Fe", "Au", "Cu"}, 2},
           [IRON]  = {"Địa chỉ nào trỏ về chính máy mình?", {"8.8.8.8", "1.1.1.1", "127.0.0.1", "10.0.0.1"}, 3}},
};

static const char *cmd_mine_question(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)out; (void)now;
    int mine, type;
    char extra;
    if (sscanf(args, "%2d|%2d%c", &mine, &type, &extra) != 2) return "BAD_ARGS";
    if (mine < 1 || mine > MINE_COUNT || type < WOOD || type > IRON) return "BAD_ARGS";
    if (state != RUNNING) return "MATCH_NOT_RUNNING";
    if (!my_team(user)) return "FORBIDDEN";

    const Question *q = &QUESTIONS[mine][type];        /* KHÔNG gửi q->answer cho client */
    snprintf(reply, LINE_CAP, "OK|%s|%s|%s|%s|%s\n", q->prompt,
             q->option[0], q->option[1], q->option[2], q->option[3]);
    return NULL;
}

static const char *cmd_mine_answer(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)out;
    int mine, type, option;
    char extra;
    if (sscanf(args, "%2d|%2d|%2d%c", &mine, &type, &option, &extra) != 3) return "BAD_ARGS";
    if (mine < 1 || mine > MINE_COUNT || type < WOOD || type > IRON) return "BAD_ARGS";
    if (option < 1 || option > 4) return "BAD_ARGS";
    if (state != RUNNING) return "MATCH_NOT_RUNNING";
    TeamState *t = my_team(user);
    if (!t) return "FORBIDDEN";
    if (t->mined[mine][type]) return "ALREADY_MINED";
    long wait = answer_cooldown_left(user, now);
    if (wait > 0) {
        snprintf(reply, LINE_CAP, "ERR|ANSWER_COOLDOWN|%ld\n", wait);
        return NULL;
    }
    if (QUESTIONS[mine][type].answer != option) {
        start_answer_cooldown(user, now);
        return "WRONG_ANSWER";
    }

    t->mined[mine][type] = 1;                           /* từ giờ đội được nhận tài nguyên */
    return NULL;
}

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;   /* chìa khóa phòng kho */

/* Viết dòng RES_UPDATE|vàng|sắt|đá|gỗ của một đội */
static void res_update_line(int team, char line[LINE_CAP]) {
    const Res *r = &teams[team].res;
    snprintf(line, LINE_CAP, "RES_UPDATE|%ld|%ld|%ld|%ld\n", r->gold, r->iron, r->stone, r->wood);
}

static void send_pushes(const PushList *out) {
    if (!push_fn) return;
    for (int i = 0; i < out->count; i++) push_fn(out->list[i].user, out->list[i].line);
}

void game_tick(time_t now) {
    PushList out = {0};
    char line[LINE_CAP];

    pthread_mutex_lock(&lock);
    if (state == RUNNING) {
        int played = (int)(now - start_time);
        int ended = played >= g_match_seconds;
        if (ended) played = g_match_seconds;
        int due = played / g_tick_seconds;              /* đáng lẽ đã phát mấy lần */
        int paid_now = ticks_paid < due;

        while (ticks_paid < due) {                      /* lỡ trễ thì phát bù cho đủ */
            ticks_paid++;
            for (int t = 1; t <= MAX_TEAMS; t++) {
                if (!teams[t].playing) continue;
                for (int m = 1; m <= MINE_COUNT; m++) {
                    if (teams[t].mined[m][WOOD])  teams[t].res.wood  += 30;
                    if (teams[t].mined[m][STONE]) teams[t].res.stone += 15;
                    if (teams[t].mined[m][IRON])  teams[t].res.iron  += 5;
                }
                for (int c = 1; c <= CASTLE_COUNT; c++)
                    if (castles[c].owner_team == t) teams[t].res.gold += 5;
            }
        }
        if (paid_now) {
            for (int t = 1; t <= MAX_TEAMS; t++) {
                if (!teams[t].playing) continue;
                res_update_line(t, line);
                push_to_team(&out, t, line);
            }
        }
        if (ended) end_match(&out);
    }
    pthread_mutex_unlock(&lock);

    send_pushes(&out);                                  /* trả chìa xong mới gửi */
}

void game_set_castle_owner(int castle, int team) {
    pthread_mutex_lock(&lock);
    if (castle >= 1 && castle <= CASTLE_COUNT) {
        castles[castle].owner_team = team;
        castles[castle].revision = ++castle_revision;
    }
    pthread_mutex_unlock(&lock);
}

static const char *cmd_shop_buy(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)reply; (void)now;
    int item, qty;
    char extra;
    if (sscanf(args, "%2d|%4d%c", &item, &qty, &extra) != 2) return "BAD_ARGS";
    if (item < ITEM_FENCE || item > ITEM_CANNON || qty < 1 || qty > 100) return "BAD_ARGS";
    if (state != RUNNING) return "MATCH_NOT_RUNNING";
    TeamState *t = my_team(user);
    if (!t) return "FORBIDDEN";

    const Res *p = &PRICE[item];
    /* KIỂM TRA đủ cả 3 loại trước... */
    if (t->res.iron < p->iron * qty || t->res.stone < p->stone * qty || t->res.wood < p->wood * qty)
        return "NOT_ENOUGH";
    /* ...rồi mới TRỪ. Không bao giờ trừ nửa chừng. */
    t->res.iron  -= p->iron * qty;
    t->res.stone -= p->stone * qty;
    t->res.wood  -= p->wood * qty;
    t->items[item] += qty;

    char line[LINE_CAP];
    res_update_line(roster_team_of(user), line);
    push_to_team(out, roster_team_of(user), line);      /* cả đội thấy số mới */
    return NULL;
}

static const char *cmd_inventory(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)out; (void)now;
    if (*args) return "BAD_ARGS";
    if (state == WAITING) return "MATCH_NOT_RUNNING";
    TeamState *t = my_team(user);
    if (!t) return "FORBIDDEN";
    int *n = t->items;
    snprintf(reply, LINE_CAP, "OK|%d|%d|%d|%d|%d|%d|%d\n", n[1], n[2], n[3], n[4], n[5], n[6], n[7]);
    return NULL;
}

/* So sánh 2 đội theo đề: vàng -> sắt -> đá -> gỗ. Số âm = đội a xếp trên */
static int compare_teams(const void *a, const void *b) {
    int first = *(const int *)a, second = *(const int *)b;
    const Res *x = &teams[first].res;
    const Res *y = &teams[second].res;
    if (x->gold  != y->gold)  return x->gold  > y->gold  ? -1 : 1;
    if (x->iron  != y->iron)  return x->iron  > y->iron  ? -1 : 1;
    if (x->stone != y->stone) return x->stone > y->stone ? -1 : 1;
    if (x->wood  != y->wood)  return x->wood  > y->wood  ? -1 : 1;
    return first - second;
}

/* OK|đội|vàng|sắt|đá|gỗ|đội|vàng|... đội đứng đầu ghi trước */
static void write_ranking(char *reply) {
    int ids[MAX_TEAMS], n = 0;
    for (int t = 1; t <= MAX_TEAMS; t++)
        if (teams[t].playing) ids[n++] = t;
    qsort(ids, n, sizeof ids[0], compare_teams);

    int len = snprintf(reply, LINE_CAP, "OK");
    for (int i = 0; i < n; i++) {
        const Res *r = &teams[ids[i]].res;
        len += snprintf(reply + len, LINE_CAP - len, "|%d|%ld|%ld|%ld|%ld",
                        ids[i], r->gold, r->iron, r->stone, r->wood);
    }
    snprintf(reply + len, LINE_CAP - len, "\n");
}

static const char *cmd_res_list(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)out; (void)now;
    if (*args) return "BAD_ARGS";
    if (state == WAITING) return "MATCH_NOT_RUNNING";
    if (!my_team(user)) return "FORBIDDEN";
    write_ranking(reply);
    return NULL;
}

static const char *cmd_match_result(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)out; (void)now;
    if (*args) return "BAD_ARGS";
    if (state != ENDED) return "MATCH_NOT_ENDED";
    if (!roster_team_of(user)) return "FORBIDDEN";
    write_ranking(reply);
    return NULL;
}

enum { MAX_INVITES = 100, PENDING = 0, ACCEPTED = 1, DECLINED = 2 };
typedef struct { int team, from, to, status; } Invite;
static Invite invites[MAX_INVITES + 1];                 /* invites[1] = lời mời số 1 */
static int invite_count;

static const char *cmd_team_invite(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)now;
    if (!roster_is_leader(user)) return "FORBIDDEN";
    if (strchr(args, '|')) return "BAD_ARGS";
    int to = roster_find_user(args);
    if (!to) return "USER_NOT_FOUND";
    if (roster_team_of(to)) return "ALREADY_IN_TEAM";
    int team = roster_team_of(user);
    if (roster_member_count(team) >= TEAM_SIZE_MAX) return "TEAM_FULL";
    for (int i = 1; i <= invite_count; i++)
        if (invites[i].team == team && invites[i].to == to && invites[i].status == PENDING)
            return "ALREADY_INVITED";
    if (invite_count == MAX_INVITES) return "TOO_MANY_INVITES";

    int id = ++invite_count;
    invites[id] = (Invite){team, user, to, PENDING};
    snprintf(reply, LINE_CAP, "OK|%d\n", id);

    Push *p = new_push(out, to);                        /* báo cho người được mời */
    if (p) snprintf(p->line, LINE_CAP, "INVITE_NEW|%d|%d|%s|%s\n",
                    id, team, roster_team_name(team), roster_user_name(user));
    return NULL;
}

static const char *cmd_invite_reply(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)reply; (void)now;
    int id, accept;
    char extra;
    if (sscanf(args, "%4d|%1d%c", &id, &accept, &extra) != 2 || accept < 0 || accept > 1)
        return "BAD_ARGS";
    if (id < 1 || id > invite_count) return "INVITE_NOT_FOUND";
    Invite *inv = &invites[id];
    if (inv->to != user) return "FORBIDDEN";            /* không ai trả lời hộ được */
    if (inv->status != PENDING) return "INVITE_NOT_FOUND";

    if (accept) {                                       /* kiểm tra LẠI ngay lúc này */
        if (roster_team_of(user)) return "ALREADY_IN_TEAM";
        if (roster_member_count(inv->team) >= TEAM_SIZE_MAX) return "TEAM_FULL";
        if (!roster_add_member(inv->team, user)) return "STORAGE";
    }
    inv->status = accept ? ACCEPTED : DECLINED;

    Push *p = new_push(out, inv->from);                 /* báo cho đội trưởng */
    if (p) snprintf(p->line, LINE_CAP, "INVITE_RESULT|%d|%s|%d\n", id, roster_user_name(user), accept);
    return NULL;
}

static const char *cmd_invite_list(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)out; (void)now;
    if (*args) return "BAD_ARGS";
    int len = snprintf(reply, LINE_CAP, "OK");
    for (int i = 1; i <= invite_count; i++) {
        const Invite *inv = &invites[i];
        if (inv->to != user || inv->status != PENDING) continue;
        if (len > LINE_CAP - 100) break;                /* hết chỗ trong dòng */
        len += snprintf(reply + len, LINE_CAP - len, "|%d|%d|%s|%s", i, inv->team,
                        roster_team_name(inv->team), roster_user_name(inv->from));
    }
    snprintf(reply + len, LINE_CAP - len, "\n");
    return NULL;
}

/* ===== Lệnh demo (chỉ có trên nhánh demo) ===== */

/* Kết thúc trận ngay. Ai đã đăng nhập cũng gọi được, kể cả đang ở lobby (không cần có đội) */
static const char *cmd_demo_end_match(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)reply; (void)now;
    if (*args) return "BAD_ARGS";
    if (user <= 0) return "FORBIDDEN";
    if (state != RUNNING) return "MATCH_NOT_RUNNING";
    end_match(out);
    return NULL;
}

/* Rút trận đang chạy xuống còn DEMO_SHORT_SECONDS giây. Không đổi độ dài trận (vẫn 4 tiếng):
   chỉ lùi mốc bắt đầu cho phần còn lại bằng 2 phút. Ai đã đăng nhập cũng gọi được (cả ở lobby) */
enum { DEMO_SHORT_SECONDS = 2 * 60 };

static const char *cmd_demo_shorten(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)reply;
    if (*args) return "BAD_ARGS";
    if (user <= 0) return "FORBIDDEN";
    if (state != RUNNING) return "MATCH_NOT_RUNNING";
    if (g_match_seconds - (now - start_time) <= DEMO_SHORT_SECONDS) return "ALREADY_SHORT";

    start_time = now + DEMO_SHORT_SECONDS - g_match_seconds;
    ticks_paid = (int)(now - start_time) / g_tick_seconds;  /* khoảng bị bỏ qua: KHÔNG phát bù */

    Push *p = new_push(out, 0);                          /* mọi người tải lại đồng hồ */
    if (p) snprintf(p->line, LINE_CAP, "MATCH_TIME|%d\n", DEMO_SHORT_SECONDS);
    return NULL;
}

/* Gói cộng mặc định, đủ mua cùng lúc Cannon (sắt 1800, đá 2500, gỗ 500) và Legend Wall
   (sắt 1000, đá 2000, gỗ 1000). Không cộng vàng: mua đồ không cần vàng, còn vàng là tiêu chí
   xếp hạng đầu tiên. Thứ tự: vàng, sắt, đá, gỗ */
static const Res DEMO_PACK = {0, 3000, 5000, 3000};
enum { DEMO_RES_MAX = 100000 };

/* DEMO_ADD_RES            -> cộng DEMO_PACK
   DEMO_ADD_RES|v|s|đ|g    -> cộng đúng số này (mỗi số 0..100000)
   Trả OK|vàng|sắt|đá|gỗ là số vừa cộng. Chỉ dùng được khi đội mình đang chơi */
static const char *cmd_demo_add_res(int user, const char *args, char *reply, PushList *out, time_t now) {
    (void)now;
    Res add = DEMO_PACK;
    if (*args) {
        long gold, iron, stone, wood;
        char extra;
        if (sscanf(args, "%7ld|%7ld|%7ld|%7ld%c", &gold, &iron, &stone, &wood, &extra) != 4)
            return "BAD_ARGS";
        if (gold < 0 || iron < 0 || stone < 0 || wood < 0) return "BAD_ARGS";
        if (gold > DEMO_RES_MAX || iron > DEMO_RES_MAX || stone > DEMO_RES_MAX || wood > DEMO_RES_MAX)
            return "BAD_ARGS";
        add = (Res){gold, iron, stone, wood};
    }
    if (state != RUNNING) return "MATCH_NOT_RUNNING";
    TeamState *t = my_team(user);
    if (!t) return "FORBIDDEN";

    t->res.gold  += add.gold;
    t->res.iron  += add.iron;
    t->res.stone += add.stone;
    t->res.wood  += add.wood;

    char line[LINE_CAP];
    int team = roster_team_of(user);
    res_update_line(team, line);
    push_to_team(out, team, line);                      /* cả đội thấy số mới */
    snprintf(reply, LINE_CAP, "OK|%ld|%ld|%ld|%ld\n", add.gold, add.iron, add.stone, add.wood);
    return NULL;
}

typedef const char *(*CommandFn)(int user, const char *args, char *reply, PushList *out, time_t now);

static const struct { const char *name; CommandFn fn; } COMMANDS[] = {
    {"TEAM_INVITE", cmd_team_invite},   {"INVITE_REPLY", cmd_invite_reply},
    {"INVITE_LIST", cmd_invite_list},   {"MATCH_START", cmd_match_start},
    {"MAP_INFO", cmd_map_info},         {"MINE_QUESTION", cmd_mine_question},
    {"MINE_ANSWER", cmd_mine_answer},   {"SHOP_BUY", cmd_shop_buy},
    {"INVENTORY", cmd_inventory},       {"RES_LIST", cmd_res_list},
    {"MATCH_RESULT", cmd_match_result},
    {"DEMO_END_MATCH", cmd_demo_end_match}, {"DEMO_ADD_RES", cmd_demo_add_res},
    {"DEMO_SHORTEN", cmd_demo_shorten},
};

/* C and D share the game mutex, inventory, and castle owner. */
typedef struct {
    PushList pushes;
    CastleItem taken;
    int team;
} CastleGameRequest;

static int castle_begin(void *context, CastleActor actor) {
    (void)context;
    return actor.team_id > 0;
}

static int castle_load(void *context, int match, int id, CastleState *out) {
    (void)context; (void)match;
    if (id < 1 || id > CASTLE_COUNT) return 0;
    *out = castles[id];
    return 1;
}

static int castle_save(void *context, int match, int id, const CastleState *value) {
    (void)match;
    CastleGameRequest *request = context;
    if (castles[id].owner_team != value->owner_team) {
        Push *p = new_push(&request->pushes, 0);
        if (p) snprintf(p->line, LINE_CAP, "CASTLE_CAPTURED|%d|%d\n", id, value->owner_team);
    }
    castles[id] = *value;
    if (value->revision > castle_revision) castle_revision = value->revision;
    return 1;
}

static int castle_take(void *context, int match, int team, CastleItem item) {
    (void)match;
    CastleGameRequest *request = context;
    if (teams[team].items[item] <= 0) return 0;
    request->taken = item;
    return 1;
}

static int castle_end(void *context, int commit) {
    CastleGameRequest *request = context;
    if (commit && request->taken) {
        --teams[request->team].items[request->taken];
        push_to_team(&request->pushes, request->team, "INVENTORY_UPDATE\n");
    }
    return 1;
}

static void castle_push(void *context, int defender, const char *line) {
    CastleGameRequest *request = context;
    push_to_team(&request->pushes, defender, line);
}

static int game_handle_castle(int user, const char *line, char reply[LINE_CAP], time_t now) {
    if (strncmp(line, "CASTLE_", 7) != 0) return 0;
    int is_capture = strncmp(line, "CASTLE_CAPTURE|", 15) == 0;
    CastleGameRequest request = {0};
    const CastleStore store = { &request, castle_begin, castle_load, castle_save,
                               castle_take, castle_end, castle_push, NULL };
    pthread_mutex_lock(&lock);
    int active = state == RUNNING && now - start_time < g_match_seconds;
    if (active && my_team(user)) request.team = roster_team_of(user);
    if (is_capture && request.team > 0) {
        long wait = answer_cooldown_left(user, now);
        if (wait > 0) {
            snprintf(reply, LINE_CAP, "ERR|ANSWER_COOLDOWN|%ld\n", wait);
            pthread_mutex_unlock(&lock);
            return 1;
        }
    }
    int handled = castle_handle(&store, (CastleActor){request.team, 1}, line, reply);
    if (handled && !active && !strcmp(reply, "ERR|FORBIDDEN\n"))
        snprintf(reply, LINE_CAP, "ERR|MATCH_NOT_RUNNING\n");
    if (handled && is_capture && !strcmp(reply, "ERR|WRONG_ANSWER\n"))
        start_answer_cooldown(user, now);
    pthread_mutex_unlock(&lock);
    send_pushes(&request.pushes);
    return handled;
}

int game_handle(int user, const char *line, char reply[LINE_CAP], time_t now) {
    size_t name_len = strcspn(line, "|");               /* tên lệnh dài bao nhiêu chữ */
    const char *args = line[name_len] == '|' ? line + name_len + 1 : "";

    for (size_t i = 0; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
        if (strlen(COMMANDS[i].name) != name_len) continue;
        if (strncmp(line, COMMANDS[i].name, name_len) != 0) continue;

        PushList out = {0};
        snprintf(reply, LINE_CAP, "OK\n");
        pthread_mutex_lock(&lock);                      /* cầm chìa */
        const char *error = COMMANDS[i].fn(user, args, reply, &out, now);
        pthread_mutex_unlock(&lock);                    /* trả chìa */

        if (error) {
            snprintf(reply, LINE_CAP, "ERR|%s\n", error);
            out.count = 0;                              /* lỗi thì không báo gì cho ai */
        }
        send_pushes(&out);
        return 1;
    }
    return game_handle_castle(user, line, reply, now);
}
