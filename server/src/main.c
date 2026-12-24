#include "server_net.h"
#include "auth.h"
#include "dispatcher.h"
#include "line_io.h"
#include "logger.h"
#include "team.h"
#include "../db/db.h"
#include "../game.h"
#include "../../common/protocol_auth.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef USE_SQLITE
#include <sqlite3.h>

static int ensure_sqlite_schema(const char *db_path, const char *schema_path) {
    FILE *f = fopen(schema_path, "rb");
    if (!f) return -1;

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(f);
        return -1;
    }

    char *sql = (char *)malloc((size_t)sz + 1);
    if (!sql) {
        fclose(f);
        return -1;
    }
    size_t read_n = fread(sql, 1, (size_t)sz, f);
    sql[read_n] = '\0';
    fclose(f);

    sqlite3 *conn = NULL;
    if (sqlite3_open(db_path, &conn) != SQLITE_OK) {
        free(sql);
        return -1;
    }

    char *err = NULL;
    int rc = sqlite3_exec(conn, sql, NULL, NULL, &err);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB] Loi nap schema: %s\n", err ? err : "unknown");
        sqlite3_free(err);
        sqlite3_close(conn);
        free(sql);
        return -1;
    }

    sqlite3_close(conn);
    free(sql);
    return 0;
}
#endif

static void handle_sigint(int sig) {
    (void)sig;
    server_stop();
}

static void on_client_disconnect(ClientConn *client) {
    auth_on_disconnect(client);
}

static void send_game_push(int user, const char *line) {
    const char *payload = strchr(line, '|');
    char framed[PROTO_MAX_LINE];
    snprintf(framed, sizeof framed, "PUSH_%.*s|0%s",
             (int)strcspn(line, "|\r\n"), line, payload ? payload : "\n");
    server_send_to_user(user, framed);
}

int main(int argc, char *argv[]) {
    int port = SERVER_DEFAULT_PORT;
    if (argc >= 2) {
        int parsed = atoi(argv[1]);
        if (parsed > 0 && parsed <= 65535) port = parsed;
    }

    const char *db_path = (argc >= 3) ? argv[2] : "quiz_castle.db";

    signal(SIGINT, handle_sigint);
    signal(SIGTERM, handle_sigint);

    if (server_net_startup() != 0) {
        fprintf(stderr, "[SERVER] Khong khoi tao duoc tang mang\n");
        return 1;
    }

    logger_init("quiz_castle.log");

#ifdef USE_SQLITE
    if (ensure_sqlite_schema(db_path, "server/db/schema.sql") != 0) {
        LOG_WARN(0, "DB_SCHEMA", "Khong tim thay hoac khong nap duoc server/db/schema.sql");
    }
#endif

    if (db_init(db_path) != DB_OK) {
        LOG_ERROR(0, "DB_INIT", "Khong mo duoc CSDL: %s", db_path);
        logger_close();
        server_net_cleanup();
        return 1;
    }

    team_set_send_fn(server_send_to_user);
    game_init(send_game_push);
    server_set_tick(game_tick);
    server_set_handlers(server_dispatch_line, on_client_disconnect);

    int listen_fd = server_create_listener(port);
    if (listen_fd < 0) {
        LOG_ERROR(0, "LISTEN_ERR", "Khong mo duoc cong TCP %d", port);
        db_close();
        logger_close();
        server_net_cleanup();
        return 1;
    }

    LOG_INFO(0, "SERVER_START", "Quiz Castle Server dang lang nghe tai cong TCP %d (DB: %s)",
             port, db_path);

    server_run(listen_fd);

    LOG_INFO(0, "SERVER_STOP", "Server da dung an toan");
    server_close_socket(listen_fd);
    db_close();
    logger_close();
    server_net_cleanup();
    return 0;
}
