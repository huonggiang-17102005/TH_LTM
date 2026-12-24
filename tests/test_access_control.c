#include "../server/db/db.h"
#include "../server/src/auth.h"
#include "../server/src/dispatcher.h"
#include "../server/src/line_io.h"
#include "../server/src/logger.h"
#include "../server/src/server_net.h"
#include "../server/src/team.h"

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

static int g_listen_fd = -1;

static void *server_thread_fn(void *arg) {
    (void)arg;
    server_run(g_listen_fd);
    return NULL;
}

static int connect_local(int port) {
#ifdef _WIN32
    SOCKET fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd == INVALID_SOCKET) return -1;
#else
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
#endif
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        server_close_socket((int)fd);
        return -1;
    }
    return (int)fd;
}

static int recv_one_line(int fd, LineBuffer *lb, char *out, size_t out_sz) {
    for (;;) {
        int rc = line_buf_pop_line(lb, out, out_sz);
        if (rc == LINE_OK) return 0;
        if (rc < 0) return -1;
        int n = net_recv_feed(fd, lb);
        if (n <= 0) return -1;
    }
}

int main(void) {
    const int port = 19099;
    assert(server_net_startup() == 0);
    assert(db_init(NULL) == DB_OK);
    logger_init(NULL);
    team_set_send_fn(server_send_to_user);
    server_set_handlers(server_dispatch_line, auth_on_disconnect);

    g_listen_fd = server_create_listener(port);
    assert(g_listen_fd >= 0);

    pthread_t tid;
    assert(pthread_create(&tid, NULL, server_thread_fn, NULL) == 0);

    int c = connect_local(port);
    assert(c >= 0);

    LineBuffer lb;
    line_buf_init(&lb);
    char line[512];

    /* 1. Chua dang nhap -> chan toan bo lenh nghiep vu */
    assert(net_send_line(c, "TEAM_LIST|r1") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r1|ERR_UNAUTHORIZED|", 24) == 0);

    assert(net_send_line(c, "TEAM_CREATE|r2|BachHo|creature_knight") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r2|ERR_UNAUTHORIZED|", 24) == 0);

    assert(net_send_line(c, "CASTLE_ATTACK|r3|1") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r3|ERR_UNAUTHORIZED|", 24) == 0);

    /* 2. Lenh cong khai PING & AUTH_REGISTER van di qua binh thuong */
    assert(net_send_line(c, "PING|r4") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r4|PONG") == 0);

    assert(net_send_line(c, "AUTH_REGISTER|r5|hiepsi_01|123456|creature_knight") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r5|1|hiepsi_01|creature_knight") == 0);

    /* 3. Dang nhap xong -> goi lenh TEAM_CREATE va TEAM_LIST cua Nguoi B thanh cong */
    assert(net_send_line(c, "AUTH_LOGIN|r6|hiepsi_01|123456") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r6|1|hiepsi_01|creature_knight") == 0);

    assert(net_send_line(c, "TEAM_CREATE|r7|BachHo|creature_knight") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r7|1|BachHo|creature_knight") == 0);

    assert(net_send_line(c, "TEAM_LIST|r8") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r8|1|1:BachHo:1:creature_knight:1") == 0);

    /* 4. Sau khi dang xuat -> goi lai TEAM_LIST bi chan ngay lap tuc */
    assert(net_send_line(c, "AUTH_LOGOUT|r9") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r9|1") == 0);

    assert(net_send_line(c, "TEAM_LIST|r10") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r10|ERR_UNAUTHORIZED|", 25) == 0);

    server_close_socket(c);
    server_stop();
    pthread_join(tid, NULL);

    server_close_socket(g_listen_fd);
    db_close();
    logger_close();
    server_net_cleanup();

    printf("[PASS] Kiem thu kiem soat quyen truy cap truoc moi lenh thanh cong!\n");
    return 0;
}
