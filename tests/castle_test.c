#include "../server/castle.h"
#include "../client/client_castle.h"

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    CastleState castle;
    unsigned inventory[4][CASTLE_CANNON + 1];
} Fixture;

static Fixture data = {.castle.owner_team = 1};
static Fixture before;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static int fail_write;
static int begin_mode;
static int question_mode;
static int pushes;
static char pushed[CASTLE_LINE_CAP];
static char reply[CASTLE_LINE_CAP];

static int begin(void *context, CastleActor actor)
{
    (void)context;
    if (begin_mode < 0) return -1;
    if (actor.match_id != 1 || actor.team_id > 3) return 0;
    assert(pthread_mutex_lock(&mutex) == 0);
    before = data;
    return 1;
}

static int load(void *context, int match, int id, CastleState *castle)
{
    (void)context;
    assert(match == 1);
    if (id != 1) return 0;
    *castle = data.castle;
    return 1;
}

static int save(void *context, int match, int id, const CastleState *castle)
{
    (void)context;
    assert(match == 1 && id == 1);
    if (fail_write) return -1;
    data.castle = *castle;
    return 1;
}

static int take(void *context, int match, int team, CastleItem item)
{
    (void)context;
    assert(match == 1);
    if (!data.inventory[team][item]) return 0;
    --data.inventory[team][item];
    return 1;
}

static int end(void *context, int commit)
{
    (void)context;
    if (!commit) data = before;
    assert(pthread_mutex_unlock(&mutex) == 0);
    return 1;
}

static void push(void *context, int team, const char *line)
{
    (void)context;
    /* Releasing the transaction before delivery avoids holding it during socket I/O. */
    assert(pthread_mutex_trylock(&mutex) == 0);
    assert(team == 1);
    ++pushes;
    strcpy(pushed, line);
    assert(pthread_mutex_unlock(&mutex) == 0);
}

static int custom_question(void *context, unsigned current_id, CastleQuestion *out)
{
    (void)context;
    if (question_mode == 0) return 0;
    if (question_mode < 0) return -1;
    snprintf(out->prompt, sizeof out->prompt, "Custom Q%u?", current_id);
    snprintf(out->options[0], sizeof out->options[0], "A");
    snprintf(out->options[1], sizeof out->options[1], "B");
    snprintf(out->options[2], sizeof out->options[2], "C");
    snprintf(out->options[3], sizeof out->options[3], "D");
    out->answer = 4;
    out->next_id = current_id + 1;
    return 1;
}

static const CastleStore store = {NULL, begin, load, save, take, end, push, NULL};
static const CastleStore store_with_q = {NULL, begin, load, save, take, end, push, custom_question};

static void expect(int team, const char *command, const char *expected)
{
    assert(castle_handle(&store, (CastleActor){team, 1}, command, reply));
    assert(strcmp(reply, expected) == 0);
}

static int send_test_line(void *context, const char *line)
{
    int team = *(int *)context;
    char input[CASTLE_LINE_CAP];
    size_t length = strlen(line);
    assert(length < sizeof input && line[length - 1] == '\n');
    const char *request_id = strchr(line, '|');
    assert(request_id && !strncmp(request_id, "|test|", 6));
    snprintf(input, sizeof input, "%.*s%.*s", (int)(request_id - line), line,
             (int)(line + length - 1 - (request_id + 5)), request_id + 5);
    return castle_handle(&store, (CastleActor){team, 1}, input, reply);
}

typedef struct {
    int team;
    char reply[CASTLE_LINE_CAP];
} CaptureAttempt;

static void *capture(void *context)
{
    CaptureAttempt *attempt = context;
    assert(castle_handle(&store, (CastleActor){attempt->team, 1},
                         CASTLE_CAPTURE "|1|8|2", attempt->reply));
    return NULL;
}

int main(void)
{
    data.inventory[1][CASTLE_FENCE] = 1;
    data.inventory[1][CASTLE_WOOD_WALL] = 1;
    data.inventory[1][CASTLE_STONE_WALL] = 1;
    data.inventory[1][CASTLE_LEGEND_WALL] = 1;
    data.inventory[2][CASTLE_BALLISTA] = 3;
    data.inventory[2][CASTLE_CATAPULT] = 1;
    data.inventory[2][CASTLE_CANNON] = 1;

    assert(!castle_handle(&store, (CastleActor){1, 1}, "LOGIN|test", reply));
    expect(0, CASTLE_INFO "|1", "ERR|FORBIDDEN\n");
    expect(1, CASTLE_INFO "|2", "ERR|CASTLE_NOT_FOUND\n");
    expect(1, CASTLE_INFO "|4294967296", "ERR|BAD_ARGS\n");
    expect(1, CASTLE_INFO "|1|2", "ERR|BAD_ARGS\n");
    expect(2, CASTLE_EQUIP "|1|1", "ERR|FORBIDDEN\n");

    int owner = 1;
    CastleClient owner_client = {&owner, send_test_line, "test"};
    assert(client_castle_equip(owner_client, 1, CASTLE_FENCE));
    assert(!strcmp(reply, "OK|1|1|1|0|0|0\n"));
    expect(1, CASTLE_EQUIP "|1|1", "ERR|ITEM_UNAVAILABLE\n");
    expect(1, CASTLE_EQUIP "|1|2", "OK|1|2|1|1|0|0\n");
    expect(1, CASTLE_EQUIP "|1|3", "OK|1|3|1|1|1|0\n");
    expect(1, CASTLE_EQUIP "|1|4", "OK|1|4|1|1|1|1\n");
    expect(2, CASTLE_QUESTION "|1", "ERR|CASTLE_DEFENDED\n");
    expect(2, CASTLE_CAPTURE "|1|4|2", "ERR|CASTLE_DEFENDED\n");

    fail_write = 1;
    expect(2, CASTLE_ATTACK "|1|5|2|4", "ERR|STORAGE\n");
    assert(data.inventory[2][CASTLE_BALLISTA] == 3 && data.castle.walls[1] == 1 && pushes == 0);
    fail_write = 0;
    expect(2, CASTLE_ATTACK "|1|5|3|4", "OK|0\n");
    assert(data.inventory[2][CASTLE_BALLISTA] == 2 && data.castle.walls[2] == 1);

    int attacker = 2;
    CastleClient attacker_client = {&attacker, send_test_line, "test"};
    assert(client_castle_attack(attacker_client, 1, CASTLE_BALLISTA, CASTLE_WOOD_WALL, 4));
    assert(!strcmp(reply, "OK|1\n"));
    pushed[strcspn(pushed, "\n")] = '\0';
    CastleAttackEvent event;
    char wire_push[CASTLE_LINE_CAP];
    snprintf(wire_push, sizeof wire_push, "PUSH_CASTLE_ATTACKED|0%s", strchr(pushed, '|'));
    assert(client_castle_attack_event(wire_push, &event));
    assert(event.castle_id == 1 && event.attacker_team == 2 && event.destroyed &&
           event.weapon == CASTLE_BALLISTA && event.wall == CASTLE_WOOD_WALL);
    assert(!client_castle_attack_event("CASTLE_ATTACKED|1|2|5|2|1|1", &event));
    expect(2, CASTLE_ATTACK "|1|5|4|4", "ERR|STALE_CASTLE\n");
    expect(2, CASTLE_ATTACK "|1|7|4|5", "OK|1\n");
    expect(2, CASTLE_ATTACK "|1|6|3|6", "OK|1\n");
    expect(2, CASTLE_ATTACK "|1|5|1|7", "OK|1\n");
    assert(data.inventory[2][CASTLE_BALLISTA] == 0 && pushes == 5);
    assert(client_castle_info(attacker_client, 1));
    assert(!strcmp(reply, "OK|1|8|0|0|0|0\n"));
    assert(client_castle_question(attacker_client, 1));
    assert(!strncmp(reply, "OK|8|", 5));
    assert(client_castle_capture(attacker_client, 1, 8, 1));
    assert(!strcmp(reply, "ERR|WRONG_ANSWER\n"));

    CaptureAttempt attempts[] = {{.team = 2}, {.team = 3}};
    pthread_t threads[2];
    for (unsigned i = 0; i < 2; ++i)
        assert(pthread_create(&threads[i], NULL, capture, &attempts[i]) == 0);
    for (unsigned i = 0; i < 2; ++i)
        assert(pthread_join(threads[i], NULL) == 0);
    unsigned winner = data.castle.owner_team == 2 ? 0 : 1;
    assert(data.castle.owner_team == attempts[winner].team);
    assert(!strncmp(attempts[winner].reply, "OK|", 3));
    assert(!strcmp(attempts[1 - winner].reply, "ERR|STALE_CASTLE\n"));
    assert(data.castle.revision == 9 && data.castle.question == 1);
    expect(1, CASTLE_CAPTURE "|1|9|2", "ERR|WRONG_ANSWER\n");
    expect(1, CASTLE_CAPTURE "|1|9|3", "OK|1|10|0|0|0|0\n");

    /* Begin denied / storage failure + custom question callback + invalid client request_id */
    expect(4, CASTLE_INFO "|1", "ERR|FORBIDDEN\n");
    begin_mode = -1;
    expect(1, CASTLE_INFO "|1", "ERR|STORAGE\n");
    begin_mode = 0;

    question_mode = 0;
    assert(castle_handle(&store_with_q, (CastleActor){2, 1}, CASTLE_QUESTION "|1", reply));
    assert(!strcmp(reply, "ERR|QUESTION_UNAVAILABLE\n"));
    question_mode = -1;
    assert(castle_handle(&store_with_q, (CastleActor){2, 1}, CASTLE_QUESTION "|1", reply));
    assert(!strcmp(reply, "ERR|STORAGE\n"));
    question_mode = 1;
    assert(castle_handle(&store_with_q, (CastleActor){2, 1}, CASTLE_QUESTION "|1", reply));
    assert(!strcmp(reply, "OK|10|Custom Q2?|A|B|C|D\n"));
    assert(castle_handle(&store_with_q, (CastleActor){2, 1}, CASTLE_CAPTURE "|1|10|4", reply));
    assert(!strcmp(reply, "OK|2|11|0|0|0|0\n"));
    assert(data.castle.question == 3);

    assert(client_castle_info((CastleClient){&owner, send_test_line, ""}, 1) == -1);
    assert(client_castle_info((CastleClient){&owner, send_test_line, "bad|id"}, 1) == -1);
    assert(client_castle_info((CastleClient){&owner, NULL, "r1"}, 1) == -1);

    puts("Castle combat tests passed.");
    return 0;
}
