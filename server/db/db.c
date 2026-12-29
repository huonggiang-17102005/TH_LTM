#include "db.h"
#include "db_sqlite_transaction.h"

#include <pthread.h>
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>

static sqlite3 *g_db = NULL;
static pthread_mutex_t g_db_mutex = PTHREAD_MUTEX_INITIALIZER;

static void safe_col_text(sqlite3_stmt *stmt, int col, char *dst, size_t sz) {
    const unsigned char *txt = sqlite3_column_text(stmt, col);
    if (!txt) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, sz, "%s", (const char *)txt);
}

static int exec_sql_locked(const char *sql) {
    char *err = NULL;
    int rc = sqlite3_exec(g_db, sql, NULL, NULL, &err);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] SQL error: %s\n", err ? err : "unknown");
        sqlite3_free(err);
        return DB_ERR;
    }
    return DB_OK;
}

int db_init(const char *db_path) {
    pthread_mutex_lock(&g_db_mutex);
    if (g_db) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_OK;
    }
    if (sqlite3_open(db_path ? db_path : "quiz_castle.db", &g_db) != SQLITE_OK) {
        fprintf(stderr, "[DB] Cannot open database: %s\n", sqlite3_errmsg(g_db));
        g_db = NULL;
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_busy_timeout(g_db, 5000);
    exec_sql_locked("PRAGMA foreign_keys = ON;");
    exec_sql_locked("PRAGMA journal_mode = WAL;");
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

void db_close(void) {
    pthread_mutex_lock(&g_db_mutex);
    if (g_db) {
        sqlite3_close(g_db);
        g_db = NULL;
    }
    pthread_mutex_unlock(&g_db_mutex);
}

int db_begin(void) {
    pthread_mutex_lock(&g_db_mutex);
    int rc = exec_sql_locked("BEGIN IMMEDIATE;");
    if (rc != DB_OK) pthread_mutex_unlock(&g_db_mutex);
    return rc;
}

int db_commit(void) {
    int rc = exec_sql_locked("COMMIT;");
    pthread_mutex_unlock(&g_db_mutex);
    return rc;
}

int db_rollback(void) {
    int rc = exec_sql_locked("ROLLBACK;");
    pthread_mutex_unlock(&g_db_mutex);
    return rc;
}

int db_sqlite_transaction(int (*run)(sqlite3 *, void *), void *context) {
    if (db_begin() != DB_OK) return DB_ERR;
    int result = run(g_db, context);
    if (result == DB_OK) {
        result = exec_sql_locked("COMMIT;");
        if (result != DB_OK) exec_sql_locked("ROLLBACK;");
    } else if (exec_sql_locked("ROLLBACK;") != DB_OK) {
        result = DB_ERR;
    }
    pthread_mutex_unlock(&g_db_mutex);
    return result;
}

int db_user_create(const char *username, const char *password_hash, const char *avatar_id, int *out_id) {
    if (!username || !password_hash) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql = "INSERT INTO users(username, password_hash, avatar_id) VALUES(?, ?, ?);";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, password_hash, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, avatar_id ? avatar_id : "creature_slime", -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc == SQLITE_CONSTRAINT) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_EXISTS;
    }
    if (rc != SQLITE_DONE) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    if (out_id) *out_id = (int)sqlite3_last_insert_rowid(g_db);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_user_find_by_username(const char *username, DbUser *out_user) {
    if (!username || !out_user) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql = "SELECT id, username, password_hash, avatar_id, created_at FROM users WHERE username = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_text(stmt, 1, username, -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        memset(out_user, 0, sizeof(*out_user));
        out_user->id = sqlite3_column_int(stmt, 0);
        safe_col_text(stmt, 1, out_user->username, sizeof(out_user->username));
        safe_col_text(stmt, 2, out_user->password_hash, sizeof(out_user->password_hash));
        safe_col_text(stmt, 3, out_user->avatar_id, sizeof(out_user->avatar_id));
        out_user->created_at = sqlite3_column_int64(stmt, 4);
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return DB_OK;
    }
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_user_find_by_id(int user_id, DbUser *out_user) {
    if (!out_user) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql = "SELECT id, username, password_hash, avatar_id, created_at FROM users WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, user_id);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        memset(out_user, 0, sizeof(*out_user));
        out_user->id = sqlite3_column_int(stmt, 0);
        safe_col_text(stmt, 1, out_user->username, sizeof(out_user->username));
        safe_col_text(stmt, 2, out_user->password_hash, sizeof(out_user->password_hash));
        safe_col_text(stmt, 3, out_user->avatar_id, sizeof(out_user->avatar_id));
        out_user->created_at = sqlite3_column_int64(stmt, 4);
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return DB_OK;
    }
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_team_create(const char *name, int leader_id, const char *avatar_id, int *out_team_id) {
    if (!name || name[0] == '\0') return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    if (exec_sql_locked("BEGIN IMMEDIATE;") != DB_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }

    sqlite3_stmt *stmt = NULL;
    const char *sql_user = "SELECT 1 FROM users WHERE id = ?;";
    if (sqlite3_prepare_v2(g_db, sql_user, -1, &stmt, NULL) != SQLITE_OK) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, leader_id);
    int user_rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (user_rc != SQLITE_ROW) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return (user_rc == SQLITE_DONE) ? DB_ERR_NOT_FOUND : DB_ERR;
    }

    const char *sql_team = "INSERT INTO teams(name, leader_id, avatar_id) VALUES(?, ?, ?);";
    if (sqlite3_prepare_v2(g_db, sql_team, -1, &stmt, NULL) != SQLITE_OK) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_text(stmt, 1, name, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, leader_id);
    sqlite3_bind_text(stmt, 3, avatar_id ? avatar_id : "creature_knight", -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return (rc == SQLITE_CONSTRAINT) ? DB_ERR_EXISTS : DB_ERR;
    }

    int team_id = (int)sqlite3_last_insert_rowid(g_db);
    const char *sql_mem = "INSERT INTO team_members(team_id, user_id) VALUES(?, ?);";
    if (sqlite3_prepare_v2(g_db, sql_mem, -1, &stmt, NULL) != SQLITE_OK) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_int(stmt, 2, leader_id);
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return (rc == SQLITE_CONSTRAINT) ? DB_ERR_EXISTS : DB_ERR;
    }

    exec_sql_locked("COMMIT;");
    if (out_team_id) *out_team_id = team_id;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_delete(int team_id, int requester_id) {
    pthread_mutex_lock(&g_db_mutex);
    const char *sql_chk = "SELECT leader_id FROM teams WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql_chk, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int rc = sqlite3_step(stmt);
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return (rc == SQLITE_DONE) ? DB_ERR_NOT_FOUND : DB_ERR;
    }
    int leader_id = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    if (leader_id != requester_id) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN;
    }

    const char *sql = "DELETE FROM teams WHERE id = ? AND leader_id = ?;";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_int(stmt, 2, requester_id);
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    int changes = sqlite3_changes(g_db);
    pthread_mutex_unlock(&g_db_mutex);
    if (rc != SQLITE_DONE) return DB_ERR;
    return changes > 0 ? DB_OK : DB_ERR_FORBIDDEN;
}

static void read_team_row(sqlite3_stmt *stmt, DbTeam *t) {
    memset(t, 0, sizeof(*t));
    t->id = sqlite3_column_int(stmt, 0);
    safe_col_text(stmt, 1, t->name, sizeof(t->name));
    t->leader_id = sqlite3_column_int(stmt, 2);
    safe_col_text(stmt, 3, t->avatar_id, sizeof(t->avatar_id));
    t->wood = sqlite3_column_int(stmt, 4);
    t->stone = sqlite3_column_int(stmt, 5);
    t->iron = sqlite3_column_int(stmt, 6);
    t->gold = sqlite3_column_int(stmt, 7);
    t->match_id = sqlite3_column_int(stmt, 8);
    t->member_count = sqlite3_column_int(stmt, 9);
    t->created_at = sqlite3_column_int64(stmt, 10);
}

int db_team_get(int team_id, DbTeam *out_team) {
    if (!out_team) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql =
        "SELECT t.id, t.name, t.leader_id, t.avatar_id, t.wood, t.stone, t.iron, t.gold, "
        "COALESCE(t.match_id, 0), (SELECT COUNT(*) FROM team_members tm WHERE tm.team_id = t.id), t.created_at "
        "FROM teams t WHERE t.id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        read_team_row(stmt, out_team);
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return DB_OK;
    }
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_team_get_by_user(int user_id, DbTeam *out_team) {
    if (!out_team) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql =
        "SELECT t.id, t.name, t.leader_id, t.avatar_id, t.wood, t.stone, t.iron, t.gold, "
        "COALESCE(t.match_id, 0), (SELECT COUNT(*) FROM team_members tm2 WHERE tm2.team_id = t.id), t.created_at "
        "FROM teams t JOIN team_members tm ON tm.team_id = t.id WHERE tm.user_id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, user_id);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        read_team_row(stmt, out_team);
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return DB_OK;
    }
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_team_list(DbTeam *out_teams, int max_count, int *out_count) {
    if (!out_teams || !out_count || max_count <= 0) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql =
        "SELECT t.id, t.name, t.leader_id, t.avatar_id, t.wood, t.stone, t.iron, t.gold, "
        "COALESCE(t.match_id, 0), (SELECT COUNT(*) FROM team_members tm WHERE tm.team_id = t.id), t.created_at "
        "FROM teams t ORDER BY t.id ASC LIMIT ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, max_count);
    int cnt = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW && cnt < max_count) {
        read_team_row(stmt, &out_teams[cnt++]);
    }
    *out_count = cnt;
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_list_members(int team_id, DbTeamMember *out_members, int max_count, int *out_count) {
    if (!out_members || !out_count || max_count <= 0) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql_chk = "SELECT 1 FROM teams WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql_chk, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int chk_rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (chk_rc != SQLITE_ROW) {
        pthread_mutex_unlock(&g_db_mutex);
        return (chk_rc == SQLITE_DONE) ? DB_ERR_NOT_FOUND : DB_ERR;
    }

    const char *sql =
        "SELECT tm.team_id, u.id, u.username, u.avatar_id, (t.leader_id = u.id), tm.joined_at "
        "FROM team_members tm "
        "JOIN users u ON u.id = tm.user_id "
        "JOIN teams t ON t.id = tm.team_id "
        "WHERE tm.team_id = ? ORDER BY tm.joined_at ASC LIMIT ?;";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_int(stmt, 2, max_count);
    int cnt = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW && cnt < max_count) {
        DbTeamMember *m = &out_members[cnt++];
        memset(m, 0, sizeof(*m));
        m->team_id = sqlite3_column_int(stmt, 0);
        m->user_id = sqlite3_column_int(stmt, 1);
        safe_col_text(stmt, 2, m->username, sizeof(m->username));
        safe_col_text(stmt, 3, m->avatar_id, sizeof(m->avatar_id));
        m->is_leader = sqlite3_column_int(stmt, 4);
        m->joined_at = sqlite3_column_int64(stmt, 5);
    }
    *out_count = cnt;
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_leave(int team_id, int user_id) {
    pthread_mutex_lock(&g_db_mutex);
    const char *sql_chk = "SELECT leader_id FROM teams WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql_chk, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int rc = sqlite3_step(stmt);
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return (rc == SQLITE_DONE) ? DB_ERR_NOT_FOUND : DB_ERR;
    }
    int leader_id = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    if (leader_id == user_id) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN;
    }

    const char *sql = "DELETE FROM team_members WHERE team_id = ? AND user_id = ?;";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_int(stmt, 2, user_id);
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    int changes = sqlite3_changes(g_db);
    pthread_mutex_unlock(&g_db_mutex);
    if (rc != SQLITE_DONE) return DB_ERR;
    return changes > 0 ? DB_OK : DB_ERR_NOT_FOUND;
}

int db_team_kick_member(int team_id, int leader_id, int target_user_id) {
    if (leader_id == target_user_id) return DB_ERR_FORBIDDEN;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql_chk = "SELECT leader_id FROM teams WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql_chk, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int rc = sqlite3_step(stmt);
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return (rc == SQLITE_DONE) ? DB_ERR_NOT_FOUND : DB_ERR;
    }
    int actual_leader = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    if (actual_leader != leader_id) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN;
    }

    const char *sql = "DELETE FROM team_members WHERE team_id = ? AND user_id = ?;";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_int(stmt, 2, target_user_id);
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    int changes = sqlite3_changes(g_db);
    pthread_mutex_unlock(&g_db_mutex);
    if (rc != SQLITE_DONE) return DB_ERR;
    return changes > 0 ? DB_OK : DB_ERR_NOT_FOUND;
}

int db_join_request_create(int team_id, int user_id, int *out_req_id) {
    pthread_mutex_lock(&g_db_mutex);
    sqlite3_stmt *stmt = NULL;

    const char *sql_team = "SELECT 1 FROM teams WHERE id = ?;";
    if (sqlite3_prepare_v2(g_db, sql_team, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int team_rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (team_rc != SQLITE_ROW) {
        pthread_mutex_unlock(&g_db_mutex);
        return (team_rc == SQLITE_DONE) ? DB_ERR_NOT_FOUND : DB_ERR;
    }

    const char *sql_in_team = "SELECT 1 FROM team_members WHERE user_id = ?;";
    if (sqlite3_prepare_v2(g_db, sql_in_team, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, user_id);
    int mem_rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (mem_rc == SQLITE_ROW) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_EXISTS;
    }
    if (mem_rc != SQLITE_DONE) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }

    const char *sql_chk = "SELECT COUNT(*) FROM team_members WHERE team_id = ?;";
    if (sqlite3_prepare_v2(g_db, sql_chk, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) count = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    if (count >= DB_MAX_TEAM_MEMBERS) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FULL;
    }

    const char *sql = "INSERT INTO team_join_requests(team_id, user_id, status) VALUES(?, ?, 'pending');";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_int(stmt, 2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        pthread_mutex_unlock(&g_db_mutex);
        return (rc == SQLITE_CONSTRAINT) ? DB_ERR_EXISTS : DB_ERR;
    }
    if (out_req_id) *out_req_id = (int)sqlite3_last_insert_rowid(g_db);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_join_request_list_by_team(int team_id, DbJoinRequest *out_reqs, int max_count, int *out_count) {
    if (!out_reqs || !out_count || max_count <= 0) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql =
        "SELECT r.id, r.team_id, t.name, r.user_id, u.username, u.avatar_id, r.status, r.created_at "
        "FROM team_join_requests r "
        "JOIN teams t ON t.id = r.team_id "
        "JOIN users u ON u.id = r.user_id "
        "WHERE r.team_id = ? AND r.status = 'pending' ORDER BY r.created_at ASC LIMIT ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_int(stmt, 2, max_count);
    int cnt = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW && cnt < max_count) {
        DbJoinRequest *r = &out_reqs[cnt++];
        memset(r, 0, sizeof(*r));
        r->id = sqlite3_column_int(stmt, 0);
        r->team_id = sqlite3_column_int(stmt, 1);
        safe_col_text(stmt, 2, r->team_name, sizeof(r->team_name));
        r->user_id = sqlite3_column_int(stmt, 3);
        safe_col_text(stmt, 4, r->username, sizeof(r->username));
        safe_col_text(stmt, 5, r->avatar_id, sizeof(r->avatar_id));
        safe_col_text(stmt, 6, r->status, sizeof(r->status));
        r->created_at = sqlite3_column_int64(stmt, 7);
    }
    *out_count = cnt;
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_join_request_get(int req_id, DbJoinRequest *out_req) {
    if (!out_req) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql =
        "SELECT r.id, r.team_id, t.name, r.user_id, u.username, u.avatar_id, r.status, r.created_at "
        "FROM team_join_requests r "
        "JOIN teams t ON t.id = r.team_id "
        "JOIN users u ON u.id = r.user_id WHERE r.id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, req_id);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        memset(out_req, 0, sizeof(*out_req));
        out_req->id = sqlite3_column_int(stmt, 0);
        out_req->team_id = sqlite3_column_int(stmt, 1);
        safe_col_text(stmt, 2, out_req->team_name, sizeof(out_req->team_name));
        out_req->user_id = sqlite3_column_int(stmt, 3);
        safe_col_text(stmt, 4, out_req->username, sizeof(out_req->username));
        safe_col_text(stmt, 5, out_req->avatar_id, sizeof(out_req->avatar_id));
        safe_col_text(stmt, 6, out_req->status, sizeof(out_req->status));
        out_req->created_at = sqlite3_column_int64(stmt, 7);
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return DB_OK;
    }
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_join_request_approve(int req_id, int leader_id) {
    pthread_mutex_lock(&g_db_mutex);
    if (exec_sql_locked("BEGIN IMMEDIATE;") != DB_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }

    const char *sql_get =
        "SELECT r.team_id, r.user_id, t.leader_id FROM team_join_requests r "
        "JOIN teams t ON t.id = r.team_id WHERE r.id = ? AND r.status = 'pending';";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql_get, -1, &stmt, NULL) != SQLITE_OK) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, req_id);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    int team_id = sqlite3_column_int(stmt, 0);
    int user_id = sqlite3_column_int(stmt, 1);
    int actual_leader = sqlite3_column_int(stmt, 2);
    sqlite3_finalize(stmt);

    if (actual_leader != leader_id) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN;
    }

    const char *sql_cnt = "SELECT COUNT(*) FROM team_members WHERE team_id = ?;";
    if (sqlite3_prepare_v2(g_db, sql_cnt, -1, &stmt, NULL) != SQLITE_OK) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int cnt = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) cnt = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    if (cnt >= DB_MAX_TEAM_MEMBERS) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FULL;
    }

    const char *sql_ins = "INSERT INTO team_members(team_id, user_id) VALUES(?, ?);";
    if (sqlite3_prepare_v2(g_db, sql_ins, -1, &stmt, NULL) != SQLITE_OK) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_int(stmt, 2, user_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_EXISTS;
    }

    const char *sql_upd = "UPDATE team_join_requests SET status = 'approved' WHERE id = ?;";
    if (sqlite3_prepare_v2(g_db, sql_upd, -1, &stmt, NULL) != SQLITE_OK) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, req_id);
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        exec_sql_locked("ROLLBACK;");
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }

    exec_sql_locked("COMMIT;");
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_join_request_reject(int req_id, int leader_id) {
    pthread_mutex_lock(&g_db_mutex);
    const char *sql =
        "UPDATE team_join_requests SET status = 'rejected' "
        "WHERE id = ? AND status = 'pending' "
        "AND EXISTS (SELECT 1 FROM teams t WHERE t.id = team_join_requests.team_id AND t.leader_id = ?);";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, req_id);
    sqlite3_bind_int(stmt, 2, leader_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    int changes = sqlite3_changes(g_db);
    pthread_mutex_unlock(&g_db_mutex);
    if (rc != SQLITE_DONE) return DB_ERR;
    return changes > 0 ? DB_OK : DB_ERR_FORBIDDEN;
}

int db_team_update_resources(int team_id, int d_wood, int d_stone, int d_iron, int d_gold) {
    pthread_mutex_lock(&g_db_mutex);
    sqlite3_stmt *stmt = NULL;
    const char *sql_chk = "SELECT 1 FROM teams WHERE id = ?;";
    if (sqlite3_prepare_v2(g_db, sql_chk, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    int chk_rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (chk_rc != SQLITE_ROW) {
        pthread_mutex_unlock(&g_db_mutex);
        return (chk_rc == SQLITE_DONE) ? DB_ERR_NOT_FOUND : DB_ERR;
    }

    const char *sql =
        "UPDATE teams SET wood = wood + ?, stone = stone + ?, iron = iron + ?, gold = gold + ? "
        "WHERE id = ? AND wood + ? >= 0 AND stone + ? >= 0 AND iron + ? >= 0 AND gold + ? >= 0;";
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, d_wood);
    sqlite3_bind_int(stmt, 2, d_stone);
    sqlite3_bind_int(stmt, 3, d_iron);
    sqlite3_bind_int(stmt, 4, d_gold);
    sqlite3_bind_int(stmt, 5, team_id);
    sqlite3_bind_int(stmt, 6, d_wood);
    sqlite3_bind_int(stmt, 7, d_stone);
    sqlite3_bind_int(stmt, 8, d_iron);
    sqlite3_bind_int(stmt, 9, d_gold);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    int changes = sqlite3_changes(g_db);
    pthread_mutex_unlock(&g_db_mutex);
    return (rc == SQLITE_DONE && changes > 0) ? DB_OK : DB_ERR;
}

int db_inventory_add(int team_id, const char *item_type, const char *item_id, int delta_qty) {
    if (!item_type || !item_id) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql =
        "INSERT INTO inventory(team_id, item_type, item_id, quantity) VALUES(?, ?, ?, ?) "
        "ON CONFLICT(team_id, item_type, item_id) DO UPDATE SET quantity = quantity + excluded.quantity;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, team_id);
    sqlite3_bind_text(stmt, 2, item_type, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, item_id, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, delta_qty);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return rc == SQLITE_DONE ? DB_OK : DB_ERR;
}

int db_castle_get(int castle_id, DbCastle *out_castle) {
    if (!out_castle) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql =
        "SELECT id, match_id, name, x, y, COALESCE(owner_team_id, 0), defense_item, def_value, COALESCE(current_question_id, 0) "
        "FROM castles WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, castle_id);
    int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        memset(out_castle, 0, sizeof(*out_castle));
        out_castle->id = sqlite3_column_int(stmt, 0);
        out_castle->match_id = sqlite3_column_int(stmt, 1);
        safe_col_text(stmt, 2, out_castle->name, sizeof(out_castle->name));
        out_castle->x = sqlite3_column_int(stmt, 3);
        out_castle->y = sqlite3_column_int(stmt, 4);
        out_castle->owner_team_id = sqlite3_column_int(stmt, 5);
        safe_col_text(stmt, 6, out_castle->defense_item, sizeof(out_castle->defense_item));
        out_castle->def_value = sqlite3_column_int(stmt, 7);
        out_castle->current_question_id = sqlite3_column_int(stmt, 8);
        sqlite3_finalize(stmt);
        pthread_mutex_unlock(&g_db_mutex);
        return DB_OK;
    }
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_castle_update_defense(int castle_id, const char *defense_item, int def_value) {
    if (!defense_item) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql = "UPDATE castles SET defense_item = ?, def_value = ? WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_text(stmt, 1, defense_item, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, def_value);
    sqlite3_bind_int(stmt, 3, castle_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return rc == SQLITE_DONE ? DB_OK : DB_ERR;
}

int db_castle_set_owner(int castle_id, int new_owner_team_id, int next_question_id) {
    pthread_mutex_lock(&g_db_mutex);
    const char *sql = "UPDATE castles SET owner_team_id = ?, current_question_id = ?, defense_item = 'none', def_value = 0 WHERE id = ?;";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, new_owner_team_id);
    sqlite3_bind_int(stmt, 2, next_question_id);
    sqlite3_bind_int(stmt, 3, castle_id);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return rc == SQLITE_DONE ? DB_OK : DB_ERR;
}

int db_log_add(int user_id, const char *action, const char *detail) {
    if (!action) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    const char *sql = "INSERT INTO logs(user_id, action, detail) VALUES(?, ?, ?);";
    sqlite3_stmt *stmt = NULL;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    sqlite3_bind_int(stmt, 1, user_id);
    sqlite3_bind_text(stmt, 2, action, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, detail ? detail : "", -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&g_db_mutex);
    return rc == SQLITE_DONE ? DB_OK : DB_ERR;
}
