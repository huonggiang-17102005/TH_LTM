#include "roster.h"
#include <stdio.h>
#include <string.h>

/* BẢN GIẢ phần của B: nhớ người dùng và đội trong RAM. */

static char user_name[MAX_USERS + 1][NAME_CAP];   /* "" = chưa có người */
static int user_team[MAX_USERS + 1];              /* 0 = chưa có đội */
static int team_leader[MAX_TEAMS + 1];            /* 0 = đội chưa tồn tại */
static char team_name[MAX_TEAMS + 1][NAME_CAP];

static int valid_user(int user) { return user >= 1 && user <= MAX_USERS && user_name[user][0]; }

int roster_dev_add_user(int user, const char *name) {
    if (user < 1 || user > MAX_USERS) return 0;
    if (!user_name[user][0]) snprintf(user_name[user], NAME_CAP, "%s", name);
    return 1;
}

int roster_find_user(const char *name) {
    for (int u = 1; u <= MAX_USERS; u++)
        if (user_name[u][0] && strcmp(user_name[u], name) == 0) return u;
    return 0;
}

const char *roster_user_name(int user) { return valid_user(user) ? user_name[user] : ""; }
int roster_team_of(int user) { return valid_user(user) ? user_team[user] : 0; }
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

int roster_dev_create_team(int leader, const char *name) {
    if (!valid_user(leader) || user_team[leader]) return 0;
    for (int t = 1; t <= MAX_TEAMS; t++) {
        if (team_leader[t]) continue;
        team_leader[t] = leader;
        snprintf(team_name[t], NAME_CAP, "%s", name);
        user_team[leader] = t;
        return t;
    }
    return 0;
}