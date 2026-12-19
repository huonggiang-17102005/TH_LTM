#include "db.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_USERS 256
#define MAX_TEAMS 64
#define MAX_REQUESTS 256
#define MAX_CASTLES 16

typedef struct {
    int team_id;
    int user_id;
    int64_t joined_at;
} StubMembership;

static pthread_mutex_t g_db_mutex = PTHREAD_MUTEX_INITIALIZER;
static DbUser g_users[MAX_USERS];
static int g_user_count = 0;
static int g_next_user_id = 1;

static DbTeam g_teams[MAX_TEAMS];
static int g_team_count = 0;
static int g_next_team_id = 1;

static StubMembership g_members[MAX_USERS];
static int g_member_count = 0;

static DbJoinRequest g_reqs[MAX_REQUESTS];
static int g_req_count = 0;
static int g_next_req_id = 1;

static DbCastle g_castles[MAX_CASTLES];
static int g_castle_count = 0;

static void safe_copy(char *dst, size_t dst_sz, const char *src) {
    if (!dst || dst_sz == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, dst_sz, "%s", src);
}

static int find_user_idx(int user_id) {
    for (int i = 0; i < g_user_count; i++) {
        if (g_users[i].id == user_id) return i;
    }
    return -1;
}

static int find_team_idx(int team_id) {
    for (int i = 0; i < g_team_count; i++) {
        if (g_teams[i].id == team_id) return i;
    }
    return -1;
}

static int count_team_members_locked(int team_id) {
    int cnt = 0;
    for (int i = 0; i < g_member_count; i++) {
        if (g_members[i].team_id == team_id) cnt++;
    }
    return cnt;
}

static int find_user_team_locked(int user_id) {
    for (int i = 0; i < g_member_count; i++) {
        if (g_members[i].user_id == user_id) return g_members[i].team_id;
    }
    return -1;
}

int db_init(const char *db_path) {
    (void)db_path;
    pthread_mutex_lock(&g_db_mutex);
    g_user_count = 0;
    g_team_count = 0;
    g_member_count = 0;
    g_req_count = 0;
    g_castle_count = 0;
    g_next_user_id = 1;
    g_next_team_id = 1;
    g_next_req_id = 1;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

void db_close(void) {
    /* RAM stub has nothing to close */
}

int db_begin(void) { return DB_OK; }
int db_commit(void) { return DB_OK; }
int db_rollback(void) { return DB_OK; }

int db_user_create(const char *username, const char *password_hash, const char *avatar_id, int *out_id) {
    if (!username || !password_hash) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    for (int i = 0; i < g_user_count; i++) {
        if (strcmp(g_users[i].username, username) == 0) {
            pthread_mutex_unlock(&g_db_mutex);
            return DB_ERR_EXISTS;
        }
    }
    if (g_user_count >= MAX_USERS) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FULL;
    }
    DbUser *u = &g_users[g_user_count++];
    memset(u, 0, sizeof(*u));
    u->id = g_next_user_id++;
    safe_copy(u->username, sizeof(u->username), username);
    safe_copy(u->password_hash, sizeof(u->password_hash), password_hash);
    safe_copy(u->avatar_id, sizeof(u->avatar_id), avatar_id ? avatar_id : "creature_slime");
    u->created_at = (int64_t)time(NULL);
    if (out_id) *out_id = u->id;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_user_find_by_username(const char *username, DbUser *out_user) {
    if (!username || !out_user) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    for (int i = 0; i < g_user_count; i++) {
        if (strcmp(g_users[i].username, username) == 0) {
            *out_user = g_users[i];
            pthread_mutex_unlock(&g_db_mutex);
            return DB_OK;
        }
    }
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_user_find_by_id(int user_id, DbUser *out_user) {
    if (!out_user) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    int idx = find_user_idx(user_id);
    if (idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    *out_user = g_users[idx];
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_create(const char *name, int leader_id, const char *avatar_id, int *out_team_id) {
    if (!name || name[0] == '\0') return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);

    if (find_user_idx(leader_id) < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    if (find_user_team_locked(leader_id) > 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_EXISTS;
    }
    for (int i = 0; i < g_team_count; i++) {
        if (strcmp(g_teams[i].name, name) == 0) {
            pthread_mutex_unlock(&g_db_mutex);
            return DB_ERR_EXISTS;
        }
    }
    if (g_team_count >= MAX_TEAMS || g_member_count >= MAX_USERS) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FULL;
    }

    DbTeam *t = &g_teams[g_team_count++];
    memset(t, 0, sizeof(*t));
    t->id = g_next_team_id++;
    safe_copy(t->name, sizeof(t->name), name);
    t->leader_id = leader_id;
    safe_copy(t->avatar_id, sizeof(t->avatar_id), avatar_id ? avatar_id : "creature_knight");
    t->member_count = 1;
    t->created_at = (int64_t)time(NULL);

    g_members[g_member_count++] = (StubMembership){
        .team_id = t->id,
        .user_id = leader_id,
        .joined_at = t->created_at,
    };

    if (out_team_id) *out_team_id = t->id;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_delete(int team_id, int requester_id) {
    pthread_mutex_lock(&g_db_mutex);
    int idx = find_team_idx(team_id);
    if (idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    if (g_teams[idx].leader_id != requester_id) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN;
    }

    for (int i = 0; i < g_member_count; ) {
        if (g_members[i].team_id == team_id) {
            g_members[i] = g_members[--g_member_count];
        } else {
            i++;
        }
    }
    for (int i = 0; i < g_req_count; ) {
        if (g_reqs[i].team_id == team_id) {
            g_reqs[i] = g_reqs[--g_req_count];
        } else {
            i++;
        }
    }
    g_teams[idx] = g_teams[--g_team_count];
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_get(int team_id, DbTeam *out_team) {
    if (!out_team) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    int idx = find_team_idx(team_id);
    if (idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    *out_team = g_teams[idx];
    out_team->member_count = count_team_members_locked(team_id);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_get_by_user(int user_id, DbTeam *out_team) {
    if (!out_team) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    int team_id = find_user_team_locked(user_id);
    if (team_id < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    int idx = find_team_idx(team_id);
    if (idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    *out_team = g_teams[idx];
    out_team->member_count = count_team_members_locked(team_id);
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_list(DbTeam *out_teams, int max_count, int *out_count) {
    if (!out_teams || !out_count || max_count <= 0) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    int n = g_team_count < max_count ? g_team_count : max_count;
    for (int i = 0; i < n; i++) {
        out_teams[i] = g_teams[i];
        out_teams[i].member_count = count_team_members_locked(g_teams[i].id);
    }
    *out_count = n;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_list_members(int team_id, DbTeamMember *out_members, int max_count, int *out_count) {
    if (!out_members || !out_count || max_count <= 0) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    int t_idx = find_team_idx(team_id);
    if (t_idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    int leader_id = g_teams[t_idx].leader_id;
    int cnt = 0;
    for (int i = 0; i < g_member_count && cnt < max_count; i++) {
        if (g_members[i].team_id == team_id) {
            int u_idx = find_user_idx(g_members[i].user_id);
            if (u_idx >= 0) {
                DbTeamMember *m = &out_members[cnt++];
                m->team_id = team_id;
                m->user_id = g_users[u_idx].id;
                safe_copy(m->username, sizeof(m->username), g_users[u_idx].username);
                safe_copy(m->avatar_id, sizeof(m->avatar_id), g_users[u_idx].avatar_id);
                m->is_leader = (m->user_id == leader_id) ? 1 : 0;
                m->joined_at = g_members[i].joined_at;
            }
        }
    }
    *out_count = cnt;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_leave(int team_id, int user_id) {
    pthread_mutex_lock(&g_db_mutex);
    int t_idx = find_team_idx(team_id);
    if (t_idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    if (g_teams[t_idx].leader_id == user_id) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN; /* Đội trưởng phải xóa đội hoặc chuyển quyền */
    }
    for (int i = 0; i < g_member_count; i++) {
        if (g_members[i].team_id == team_id && g_members[i].user_id == user_id) {
            g_members[i] = g_members[--g_member_count];
            pthread_mutex_unlock(&g_db_mutex);
            return DB_OK;
        }
    }
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_team_kick_member(int team_id, int leader_id, int target_user_id) {
    pthread_mutex_lock(&g_db_mutex);
    int t_idx = find_team_idx(team_id);
    if (t_idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    if (g_teams[t_idx].leader_id != leader_id || leader_id == target_user_id) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN;
    }
    for (int i = 0; i < g_member_count; i++) {
        if (g_members[i].team_id == team_id && g_members[i].user_id == target_user_id) {
            g_members[i] = g_members[--g_member_count];
            pthread_mutex_unlock(&g_db_mutex);
            return DB_OK;
        }
    }
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_join_request_create(int team_id, int user_id, int *out_req_id) {
    pthread_mutex_lock(&g_db_mutex);
    int t_idx = find_team_idx(team_id);
    int u_idx = find_user_idx(user_id);
    if (t_idx < 0 || u_idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    if (find_user_team_locked(user_id) > 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_EXISTS;
    }
    if (count_team_members_locked(team_id) >= DB_MAX_TEAM_MEMBERS) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FULL;
    }
    for (int i = 0; i < g_req_count; i++) {
        if (g_reqs[i].team_id == team_id && g_reqs[i].user_id == user_id &&
            strcmp(g_reqs[i].status, "pending") == 0) {
            pthread_mutex_unlock(&g_db_mutex);
            return DB_ERR_EXISTS;
        }
    }
    if (g_req_count >= MAX_REQUESTS) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FULL;
    }
    DbJoinRequest *r = &g_reqs[g_req_count++];
    memset(r, 0, sizeof(*r));
    r->id = g_next_req_id++;
    r->team_id = team_id;
    safe_copy(r->team_name, sizeof(r->team_name), g_teams[t_idx].name);
    r->user_id = user_id;
    safe_copy(r->username, sizeof(r->username), g_users[u_idx].username);
    safe_copy(r->avatar_id, sizeof(r->avatar_id), g_users[u_idx].avatar_id);
    safe_copy(r->status, sizeof(r->status), "pending");
    r->created_at = (int64_t)time(NULL);
    if (out_req_id) *out_req_id = r->id;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_join_request_list_by_team(int team_id, DbJoinRequest *out_reqs, int max_count, int *out_count) {
    if (!out_reqs || !out_count || max_count <= 0) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    int cnt = 0;
    for (int i = 0; i < g_req_count && cnt < max_count; i++) {
        if (g_reqs[i].team_id == team_id && strcmp(g_reqs[i].status, "pending") == 0) {
            out_reqs[cnt++] = g_reqs[i];
        }
    }
    *out_count = cnt;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_join_request_get(int req_id, DbJoinRequest *out_req) {
    if (!out_req) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    for (int i = 0; i < g_req_count; i++) {
        if (g_reqs[i].id == req_id) {
            *out_req = g_reqs[i];
            pthread_mutex_unlock(&g_db_mutex);
            return DB_OK;
        }
    }
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_join_request_approve(int req_id, int leader_id) {
    pthread_mutex_lock(&g_db_mutex);
    DbJoinRequest *r = NULL;
    for (int i = 0; i < g_req_count; i++) {
        if (g_reqs[i].id == req_id) {
            r = &g_reqs[i];
            break;
        }
    }
    if (!r || strcmp(r->status, "pending") != 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    int t_idx = find_team_idx(r->team_id);
    if (t_idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    if (g_teams[t_idx].leader_id != leader_id) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN;
    }
    if (find_user_team_locked(r->user_id) > 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_EXISTS;
    }
    if (count_team_members_locked(r->team_id) >= DB_MAX_TEAM_MEMBERS) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FULL;
    }
    g_members[g_member_count++] = (StubMembership){
        .team_id = r->team_id,
        .user_id = r->user_id,
        .joined_at = (int64_t)time(NULL),
    };
    safe_copy(r->status, sizeof(r->status), "approved");
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_join_request_reject(int req_id, int leader_id) {
    pthread_mutex_lock(&g_db_mutex);
    DbJoinRequest *r = NULL;
    for (int i = 0; i < g_req_count; i++) {
        if (g_reqs[i].id == req_id) {
            r = &g_reqs[i];
            break;
        }
    }
    if (!r || strcmp(r->status, "pending") != 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    int t_idx = find_team_idx(r->team_id);
    if (t_idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    if (g_teams[t_idx].leader_id != leader_id) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_FORBIDDEN;
    }
    safe_copy(r->status, sizeof(r->status), "rejected");
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_team_update_resources(int team_id, int d_wood, int d_stone, int d_iron, int d_gold) {
    pthread_mutex_lock(&g_db_mutex);
    int idx = find_team_idx(team_id);
    if (idx < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR_NOT_FOUND;
    }
    DbTeam *t = &g_teams[idx];
    if (t->wood + d_wood < 0 || t->stone + d_stone < 0 ||
        t->iron + d_iron < 0 || t->gold + d_gold < 0) {
        pthread_mutex_unlock(&g_db_mutex);
        return DB_ERR;
    }
    t->wood += d_wood;
    t->stone += d_stone;
    t->iron += d_iron;
    t->gold += d_gold;
    pthread_mutex_unlock(&g_db_mutex);
    return DB_OK;
}

int db_inventory_add(int team_id, const char *item_type, const char *item_id, int delta_qty) {
    (void)team_id; (void)item_type; (void)item_id; (void)delta_qty;
    return DB_OK;
}

int db_castle_get(int castle_id, DbCastle *out_castle) {
    if (!out_castle) return DB_ERR;
    pthread_mutex_lock(&g_db_mutex);
    for (int i = 0; i < g_castle_count; i++) {
        if (g_castles[i].id == castle_id) {
            *out_castle = g_castles[i];
            pthread_mutex_unlock(&g_db_mutex);
            return DB_OK;
        }
    }
    pthread_mutex_unlock(&g_db_mutex);
    return DB_ERR_NOT_FOUND;
}

int db_castle_update_defense(int castle_id, const char *defense_item, int def_value) {
    (void)castle_id; (void)defense_item; (void)def_value;
    return DB_OK;
}

int db_castle_set_owner(int castle_id, int new_owner_team_id, int next_question_id) {
    (void)castle_id; (void)new_owner_team_id; (void)next_question_id;
    return DB_OK;
}

int db_log_add(int user_id, const char *action, const char *detail) {
    (void)user_id; (void)action; (void)detail;
    return DB_OK;
}
