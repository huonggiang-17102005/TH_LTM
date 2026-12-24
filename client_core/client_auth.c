#include "client_auth.h"
#include "../common/protocol_auth.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_req_seq = 1;

static void next_req_id(char *out, size_t out_sz) {
    snprintf(out, out_sz, "a%d", g_req_seq++);
}

/* Kiem tra tham so khong chua ky tu pha vo giao thuc */
static int is_safe_field(const char *s) {
    if (!s || s[0] == '\0') return 0;
    for (const char *p = s; *p; p++) {
        if (*p == '|' || *p == '\r' || *p == '\n') return 0;
    }
    return 1;
}

int client_auth_send_register(int sock_fd, const char *req_id,
                              const char *username, const char *password,
                              const char *avatar_id) {
    if (!req_id || !is_safe_field(username) || !is_safe_field(password)) return -1;
    const char *av = (avatar_id && is_safe_field(avatar_id)) ? avatar_id : "creature_slime";

    char buf[512];
    snprintf(buf, sizeof(buf), "%s|%s|%s|%s|%s\n",
             CMD_AUTH_REGISTER, req_id, username, password, av);
    return client_send_line(sock_fd, buf);
}

int client_auth_send_login(int sock_fd, const char *req_id,
                           const char *username, const char *password) {
    if (!req_id || !is_safe_field(username) || !is_safe_field(password)) return -1;

    char buf[512];
    snprintf(buf, sizeof(buf), "%s|%s|%s|%s\n",
             CMD_AUTH_LOGIN, req_id, username, password);
    return client_send_line(sock_fd, buf);
}

int client_auth_send_logout(int sock_fd, const char *req_id) {
    if (!req_id) return -1;
    char buf[128];
    snprintf(buf, sizeof(buf), "%s|%s\n", CMD_AUTH_LOGOUT, req_id);
    return client_send_line(sock_fd, buf);
}

int client_auth_parse_reply(const char *line, const char *req_id, ClientAuthResult *out) {
    if (!line || !req_id || !out) return -1;

    char copy[PROTO_MAX_LINE];
    snprintf(copy, sizeof(copy), "%s", line);

    char *f[8];
    int n = 0;
    char *p = copy;
    while (p && n < 8) {
        f[n++] = p;
        char *sep = strchr(p, '|');
        if (!sep) break;
        *sep = '\0';
        p = sep + 1;
    }

    if (n < 2 || strcmp(f[1], req_id) != 0) return -1;

    memset(out, 0, sizeof(*out));

    if (strcmp(f[0], "OK") == 0) {
        out->ok = 1;
        if (n >= 3) out->user_id = atoi(f[2]);
        if (n >= 4) snprintf(out->username, sizeof(out->username), "%s", f[3]);
        if (n >= 5) snprintf(out->avatar_id, sizeof(out->avatar_id), "%s", f[4]);
        return 0;
    }

    if (strcmp(f[0], "ERR") == 0) {
        out->ok = 0;
        if (n >= 3) snprintf(out->err_code, sizeof(out->err_code), "%s", f[2]);
        if (n >= 4) snprintf(out->err_msg, sizeof(out->err_msg), "%s", f[3]);
        return 0;
    }

    return -1;
}

static int wait_reply(int sock_fd, ClientRecvBuf *rb, const char *req_id, ClientAuthResult *out) {
    char line[PROTO_MAX_LINE];
    for (;;) {
        int rc = recv_line(sock_fd, rb, line, sizeof(line));
        if (rc <= 0) return -1;
        if (strncmp(line, "PUSH_", 5) == 0) continue;
        if (client_auth_parse_reply(line, req_id, out) == 0) return 0;
    }
}

int client_auth_register(int sock_fd, ClientRecvBuf *rb,
                         const char *username, const char *password,
                         const char *avatar_id, ClientAuthResult *out) {
    if (!rb || !out) return -1;
    char req_id[16];
    next_req_id(req_id, sizeof(req_id));
    if (client_auth_send_register(sock_fd, req_id, username, password, avatar_id) != 0) return -1;
    return wait_reply(sock_fd, rb, req_id, out);
}

int client_auth_login(int sock_fd, ClientRecvBuf *rb,
                      const char *username, const char *password,
                      ClientAuthResult *out) {
    if (!rb || !out) return -1;
    char req_id[16];
    next_req_id(req_id, sizeof(req_id));
    if (client_auth_send_login(sock_fd, req_id, username, password) != 0) return -1;
    return wait_reply(sock_fd, rb, req_id, out);
}

int client_auth_logout(int sock_fd, ClientRecvBuf *rb, ClientAuthResult *out) {
    if (!rb || !out) return -1;
    char req_id[16];
    next_req_id(req_id, sizeof(req_id));
    if (client_auth_send_logout(sock_fd, req_id) != 0) return -1;
    return wait_reply(sock_fd, rb, req_id, out);
}
