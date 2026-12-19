#include "dispatcher.h"
#include "auth.h"
#include "line_io.h"
#include "logger.h"
#include "team.h"
#include "../../common/protocol_auth.h"

#include <stdio.h>
#include <string.h>

int server_is_public_command(const char *cmd) {
    if (!cmd) return 0;
    return strcmp(cmd, CMD_PING) == 0 ||
           strcmp(cmd, CMD_AUTH_REGISTER) == 0 ||
           strcmp(cmd, CMD_AUTH_LOGIN) == 0;
}

void server_dispatch_line(ClientConn *client, const char *raw_line) {
    if (!client || !raw_line) return;

    char copy[PROTO_MAX_LINE];
    snprintf(copy, sizeof(copy), "%s", raw_line);

    ProtoMsg msg;
    if (proto_parse_line(copy, &msg) != 0) {
        LOG_WARN(client->user_id, "BAD_FORMAT", "Sai dinh dang dong lenh tu fd=%d", client->fd);
        net_send_line(client->fd, "ERR|0|ERR_BAD_ARGS|Sai dinh dang lenh\n");
        return;
    }

    char reply[PROTO_MAX_LINE];

    /* 1. Cac lenh cong khai (khong yeu cau dang nhap truoc) */
    if (strcmp(msg.cmd, CMD_PING) == 0) {
        snprintf(reply, sizeof(reply), "OK|%s|PONG\n", msg.req_id);
        net_send_line(client->fd, reply);
        return;
    }

    if (auth_handle_register(client, &msg, reply, (int)sizeof(reply)) ||
        auth_handle_login(client, &msg, reply, (int)sizeof(reply))) {
        net_send_line(client->fd, reply);
        return;
    }

    /* 2. Kiem soat quyen truy cap truoc moi lenh nghiep vu */
    if (client->user_id <= 0) {
        LOG_WARN(0, "ACCESS_DENIED", "Chan lenh '%s' tu %s:%d (fd=%d) vi chua dang nhap",
                 msg.cmd, client->ip[0] ? client->ip : "local", client->port, client->fd);
        snprintf(reply, sizeof(reply), "ERR|%s|%s|Chua dang nhap\n",
                 msg.req_id, ERR_UNAUTHORIZED);
        net_send_line(client->fd, reply);
        return;
    }

    /* 3. Cac lenh yeu cau phien da xac thuc */
    if (auth_handle_logout(client, &msg, reply, (int)sizeof(reply))) {
        net_send_line(client->fd, reply);
        return;
    }

    /* Phan he B: Quan ly doi choi (TEAM_*) */
    if (team_handle_command(client->user_id, raw_line, reply, (int)sizeof(reply))) {
        net_send_line(client->fd, reply);
        return;
    }

    /* Diem mo rong cho Phan he C (MAP_*, RES_*) va Phan he D (CRAFT_*, CASTLE_*) */

    LOG_WARN(client->user_id, "UNKNOWN_CMD", "Lenh khong ho tro: %s", msg.cmd);
    snprintf(reply, sizeof(reply), "ERR|%s|%s|Lenh khong ho tro: %s\n",
             msg.req_id, ERR_UNKNOWN_CMD, msg.cmd);
    net_send_line(client->fd, reply);
}
