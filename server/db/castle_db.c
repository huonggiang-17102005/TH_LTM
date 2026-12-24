#include "castle_db.h"
#include "db.h"
#include "db_sqlite_transaction.h"
#include "../castle.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

static const char *const item_ids[] = {
    "none", "fence", "wood_wall", "stone_wall", "legend_wall", "ballista", "catapult", "cannon"
};
static const int wall_defense[] = {0, 200, 1000, 3000, 8000};

typedef struct {
    sqlite3 *db;
    int user_id;
    const char *command;
    int handled;
    int commit;
    int defender;
    char reply[CASTLE_LINE_CAP];
    char push[CASTLE_LINE_CAP];
} CastleDbRequest;

static int begin(void *context, CastleActor actor)
{
    (void)context;
    return actor.team_id > 0 && actor.match_id > 0;
}

static int end(void *context, int commit)
{
    CastleDbRequest *request = context;
    request->commit = commit;
    return 1;
}

static int load(void *context, int match, int id, CastleState *state)
{
    CastleDbRequest *request = context;
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT COALESCE(c.owner_team_id,0), COALESCE(c.current_question_id,0), "
        "s.revision,s.fence,s.wood_wall,s.stone_wall,s.legend_wall,c.defense_item "
        "FROM castles c LEFT JOIN castle_combat s ON s.castle_id=c.id "
        "WHERE c.match_id=? AND c.id=?;";
    if (sqlite3_prepare_v2(request->db, sql, -1, &stmt, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_int(stmt, 1, match);
    sqlite3_bind_int(stmt, 2, id);
    int result = sqlite3_step(stmt);
    if (result == SQLITE_ROW) {
        *state = (CastleState){0};
        state->owner_team = sqlite3_column_int(stmt, 0);
        state->question = (unsigned)sqlite3_column_int(stmt, 1);
        state->revision = (uint32_t)sqlite3_column_int64(stmt, 2);
        for (unsigned i = 0; i < CASTLE_WALL_TYPES; ++i)
            state->walls[i] = (unsigned)sqlite3_column_int64(stmt, 3 + (int)i);
        if (sqlite3_column_type(stmt, 2) == SQLITE_NULL) {
            const char *legacy = (const char *)sqlite3_column_text(stmt, 7);
            for (unsigned i = 0; legacy && i < CASTLE_WALL_TYPES; ++i)
                if (!strcmp(legacy, item_ids[i + 1])) state->walls[i] = 1;
        }
    }
    sqlite3_finalize(stmt);
    return result == SQLITE_ROW ? 1 : result == SQLITE_DONE ? 0 : -1;
}

static int save(void *context, int match, int id, const CastleState *state)
{
    CastleDbRequest *request = context;
    sqlite3_stmt *stmt = NULL;
    const char *upsert =
        "INSERT INTO castle_combat(castle_id,revision,fence,wood_wall,stone_wall,legend_wall) "
        "VALUES(?,?,?,?,?,?) ON CONFLICT(castle_id) DO UPDATE SET revision=excluded.revision,"
        "fence=excluded.fence,wood_wall=excluded.wood_wall,stone_wall=excluded.stone_wall,"
        "legend_wall=excluded.legend_wall;";
    if (sqlite3_prepare_v2(request->db, upsert, -1, &stmt, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_bind_int64(stmt, 2, state->revision);
    unsigned strongest = 0;
    for (unsigned i = 0; i < CASTLE_WALL_TYPES; ++i) {
        sqlite3_bind_int64(stmt, 3 + (int)i, state->walls[i]);
        if (state->walls[i]) strongest = i + 1;
    }
    int result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (result != SQLITE_DONE) return -1;

    const char *update =
        "UPDATE castles SET owner_team_id=NULLIF(?,0),current_question_id=NULLIF(?,0),"
        "defense_item=?,def_value=? WHERE id=? AND match_id=?;";
    if (sqlite3_prepare_v2(request->db, update, -1, &stmt, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_int(stmt, 1, state->owner_team);
    sqlite3_bind_int64(stmt, 2, state->question);
    sqlite3_bind_text(stmt, 3, item_ids[strongest], -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 4, wall_defense[strongest]);
    sqlite3_bind_int(stmt, 5, id);
    sqlite3_bind_int(stmt, 6, match);
    result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return result == SQLITE_DONE && sqlite3_changes(request->db) == 1 ? 1 : -1;
}

static int take_item(void *context, int match, int team, CastleItem item)
{
    CastleDbRequest *request = context;
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "UPDATE inventory SET quantity=quantity-1 "
        "WHERE team_id=? AND item_type=? AND item_id=? AND quantity>0 "
        "AND EXISTS(SELECT 1 FROM teams WHERE id=inventory.team_id AND match_id=?);";
    if (sqlite3_prepare_v2(request->db, sql, -1, &stmt, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_int(stmt, 1, team);
    sqlite3_bind_text(stmt, 2, item <= CASTLE_LEGEND_WALL ? "defense" : "weapon",
                      -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, item_ids[item], -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 4, match);
    int result = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return result == SQLITE_DONE ? sqlite3_changes(request->db) == 1 : -1;
}

static int read_question(void *context, unsigned current, CastleQuestion *question)
{
    CastleDbRequest *request = context;
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT q.prompt,json_extract(q.options_json,'$[0]'),"
        "json_extract(q.options_json,'$[1]'),json_extract(q.options_json,'$[2]'),"
        "json_extract(q.options_json,'$[3]'),q.correct_index,"
        "COALESCE((SELECT min(id) FROM questions WHERE category='castle' AND id>q.id),"
        "(SELECT min(id) FROM questions WHERE category='castle' AND id<>q.id),0) "
        "FROM questions q WHERE q.category='castle' "
        "AND q.id=COALESCE(NULLIF(?,0),(SELECT min(id) FROM questions WHERE category='castle')) "
        "AND json_array_length(q.options_json)=4;";
    if (sqlite3_prepare_v2(request->db, sql, -1, &stmt, NULL) != SQLITE_OK) return -1;
    sqlite3_bind_int64(stmt, 1, current);
    int result = sqlite3_step(stmt);
    int valid = 0;
    if (result == SQLITE_ROW) {
        int answer = sqlite3_column_int(stmt, 5);
        sqlite3_int64 next = sqlite3_column_int64(stmt, 6);
        valid = answer >= 0 && answer < CASTLE_OPTION_COUNT && next > 0 && next <= INT_MAX;
        question->answer = valid ? (unsigned)answer + 1 : 0;
        question->next_id = (unsigned)next;
        size_t length = sizeof "OK|4294967295|||||\n";
        for (int i = 0; i <= CASTLE_OPTION_COUNT && valid; ++i) {
            const char *value = (const char *)sqlite3_column_text(stmt, i);
            int bytes = sqlite3_column_bytes(stmt, i);
            if (!value || bytes < 1 || bytes >= CASTLE_LINE_CAP ||
                strlen(value) != (size_t)bytes || strpbrk(value, "|\r\n")) {
                valid = 0;
                break;
            }
            length += (size_t)bytes;
            memcpy(i == 0 ? question->prompt : question->options[i - 1],
                   value, (size_t)bytes + 1);
        }
        valid = valid && length <= CASTLE_LINE_CAP;
    }
    sqlite3_finalize(stmt);
    if (result == SQLITE_DONE) return 0;
    if (result != SQLITE_ROW) return -1;
    return valid;
}

static void store_push(void *context, int defender, const char *line)
{
    CastleDbRequest *request = context;
    request->defender = defender;
    snprintf(request->push, sizeof request->push, "%s", line);
}

static int run(sqlite3 *db, void *context)
{
    CastleDbRequest *request = context;
    request->db = db;
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT t.id,m.id FROM team_members tm JOIN teams t ON t.id=tm.team_id "
        "JOIN matches m ON m.id=t.match_id WHERE tm.user_id=? AND m.status='active' "
        "AND (m.ends_at IS NULL OR m.ends_at>CAST(strftime('%s','now') AS INTEGER));";
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) return DB_ERR;
    sqlite3_bind_int(stmt, 1, request->user_id);
    int result = sqlite3_step(stmt);
    CastleActor actor = {0};
    if (result == SQLITE_ROW)
        actor = (CastleActor){sqlite3_column_int(stmt, 0), sqlite3_column_int(stmt, 1)};
    sqlite3_finalize(stmt);
    if (result != SQLITE_ROW && result != SQLITE_DONE) return DB_ERR;
    const CastleStore store = {request, begin, load, save, take_item, end,
                               store_push, read_question};
    request->handled = castle_handle(&store, actor, request->command, request->reply);
    return request->commit ? DB_OK : DB_ERR_FORBIDDEN;
}

static void format_error(char *reply, int reply_size, int id_length,
                         const char *id, const char *code)
{
    snprintf(reply, (size_t)reply_size, "ERR|%.*s|%s|%s\n", id_length, id, code, code);
}

int castle_db_handle(int user_id, const char *line, char *reply, int reply_size,
                     int (*send_to_user)(int, const char *))
{
    if (strncmp(line, "CASTLE_", 7)) return 0;
    const char *separator = strchr(line, '|');
    if (!separator) return 0;
    const char *args = strchr(separator + 1, '|');
    size_t id_length = args ? (size_t)(args - separator - 1) : strlen(separator + 1);
    if (!id_length || id_length > 63) {
        format_error(reply, reply_size, 1, "0", "BAD_ARGS");
        return 1;
    }
    char command[CASTLE_LINE_CAP];
    int length = snprintf(command, sizeof command, "%.*s%s", (int)(separator - line),
                          line, args ? args : "");
    if (length < 0 || (size_t)length >= sizeof command) {
        format_error(reply, reply_size, (int)id_length, separator + 1, "BAD_ARGS");
        return 1;
    }
    CastleDbRequest request = {.user_id = user_id, .command = command};
    int result = db_sqlite_transaction(run, &request);
    if (result == DB_ERR_FORBIDDEN && !request.handled) return 0;
    if (result == DB_ERR || !request.reply[0]) strcpy(request.reply, "ERR|STORAGE\n");
    const char *payload = strchr(request.reply, '|') + 1;
    if (!strncmp(request.reply, "ERR|", 4)) {
        char code[64];
        snprintf(code, sizeof code, "%.*s", (int)strcspn(payload, "\n"), payload);
        format_error(reply, reply_size, (int)id_length, separator + 1, code);
    } else {
        snprintf(reply, (size_t)reply_size, "OK|%.*s|%s",
                 (int)id_length, separator + 1, payload);
    }
    if (result == DB_OK && request.defender && send_to_user) {
        DbTeamMember members[DB_MAX_TEAM_MEMBERS];
        int count;
        if (db_team_list_members(request.defender, members, DB_MAX_TEAM_MEMBERS, &count) == DB_OK) {
            char push[CASTLE_LINE_CAP];
            snprintf(push, sizeof push, "PUSH_CASTLE_ATTACKED|0%s", strchr(request.push, '|'));
            for (int i = 0; i < count; ++i) send_to_user(members[i].user_id, push);
        }
    }
    return 1;
}
