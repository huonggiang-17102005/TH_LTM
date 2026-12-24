#include "client_team.h"
#include "../common/protocol_team.h"

#include <stdio.h>
#include <string.h>

static ClientSendLineFn g_client_send = NULL;

void client_team_set_send_fn(ClientSendLineFn fn) {
    g_client_send = fn;
}

static int send_cmd(int sock_fd, const char *line) {
    if (!g_client_send || !line) return -1;
    return g_client_send(sock_fd, line);
}

int client_team_create(int sock_fd, const char *req_id, const char *team_name, const char *avatar_id) {
    char buf[256];
    snprintf(buf, sizeof(buf), "%s|%s|%s|%s\n",
             CMD_TEAM_CREATE, req_id, team_name ? team_name : "",
             avatar_id ? avatar_id : "creature_knight");
    return send_cmd(sock_fd, buf);
}

int client_team_delete(int sock_fd, const char *req_id, int team_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s|%d\n", CMD_TEAM_DELETE, req_id, team_id);
    return send_cmd(sock_fd, buf);
}

int client_team_list(int sock_fd, const char *req_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s\n", CMD_TEAM_LIST, req_id);
    return send_cmd(sock_fd, buf);
}

int client_team_members(int sock_fd, const char *req_id, int team_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s|%d\n", CMD_TEAM_MEMBERS, req_id, team_id);
    return send_cmd(sock_fd, buf);
}

int client_team_join_request(int sock_fd, const char *req_id, int team_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s|%d\n", CMD_TEAM_JOIN_REQ, req_id, team_id);
    return send_cmd(sock_fd, buf);
}

int client_team_requests(int sock_fd, const char *req_id, int team_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s|%d\n", CMD_TEAM_REQUESTS, req_id, team_id);
    return send_cmd(sock_fd, buf);
}

int client_team_approve(int sock_fd, const char *req_id, int join_req_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s|%d\n", CMD_TEAM_JOIN_APPROVE, req_id, join_req_id);
    return send_cmd(sock_fd, buf);
}

int client_team_reject(int sock_fd, const char *req_id, int join_req_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s|%d\n", CMD_TEAM_JOIN_REJECT, req_id, join_req_id);
    return send_cmd(sock_fd, buf);
}

int client_team_leave(int sock_fd, const char *req_id, int team_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s|%d\n", CMD_TEAM_LEAVE, req_id, team_id);
    return send_cmd(sock_fd, buf);
}

int client_team_kick(int sock_fd, const char *req_id, int team_id, int target_user_id) {
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s|%d|%d\n", CMD_TEAM_KICK, req_id, team_id, target_user_id);
    return send_cmd(sock_fd, buf);
}

int client_team_is_push(const char *line) {
    if (!line) return 0;
    return strncmp(line, PUSH_JOIN_REQ "|", strlen(PUSH_JOIN_REQ) + 1) == 0 ||
           strncmp(line, PUSH_TEAM_UPDATE "|", strlen(PUSH_TEAM_UPDATE) + 1) == 0 ||
           strncmp(line, PUSH_KICKED "|", strlen(PUSH_KICKED) + 1) == 0;
}
