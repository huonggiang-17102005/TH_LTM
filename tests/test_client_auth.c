#include "../client_core/client_auth.h"
#include "../client_core/client_net.h"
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
    const int port = 19121;

    assert(server_net_startup() == 0);
    assert(db_init(NULL) == DB_OK);
    logger_init(NULL);
    team_set_send_fn(server_send_to_user);
    server_set_handlers(server_dispatch_line, auth_on_disconnect);

    g_listen_fd = server_create_listener(port);
    assert(g_listen_fd >= 0);

    pthread_t tid;
    assert(pthread_create(&tid, NULL, server_thread_fn, NULL) == 0);

    int fd = client_connect("127.0.0.1", port);
    assert(fd >= 0);

    ClientRecvBuf rb;
    client_recv_buf_init(&rb);
    ClientAuthResult res;

    /* 1. Dang ky thanh cong */
    assert(client_auth_register(fd, &rb, "hiepsi_01", "123456", "creature_knight", &res) == 0);
    assert(res.ok == 1);
    assert(res.user_id == 1);
    assert(strcmp(res.username, "hiepsi_01") == 0);
    assert(strcmp(res.avatar_id, "creature_knight") == 0);

    /* 2. Dang ky trung ten -> ERR_EXISTS */
    assert(client_auth_register(fd, &rb, "hiepsi_01", "999999", NULL, &res) == 0);
    assert(res.ok == 0);
    assert(strcmp(res.err_code, "ERR_EXISTS") == 0);

    /* 3. Dang nhap sai mat khau -> ERR_AUTH */
    assert(client_auth_login(fd, &rb, "hiepsi_01", "saimatkhau", &res) == 0);
    assert(res.ok == 0);
    assert(strcmp(res.err_code, "ERR_AUTH") == 0);

    /* 4. Dang nhap dung */
    assert(client_auth_login(fd, &rb, "hiepsi_01", "123456", &res) == 0);
    assert(res.ok == 1);
    assert(res.user_id == 1);
    assert(strcmp(res.username, "hiepsi_01") == 0);

    /* 5. Dang xuat */
    assert(client_auth_logout(fd, &rb, &res) == 0);
    assert(res.ok == 1);

    /* 6. Tham so chua ky tu '|' bi chan ngay o phia client */
    assert(client_auth_send_login(fd, "x1", "hiep|si", "123") == -1);

    client_disconnect(fd);
    server_stop();
    pthread_join(tid, NULL);

    server_close_socket(g_listen_fd);
    db_close();
    logger_close();
    server_net_cleanup();

    printf("[PASS] Kiem thu ham Client Core dang ky / dang nhap thanh cong!\n");
    return 0;
}
