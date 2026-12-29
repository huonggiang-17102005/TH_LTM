#include "dispatcher.h"
#include "auth.h"
#include "line_io.h"
#include "logger.h"
#include "team.h"
#include "../game.h"
#include "../../common/castle_protocol.h"
#include "../../common/protocol_auth.h"

#include <stdio.h>
#include <string.h>

static void log_castle_command(int user_id, const char *cmd, const char *args,
                               const char *game_reply) {
    if (strcmp(cmd, CASTLE_EQUIP) != 0 &&
        strcmp(cmd, CASTLE_ATTACK) != 0 &&
        strcmp(cmd, CASTLE_CAPTURE) != 0) {
        return;
    }

    const char *params = (args && args[0] == '|') ? args + 1 : "";
    if (!strncmp(game_reply, "ERR|", 4)) {
        int err_len = (int)strcspn(game_reply + 4, "\r\n");
        LOG_WARN(user_id, cmd, "Thao tac that bai (args=%s, err=%.*s)",
                 params, err_len, game_reply + 4);
        return;
    }

    const char *payload = strchr(game_reply, '|');
    if (payload) {
        int pay_len = (int)strcspn(payload + 1, "\r\n");
        LOG_INFO(user_id, cmd, "Thao tac thanh cong (args=%s, result=%.*s)",
                 params, pay_len, payload + 1);
    } else {
        LOG_INFO(user_id, cmd, "Thao tac thanh cong (args=%s)", params);
    }
}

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

    char command[PROTO_MAX_LINE];
    char game_reply[LINE_CAP];
    const char *request_id = strchr(raw_line, '|');
    const char *args = request_id ? strchr(request_id + 1, '|') : NULL;
    snprintf(command, sizeof command, "%s%s", msg.cmd, args ? args : "");
    if (game_handle(client->user_id, command, game_reply, time(NULL))) {
        log_castle_command(client->user_id, msg.cmd, args, game_reply);
        if (!strncmp(msg.cmd, "DEMO_", 5)) {          /* lệnh demo: ghi log để biết trận bị can thiệp */
            LOG_INFO(client->user_id, msg.cmd, "Lenh demo (args=%s) -> %.*s",
                     (args && args[0] == '|') ? args + 1 : "",
                     (int)strcspn(game_reply, "\r\n"), game_reply);
        }
        const char *payload = strchr(game_reply, '|');
        if (!strncmp(game_reply, "ERR|", 4)) {
            const char *code = game_reply + 4;
            int length = (int)strcspn(code, "\r\n");
            const char *sep = memchr(code, '|', (size_t)length);
            if (sep) {
                int code_len = (int)(sep - code);
                int msg_len = length - code_len - 1;
                snprintf(reply, sizeof reply, "ERR|%s|%.*s|%.*s\n", msg.req_id,
                         code_len, code, msg_len, sep + 1);
            } else {
                snprintf(reply, sizeof reply, "ERR|%s|%.*s|%.*s\n", msg.req_id,
                         length, code, length, code);
            }
        } else {
            snprintf(reply, sizeof reply, "OK|%s%s", msg.req_id, payload ? payload : "\n");
        }
        net_send_line(client->fd, reply);
        return;
    }

    LOG_WARN(client->user_id, "UNKNOWN_CMD", "Lenh khong ho tro: %s", msg.cmd);
    snprintf(reply, sizeof(reply), "ERR|%s|%s|Lenh khong ho tro: %s\n",
             msg.req_id, ERR_UNKNOWN_CMD, msg.cmd);
    net_send_line(client->fd, reply);
}
