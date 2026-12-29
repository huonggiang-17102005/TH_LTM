#include "team.h"
#include "../db/db.h"
#include "../../common/protocol_team.h"
#include "../../common/protocol_auth.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static TeamSendFn g_send_fn = NULL;

void team_set_send_fn(TeamSendFn send_fn) {
    g_send_fn = send_fn;
}

static void push_to_user(int user_id, const char *msg) {
    if (g_send_fn && user_id > 0 && msg) {
        g_send_fn(user_id, msg);
    }
}

static const char *db_err_to_code(int rc) {
    switch (rc) {
        case DB_ERR_NOT_FOUND: return ERR_TEAM_NOT_FOUND;
        case DB_ERR_EXISTS:    return ERR_TEAM_EXISTS;
        case DB_ERR_FULL:      return ERR_TEAM_FULL;
        case DB_ERR_FORBIDDEN: return ERR_FORBIDDEN;
        default:               return ERR_INTERNAL;
    }
}

static int has_proto_delim(const char *s) {
    if (!s) return 0;
    for (; *s; s++) {
        if (*s == '|' || *s == ':' || *s == '\r' || *s == '\n') return 1;
    }
    return 0;
}

static int is_team_command(const char *cmd) {
    return strcmp(cmd, CMD_TEAM_CREATE) == 0 ||
           strcmp(cmd, CMD_TEAM_DELETE) == 0 ||
           strcmp(cmd, CMD_TEAM_LIST) == 0 ||
           strcmp(cmd, CMD_TEAM_MEMBERS) == 0 ||
           strcmp(cmd, CMD_TEAM_JOIN_REQ) == 0 ||
           strcmp(cmd, CMD_TEAM_REQUESTS) == 0 ||
           strcmp(cmd, CMD_TEAM_JOIN_APPROVE) == 0 ||
           strcmp(cmd, CMD_TEAM_JOIN_REJECT) == 0 ||
           strcmp(cmd, CMD_TEAM_LEAVE) == 0 ||
           strcmp(cmd, CMD_TEAM_KICK) == 0;
}

static int split_fields(char *buf, char *fields[], int max_fields) {
    int n = 0;
    char *p = buf;
    while (p && n < max_fields) {
        fields[n++] = p;
        char *sep = strchr(p, '|');
        if (!sep) break;
        *sep = '\0';
        p = sep + 1;
    }
    return n;
}

int team_handle_command(int user_id, const char *line, char *out_reply, int out_sz) {
    if (!line || !out_reply || out_sz <= 0) return 0;

    char copy[1024];
    snprintf(copy, sizeof(copy), "%s", line);
    size_t len = strlen(copy);
    while (len > 0 && (copy[len - 1] == '\n' || copy[len - 1] == '\r')) {
        copy[--len] = '\0';
    }

    char *f[8];
    int nf = split_fields(copy, f, 8);
    if (nf < 2) return 0;

    const char *cmd = f[0];
    const char *req_id = f[1];

    /* Defense-in-depth: tu choi moi lenh TEAM_* neu chua xac thuc user_id */
    if (user_id <= 0) {
        if (is_team_command(cmd)) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Chua dang nhap\n", req_id, ERR_UNAUTHORIZED);
            return 1;
        }
        return 0;
    }

    if (strcmp(cmd, CMD_TEAM_CREATE) == 0) {
        if (nf < 3 || f[2][0] == '\0') {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu ten doi\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        const char *avatar = (nf >= 4 && f[3][0] != '\0') ? f[3] : "creature_knight";
        if (strlen(f[2]) > 63 || strlen(avatar) > 63 ||
            has_proto_delim(f[2]) || has_proto_delim(avatar)) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Ten doi hoac avatar chua ky tu khong hop le\n",
                     req_id, ERR_BAD_ARGS);
            return 1;
        }
        int team_id = 0;
        int rc = db_team_create(f[2], user_id, avatar, &team_id);
        if (rc != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong the tao doi\n", req_id, db_err_to_code(rc));
            return 1;
        }
        db_log_add(user_id, "TEAM_CREATE", f[2]);
        snprintf(out_reply, out_sz, "OK|%s|%d|%s|%s\n", req_id, team_id, f[2], avatar);
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_DELETE) == 0) {
        if (nf < 3) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu team_id\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        int team_id = atoi(f[2]);
        DbTeamMember members[DB_MAX_TEAM_MEMBERS];
        int m_cnt = 0;
        db_team_list_members(team_id, members, DB_MAX_TEAM_MEMBERS, &m_cnt);

        int rc = db_team_delete(team_id, user_id);
        if (rc != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong the xoa doi\n", req_id, db_err_to_code(rc));
            return 1;
        }
        for (int i = 0; i < m_cnt; i++) {
            if (members[i].user_id != user_id) {
                char push[128];
                snprintf(push, sizeof(push), "%s|0|%d|deleted\n", PUSH_TEAM_UPDATE, team_id);
                push_to_user(members[i].user_id, push);
            }
        }
        db_log_add(user_id, "TEAM_DELETE", f[2]);
        snprintf(out_reply, out_sz, "OK|%s|%d\n", req_id, team_id);
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_LIST) == 0) {
        DbTeam teams[64];
        int count = 0;
        if (db_team_list(teams, 64, &count) != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Loi truy van\n", req_id, ERR_INTERNAL);
            return 1;
        }
        int pos = snprintf(out_reply, out_sz, "OK|%s|%d", req_id, count);
        if (pos < 0 || pos >= out_sz) pos = out_sz - 1;
        for (int i = 0; i < count && pos < out_sz - 128; i++) {
            int w = snprintf(out_reply + pos, out_sz - pos, "|%d:%s:%d:%s:%d",
                             teams[i].id, teams[i].name, teams[i].leader_id,
                             teams[i].avatar_id, teams[i].member_count);
            if (w < 0 || w >= out_sz - pos) { pos = out_sz - 1; break; }
            pos += w;
        }
        snprintf(out_reply + pos, out_sz - pos, "\n");
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_MEMBERS) == 0) {
        if (nf < 3) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu team_id\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        int team_id = atoi(f[2]);
        DbTeamMember members[DB_MAX_TEAM_MEMBERS];
        int count = 0;
        int rc = db_team_list_members(team_id, members, DB_MAX_TEAM_MEMBERS, &count);
        if (rc != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong tim thay doi\n", req_id, db_err_to_code(rc));
            return 1;
        }
        int pos = snprintf(out_reply, out_sz, "OK|%s|%d", req_id, count);
        if (pos < 0 || pos >= out_sz) pos = out_sz - 1;
        for (int i = 0; i < count && pos < out_sz - 128; i++) {
            int w = snprintf(out_reply + pos, out_sz - pos, "|%d:%s:%s:%d",
                             members[i].user_id, members[i].username,
                             members[i].avatar_id, members[i].is_leader);
            if (w < 0 || w >= out_sz - pos) { pos = out_sz - 1; break; }
            pos += w;
        }
        snprintf(out_reply + pos, out_sz - pos, "\n");
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_JOIN_REQ) == 0) {
        if (nf < 3) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu team_id\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        int team_id = atoi(f[2]);
        int join_req_id = 0;
        int rc = db_join_request_create(team_id, user_id, &join_req_id);
        if (rc != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong the gui yeu cau\n", req_id, db_err_to_code(rc));
            return 1;
        }
        DbTeam team;
        DbUser requester;
        if (db_team_get(team_id, &team) == DB_OK && db_user_find_by_id(user_id, &requester) == DB_OK) {
            char push[256];
            snprintf(push, sizeof(push), "%s|0|%d|%d|%d|%s|%s\n",
                     PUSH_JOIN_REQ, join_req_id, team_id, user_id,
                     requester.username, requester.avatar_id);
            push_to_user(team.leader_id, push);
        }
        db_log_add(user_id, "TEAM_JOIN_REQ", f[2]);
        snprintf(out_reply, out_sz, "OK|%s|%d\n", req_id, join_req_id);
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_REQUESTS) == 0) {
        if (nf < 3) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu team_id\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        int team_id = atoi(f[2]);
        DbTeam team;
        if (db_team_get(team_id, &team) != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong tim thay doi\n", req_id, ERR_TEAM_NOT_FOUND);
            return 1;
        }
        if (team.leader_id != user_id) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Chi doi truong moi xem duoc\n", req_id, ERR_FORBIDDEN);
            return 1;
        }
        DbJoinRequest reqs[32];
        int count = 0;
        db_join_request_list_by_team(team_id, reqs, 32, &count);
        int pos = snprintf(out_reply, out_sz, "OK|%s|%d", req_id, count);
        if (pos < 0 || pos >= out_sz) pos = out_sz - 1;
        for (int i = 0; i < count && pos < out_sz - 128; i++) {
            int w = snprintf(out_reply + pos, out_sz - pos, "|%d:%d:%s:%s",
                             reqs[i].id, reqs[i].user_id, reqs[i].username, reqs[i].avatar_id);
            if (w < 0 || w >= out_sz - pos) { pos = out_sz - 1; break; }
            pos += w;
        }
        snprintf(out_reply + pos, out_sz - pos, "\n");
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_JOIN_APPROVE) == 0) {
        if (nf < 3) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu join_req_id\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        int join_req_id = atoi(f[2]);
        DbJoinRequest req;
        if (db_join_request_get(join_req_id, &req) != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong tim thay yeu cau\n", req_id, ERR_TEAM_NOT_FOUND);
            return 1;
        }
        int rc = db_join_request_approve(join_req_id, user_id);
        if (rc != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong the phe duyet\n", req_id, db_err_to_code(rc));
            return 1;
        }
        char push[128];
        snprintf(push, sizeof(push), "%s|0|%d|approved\n", PUSH_TEAM_UPDATE, req.team_id);
        push_to_user(req.user_id, push);
        db_log_add(user_id, "TEAM_JOIN_APPROVE", f[2]);
        snprintf(out_reply, out_sz, "OK|%s|%d\n", req_id, req.team_id);
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_JOIN_REJECT) == 0) {
        if (nf < 3) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu join_req_id\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        int join_req_id = atoi(f[2]);
        DbJoinRequest req;
        if (db_join_request_get(join_req_id, &req) != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong tim thay yeu cau\n", req_id, ERR_TEAM_NOT_FOUND);
            return 1;
        }
        int rc = db_join_request_reject(join_req_id, user_id);
        if (rc != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong the tu choi\n", req_id, db_err_to_code(rc));
            return 1;
        }
        char push[128];
        snprintf(push, sizeof(push), "%s|0|%d|rejected\n", PUSH_TEAM_UPDATE, req.team_id);
        push_to_user(req.user_id, push);
        db_log_add(user_id, "TEAM_JOIN_REJECT", f[2]);
        snprintf(out_reply, out_sz, "OK|%s|%d\n", req_id, join_req_id);
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_LEAVE) == 0) {
        if (nf < 3) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu team_id\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        int team_id = atoi(f[2]);
        int rc = db_team_leave(team_id, user_id);
        if (rc != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong the roi doi\n", req_id, db_err_to_code(rc));
            return 1;
        }
        DbTeam team;
        if (db_team_get(team_id, &team) == DB_OK) {
            char push[128];
            snprintf(push, sizeof(push), "%s|0|%d|member_left\n", PUSH_TEAM_UPDATE, team_id);
            push_to_user(team.leader_id, push);
        }
        db_log_add(user_id, "TEAM_LEAVE", f[2]);
        snprintf(out_reply, out_sz, "OK|%s|%d\n", req_id, team_id);
        return 1;
    }

    if (strcmp(cmd, CMD_TEAM_KICK) == 0) {
        if (nf < 4) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu team_id hoac target_user_id\n", req_id, ERR_BAD_ARGS);
            return 1;
        }
        int team_id = atoi(f[2]);
        int target_id = atoi(f[3]);
        int rc = db_team_kick_member(team_id, user_id, target_id);
        if (rc != DB_OK) {
            snprintf(out_reply, out_sz, "ERR|%s|%s|Khong the xoa thanh vien\n", req_id, db_err_to_code(rc));
            return 1;
        }
        char push[128];
        snprintf(push, sizeof(push), "%s|0|%d\n", PUSH_KICKED, team_id);
        push_to_user(target_id, push);
        db_log_add(user_id, "TEAM_KICK", f[3]);
        snprintf(out_reply, out_sz, "OK|%s|%d\n", req_id, target_id);
        return 1;
    }

    return 0;
}
