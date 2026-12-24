#ifndef DB_H
#define DB_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DB_OK 0
#define DB_ERR -1
#define DB_ERR_NOT_FOUND -2
#define DB_ERR_EXISTS -3
#define DB_ERR_FULL -4
#define DB_ERR_FORBIDDEN -5

#define DB_MAX_NAME 64
#define DB_MAX_HASH 128
#define DB_MAX_TEAM_MEMBERS 3

typedef struct {
    int id;
    char username[DB_MAX_NAME];
    char password_hash[DB_MAX_HASH];
    char avatar_id[DB_MAX_NAME];
    int64_t created_at;
} DbUser;

typedef struct {
    int id;
    char name[DB_MAX_NAME];
    int leader_id;
    char avatar_id[DB_MAX_NAME];
    int wood;
    int stone;
    int iron;
    int gold;
    int match_id;
    int member_count;
    int64_t created_at;
} DbTeam;

typedef struct {
    int team_id;
    int user_id;
    char username[DB_MAX_NAME];
    char avatar_id[DB_MAX_NAME];
    int is_leader;
    int64_t joined_at;
} DbTeamMember;

typedef struct {
    int id;
    int team_id;
    char team_name[DB_MAX_NAME];
    int user_id;
    char username[DB_MAX_NAME];
    char avatar_id[DB_MAX_NAME];
    char status[16]; /* pending | approved | rejected */
    int64_t created_at;
} DbJoinRequest;

typedef struct {
    int id;
    char status[16]; /* waiting | active | finished */
    int64_t started_at;
    int64_t ends_at;
    int winner_team_id;
} DbMatch;

typedef struct {
    int id;
    int match_id;
    char name[DB_MAX_NAME];
    int x;
    int y;
    int owner_team_id;
    char defense_item[32];
    int def_value;
    int current_question_id;
} DbCastle;

/* Lifecycle & Transaction */
int db_init(const char *db_path);
void db_close(void);
int db_begin(void);
int db_commit(void);
int db_rollback(void);

/* User operations (A) */
int db_user_create(const char *username, const char *password_hash, const char *avatar_id, int *out_id);
int db_user_find_by_username(const char *username, DbUser *out_user);
int db_user_find_by_id(int user_id, DbUser *out_user);

/* Team operations (B) */
int db_team_create(const char *name, int leader_id, const char *avatar_id, int *out_team_id);
int db_team_delete(int team_id, int requester_id);
int db_team_get(int team_id, DbTeam *out_team);
int db_team_get_by_user(int user_id, DbTeam *out_team);
int db_team_list(DbTeam *out_teams, int max_count, int *out_count);
int db_team_list_members(int team_id, DbTeamMember *out_members, int max_count, int *out_count);
int db_team_leave(int team_id, int user_id);
int db_team_kick_member(int team_id, int leader_id, int target_user_id);

/* Join Request operations (B) */
int db_join_request_create(int team_id, int user_id, int *out_req_id);
int db_join_request_list_by_team(int team_id, DbJoinRequest *out_reqs, int max_count, int *out_count);
int db_join_request_get(int req_id, DbJoinRequest *out_req);
int db_join_request_approve(int req_id, int leader_id);
int db_join_request_reject(int req_id, int leader_id);

/* Resources & Match helpers (C & D) */
int db_team_update_resources(int team_id, int d_wood, int d_stone, int d_iron, int d_gold);
int db_inventory_add(int team_id, const char *item_type, const char *item_id, int delta_qty);
int db_castle_get(int castle_id, DbCastle *out_castle);
int db_castle_update_defense(int castle_id, const char *defense_item, int def_value);
int db_castle_set_owner(int castle_id, int new_owner_team_id, int next_question_id);

/* Audit log (A) */
int db_log_add(int user_id, const char *action, const char *detail);

#ifdef __cplusplus
}
#endif

#endif /* DB_H */
