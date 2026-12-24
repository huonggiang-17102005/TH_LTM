#include "../roster.h"
#include "../db/db.h"

int roster_find_user(const char *name) {
    DbUser user;
    return db_user_find_by_username(name, &user) == DB_OK ? user.id : 0;
}

const char *roster_user_name(int id) {
    static _Thread_local DbUser user;
    return db_user_find_by_id(id, &user) == DB_OK ? user.username : "";
}

int roster_team_of(int id) {
    DbTeam team;
    return db_team_get_by_user(id, &team) == DB_OK ? team.id : 0;
}

int roster_is_leader(int id) {
    DbTeam team;
    return db_team_get_by_user(id, &team) == DB_OK && team.leader_id == id;
}

int roster_team_exists(int id) {
    DbTeam team;
    return db_team_get(id, &team) == DB_OK;
}

const char *roster_team_name(int id) {
    static _Thread_local DbTeam team;
    return db_team_get(id, &team) == DB_OK ? team.name : "";
}

int roster_team_members(int team, int *users, int capacity) {
    DbTeamMember members[DB_MAX_TEAM_MEMBERS];
    int count;
    if (capacity > DB_MAX_TEAM_MEMBERS) capacity = DB_MAX_TEAM_MEMBERS;
    if (db_team_list_members(team, members, capacity, &count) != DB_OK) return 0;
    for (int i = 0; i < count; ++i) users[i] = members[i].user_id;
    return count;
}

int roster_member_count(int id) {
    int users[DB_MAX_TEAM_MEMBERS];
    return roster_team_members(id, users, DB_MAX_TEAM_MEMBERS);
}

int roster_add_member(int team_id, int user_id) {
    DbTeam team;
    if (db_team_get(team_id, &team) != DB_OK) return 0;
    int request_id;
    int result = db_join_request_create(team_id, user_id, &request_id);
    if (result == DB_ERR_EXISTS) {
        DbJoinRequest requests[MAX_USERS];
        int count;
        if (db_join_request_list_by_team(team_id, requests, MAX_USERS, &count) != DB_OK)
            return 0;
        for (int i = 0; i < count; ++i)
            if (requests[i].user_id == user_id)
                return db_join_request_approve(requests[i].id, team.leader_id) == DB_OK;
    }
    return result == DB_OK && db_join_request_approve(request_id, team.leader_id) == DB_OK;
}
