#include "../client_core/client_net.h"
#include "../client_core/client_team.h"
#include "../server/db/db.h"
#include "../server/src/auth.h"
#include "../server/src/dispatcher.h"
#include "../server/src/logger.h"
#include "../server/src/server_net.h"
#include "../server/src/team.h"

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static int g_listen_fd = -1;

static void *server_thread_fn(void *arg) {
    (void)arg;
    server_run(g_listen_fd);
    return NULL;
}

int main(void) {
    const int port = 19110;

    assert(server_net_startup() == 0);
    assert(client_net_startup() == 0);
    assert(db_init(NULL) == DB_OK);
    logger_init(NULL);
    team_set_send_fn(server_send_to_user);
    server_set_handlers(server_dispatch_line, auth_on_disconnect);

    g_listen_fd = server_create_listener(port);
    assert(g_listen_fd >= 0);

    pthread_t tid;
    assert(pthread_create(&tid, NULL, server_thread_fn, NULL) == 0);

    /* 1. Ket noi TCP bang Client Core */
    int fd = client_connect("127.0.0.1", port);
    assert(fd >= 0);

    /* Gan callback gui dong cho module client_team cua Nguoi B */
    client_team_set_send_fn(client_send_line);

    ClientRecvBuf rb;
    client_recv_buf_init(&rb);
    char line[PROTO_MAX_LINE];

    /* 2. Gui 1 lenh bang client_send_line va nhan bang recv_line */
    assert(client_send_line(fd, "PING|r1") == 0);
    assert(recv_line(fd, &rb, line, sizeof(line)) == 1);
    assert(strcmp(line, "OK|r1|PONG") == 0);

    /* 3. Gui 2 lenh dinh lien bang send_all va doc tung dong bang recv_line */
    const char *batch = "PING|r2\nPING|r3\n";
    assert(send_all(fd, batch, strlen(batch)) == 0);

    assert(recv_line(fd, &rb, line, sizeof(line)) == 1);
    assert(strcmp(line, "OK|r2|PONG") == 0);

    assert(recv_line(fd, &rb, line, sizeof(line)) == 1);
    assert(strcmp(line, "OK|r3|PONG") == 0);

    /* 4. Goi ham client_team_list cua Nguoi B khi chua dang nhap -> nhan ERR_UNAUTHORIZED */
    assert(client_team_list(fd, "r4") == 0);
    assert(recv_line(fd, &rb, line, sizeof(line)) == 1);
    assert(strncmp(line, "ERR|r4|ERR_UNAUTHORIZED|", 24) == 0);

    /* 5. Kiem tra cac nhanh bien: buffer nho, CRLF, ket noi loi, server ngat ket noi */
    assert(client_send_line(fd, "PING|r5\n") == 0);
    char tiny[4];
    assert(recv_line(fd, &rb, tiny, sizeof(tiny)) == -1);
    assert(client_connect("not-an-ip", port) == -1);
    assert(client_connect("127.0.0.1", 0) == -1);
    assert(client_connect("127.0.0.1", 1) == -1);
    assert(send_all(-1, "x", 1) == -1);
    assert(recv_line(-1, &rb, line, sizeof(line)) == -1);

    /* Dong server truoc khi doc -> recv_line tra 0 (server dong ket noi) */
    server_stop();
    pthread_join(tid, NULL);
    assert(recv_line(fd, &rb, line, sizeof(line)) == 0);

    client_disconnect(fd);
    client_net_cleanup();
    server_close_socket(g_listen_fd);
    db_close();
    logger_close();
    server_net_cleanup();

    printf("[PASS] Kiem thu khung Client Core (client_connect, send_all, recv_line) thanh cong!\n");
    return 0;
}
