#include "../server/db/db.h"
#include "../server/src/auth.h"
#include "../server/src/line_io.h"
#include "../server/src/logger.h"
#include "../server/src/server_net.h"

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
static void sleep_ms(int ms) { Sleep((DWORD)ms); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
static void sleep_ms(int ms) { usleep((useconds_t)ms * 1000); }
#endif

static int g_listen_fd = -1;

static void test_on_line(ClientConn *client, const char *raw_line) {
    char copy[PROTO_MAX_LINE];
    snprintf(copy, sizeof(copy), "%s", raw_line);

    ProtoMsg msg;
    if (proto_parse_line(copy, &msg) != 0) {
        net_send_line(client->fd, "ERR|0|ERR_BAD_ARGS|Sai dinh dang\n");
        return;
    }

    char reply[512];
    if (auth_handle_register(client, &msg, reply, (int)sizeof(reply)) ||
        auth_handle_login(client, &msg, reply, (int)sizeof(reply)) ||
        auth_handle_logout(client, &msg, reply, (int)sizeof(reply))) {
        net_send_line(client->fd, reply);
        return;
    }
    snprintf(reply, sizeof(reply), "ERR|%s|%s|Khong ho tro\n", msg.req_id, ERR_UNKNOWN_CMD);
    net_send_line(client->fd, reply);
}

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
    const int port = 19088;
    assert(server_net_startup() == 0);
    assert(db_init(NULL) == DB_OK);
    logger_init(NULL);
    server_set_handlers(test_on_line, auth_on_disconnect);

    g_listen_fd = server_create_listener(port);
    assert(g_listen_fd >= 0);

    pthread_t tid;
    assert(pthread_create(&tid, NULL, server_thread_fn, NULL) == 0);

    int c1 = connect_local(port);
    int c2 = connect_local(port);
    assert(c1 >= 0 && c2 >= 0);

    LineBuffer lb1, lb2;
    line_buf_init(&lb1);
    line_buf_init(&lb2);
    char line[512];

    /* 1. Dang ky tai khoan tren c1 */
    assert(net_send_line(c1, "AUTH_REGISTER|r1|hiepsi_01|pass123|creature_knight") == 0);
    assert(recv_one_line(c1, &lb1, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r1|1|hiepsi_01|creature_knight") == 0);

    /* 2. Dang nhap sai mat khau -> ERR_AUTH */
    assert(net_send_line(c1, "AUTH_LOGIN|r2|hiepsi_01|saipass") == 0);
    assert(recv_one_line(c1, &lb1, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r2|ERR_AUTH|", 16) == 0);

    /* 3. Dang nhap dung -> OK */
    assert(net_send_line(c1, "AUTH_LOGIN|r3|hiepsi_01|pass123") == 0);
    assert(recv_one_line(c1, &lb1, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r3|1|hiepsi_01|creature_knight") == 0);

    /* 4. c2 dang nhap cung tai khoan khi c1 dang online -> ERR_ALREADY_ONLINE */
    assert(net_send_line(c2, "AUTH_LOGIN|r4|hiepsi_01|pass123") == 0);
    assert(recv_one_line(c2, &lb2, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r4|ERR_ALREADY_ONLINE|", 26) == 0);

    /* 5. c1 mat ket noi dot ngot -> server giai phong phien -> c2 dang nhap lai duoc */
    server_close_socket(c1);
    sleep_ms(100);

    assert(net_send_line(c2, "AUTH_LOGIN|r5|hiepsi_01|pass123") == 0);
    assert(recv_one_line(c2, &lb2, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r5|1|hiepsi_01|creature_knight") == 0);

    /* 6. Dang xuat thanh cong va kiem tra dang xuat lan 2 bi chan */
    assert(net_send_line(c2, "AUTH_LOGOUT|r6") == 0);
    assert(recv_one_line(c2, &lb2, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|r6|1") == 0);

    assert(net_send_line(c2, "AUTH_LOGOUT|r7") == 0);
    assert(recv_one_line(c2, &lb2, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r7|ERR_UNAUTHORIZED|", 24) == 0);

    server_close_socket(c2);
    server_stop();
    pthread_join(tid, NULL);

    server_close_socket(g_listen_fd);
    db_close();
    logger_close();
    server_net_cleanup();

    printf("[PASS] Kiem thu dang nhap, quan ly phien va mat ket noi thanh cong!\n");
    return 0;
}
