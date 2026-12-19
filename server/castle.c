#include "castle.h"

#include <limits.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *prompt;
    const char *options[CASTLE_OPTION_COUNT];
    unsigned answer;
} Question;

static const Question questions[] = {
    {"Với IPv4 /27, một subnet thông thường có bao nhiêu địa chỉ host dùng được?",
     {"14", "30", "32", "62"}, 2},
    {"Địa chỉ IPv6 link-local dùng prefix nào?",
     {"FC00::/7", "FF00::/8", "FE80::/10", "2000::/3"}, 3},
    {"Nếu hai đường đến đích khớp /16 và /24, router ưu tiên đường nào?",
     {"/16", "Cả hai", "Đường có metric cao hơn", "/24"}, 4},
    {"TCP nhận lại một segment trùng lặp. Trường nào giúp nhận diện dữ liệu đã nhận?",
     {"Sequence number", "Window size", "Destination port", "Urgent pointer"}, 1},
};

static const unsigned power[] = {0, 200, 1000, 3000, 8000, 1000, 3000, 8000};

static int parse_numbers(const char *args, uint32_t *values, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        if (*args < '0' || *args > '9') return 0;
        uint32_t value = 0;
        do {
            unsigned digit = (unsigned)(*args++ - '0');
            if (value > (UINT32_MAX - digit) / 10) return 0;
            value = value * 10 + digit;
        } while (*args >= '0' && *args <= '9');
        values[i] = value;
        if (*args != (i + 1 == count ? '\0' : '|')) return 0;
        ++args;
    }
    return 1;
}

static int has_walls(const CastleState *castle)
{
    for (unsigned i = 0; i < CASTLE_WALL_TYPES; ++i)
        if (castle->walls[i]) return 1;
    return 0;
}

static const char *take_item(const CastleStore *store, CastleActor actor, CastleItem item)
{
    int result = store->take_item(store->context, actor.match_id, actor.team_id, item);
    if (result == 0) return "ITEM_UNAVAILABLE";
    return result < 0 ? "STORAGE" : NULL;
}

int castle_handle(const CastleStore *store, CastleActor actor, const char *line,
                  char reply[CASTLE_LINE_CAP])
{
    static const char *const commands[] = {
        CASTLE_INFO, CASTLE_EQUIP, CASTLE_ATTACK, CASTLE_QUESTION, CASTLE_CAPTURE
    };
    enum { INFO, EQUIP, ATTACK, QUESTION, CAPTURE };
    const unsigned arity[] = {1, 2, 4, 1, 3};
    const char *separator = strchr(line, '|');
    size_t length = separator ? (size_t)(separator - line) : strlen(line);
    unsigned command = 0;
    for (; command < sizeof commands / sizeof *commands; ++command)
        if (length == strlen(commands[command]) && !memcmp(line, commands[command], length))
            break;
    if (command == sizeof commands / sizeof *commands) return 0;

    uint32_t args[4];
    const char *error = "BAD_ARGS";
    int defender = 0;
    int destroyed = 0;
    CastleState castle;
    if (!separator || !parse_numbers(separator + 1, args, arity[command]) ||
        args[0] == 0 || args[0] > INT_MAX) goto reply_error;
    int castle_id = (int)args[0];
    error = "FORBIDDEN";
    if (actor.team_id <= 0 || actor.match_id <= 0) goto reply_error;
    int result = store->begin(store->context, actor);
    if (result != 1) {
        if (result < 0) error = "STORAGE";
        goto reply_error;
    }

    result = store->load(store->context, actor.match_id, castle_id, &castle);
    error = result < 0 ? "STORAGE" : "CASTLE_NOT_FOUND";
    if (result != 1) goto rollback;
    CastleQuestion stored_question;
    const unsigned question_count = sizeof questions / sizeof *questions;
    const Question *question = &questions[castle.question % question_count];
    Question db_question;
    unsigned next_question = (castle.question % question_count + 1) % question_count;
    error = NULL;

    switch (command) {
    case INFO:
        break;
    case EQUIP:
        if (args[1] < CASTLE_FENCE || args[1] > CASTLE_LEGEND_WALL) error = "BAD_ARGS";
        else if (castle.owner_team != actor.team_id) error = "FORBIDDEN";
        else if (castle.walls[args[1] - 1] == UINT_MAX) error = "STORAGE";
        else if (!(error = take_item(store, actor, (CastleItem)args[1])))
            ++castle.walls[args[1] - 1];
        break;
    case ATTACK:
        if (args[1] < CASTLE_BALLISTA || args[1] > CASTLE_CANNON ||
            args[2] < CASTLE_FENCE || args[2] > CASTLE_LEGEND_WALL) error = "BAD_ARGS";
        else if (castle.owner_team == actor.team_id || castle.owner_team == 0) error = "FORBIDDEN";
        else if (args[3] != castle.revision) error = "STALE_CASTLE";
        else if (!castle.walls[args[2] - 1]) error = "NO_WALL";
        else if (!(error = take_item(store, actor, (CastleItem)args[1]))) {
            defender = castle.owner_team;
            destroyed = power[args[1]] >= power[args[2]];
            if (destroyed) --castle.walls[args[2] - 1];
        }
        break;
    case QUESTION:
    case CAPTURE:
        if (castle.owner_team == actor.team_id) error = "FORBIDDEN";
        else if (command == CAPTURE && args[1] != castle.revision) error = "STALE_CASTLE";
        else if (has_walls(&castle)) error = "CASTLE_DEFENDED";
        else if (store->question) {
            int found = store->question(store->context, castle.question, &stored_question);
            if (found != 1) error = found == 0 ? "QUESTION_UNAVAILABLE" : "STORAGE";
            else {
                db_question.prompt = stored_question.prompt;
                db_question.answer = stored_question.answer;
                for (unsigned i = 0; i < CASTLE_OPTION_COUNT; ++i)
                    db_question.options[i] = stored_question.options[i];
                question = &db_question;
                next_question = stored_question.next_id;
            }
        }
        if (!error && command == CAPTURE) {
            if (args[2] < 1 || args[2] > CASTLE_OPTION_COUNT) error = "BAD_ARGS";
            else if (args[2] != question->answer) error = "WRONG_ANSWER";
            else {
                castle.owner_team = actor.team_id;
                castle.question = next_question;
            }
        }
        break;
    }

    if (error) goto rollback;
    if (command == EQUIP || (command == ATTACK && destroyed) || command == CAPTURE) {
        error = "STORAGE";
        if (castle.revision == UINT32_MAX) goto rollback;
        ++castle.revision;
        if (store->save(store->context, actor.match_id, castle_id, &castle) != 1) goto rollback;
    }
    error = "STORAGE";
    if (store->end(store->context, 1) != 1) goto reply_error;

    if (defender && store->push) {
        char push[CASTLE_LINE_CAP];
        snprintf(push, sizeof push, "%s|%d|%d|%" PRIu32 "|%" PRIu32 "|%d\n",
                 CASTLE_ATTACKED, castle_id, actor.team_id, args[1], args[2], destroyed);
        store->push(store->context, defender, push);
    }
    if (command == QUESTION) {
        snprintf(reply, CASTLE_LINE_CAP, "OK|%" PRIu32 "|%s|%s|%s|%s|%s\n",
                 castle.revision, question->prompt, question->options[0], question->options[1],
                 question->options[2], question->options[3]);
    } else if (command == ATTACK) {
        snprintf(reply, CASTLE_LINE_CAP, "OK|%d\n", destroyed);
    } else {
        snprintf(reply, CASTLE_LINE_CAP, "OK|%d|%" PRIu32 "|%u|%u|%u|%u\n",
                 castle.owner_team, castle.revision, castle.walls[0], castle.walls[1],
                 castle.walls[2], castle.walls[3]);
    }
    return 1;

rollback:
    if (store->end(store->context, 0) != 1) error = "STORAGE";
reply_error:
    snprintf(reply, CASTLE_LINE_CAP, "ERR|%s\n", error);
    return 1;
}
