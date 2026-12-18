#include "game.h"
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
static int castle_owner[CASTLE_COUNT + 1];
static PushFn push_fn;

int g_tick_seconds = TICK_SECONDS;
int g_match_seconds = MATCH_SECONDS;

void game_init(PushFn push) { push_fn = push; }