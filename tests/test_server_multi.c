#include "../server/db/db.h"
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
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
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
    if (strcmp(msg.cmd, CMD_PING) == 0) {
        char reply[128];
        snprintf(reply, sizeof(reply), "OK|%s|PONG\n", msg.req_id);
        net_send_line(client->fd, reply);
        return;
    }
    char reply[128];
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
    const int test_port = 19077;
    assert(server_net_startup() == 0);
    assert(db_init(NULL) == DB_OK);
    logger_init(NULL);
    server_set_handlers(test_on_line, NULL);

    g_listen_fd = server_create_listener(test_port);
    assert(g_listen_fd >= 0);

    pthread_t tid;
    assert(pthread_create(&tid, NULL, server_thread_fn, NULL) == 0);

    /* Mo dong thoi 3 ket noi TCP (kiem tra da client) */
    int c1 = connect_local(test_port);
    int c2 = connect_local(test_port);
    int c3 = connect_local(test_port);
    assert(c1 >= 0 && c2 >= 0 && c3 >= 0);

    LineBuffer lb1, lb2, lb3;
    line_buf_init(&lb1);
    line_buf_init(&lb2);
    line_buf_init(&lb3);

    /* Client 1 gui vo goi (2 lan send cho 1 dong) */
    assert(net_send_all(c1, "PI", 2) == 0);
    assert(net_send_all(c1, "NG|c1_r1\n", 9) == 0);

    /* Client 2 gui dinh goi (2 lenh lien tiep trong 1 lan send) */
    const char *c2_msg = "PING|c2_r1\nPING|c2_r2\n";
    assert(net_send_all(c2, c2_msg, strlen(c2_msg)) == 0);

    /* Client 3 gui lenh binh thuong */
    assert(net_send_line(c3, "PING|c3_r1") == 0);

    char line[256];
    assert(recv_one_line(c1, &lb1, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|c1_r1|PONG") == 0);

    assert(recv_one_line(c2, &lb2, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|c2_r1|PONG") == 0);
    assert(recv_one_line(c2, &lb2, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|c2_r2|PONG") == 0);

    assert(recv_one_line(c3, &lb3, line, sizeof(line)) == 0);
    assert(strcmp(line, "OK|c3_r1|PONG") == 0);

    server_close_socket(c1);
    server_close_socket(c2);
    server_close_socket(c3);

    server_stop();
    pthread_join(tid, NULL);

    server_close_socket(g_listen_fd);
    db_close();
    logger_close();
    server_net_cleanup();

    printf("[PASS] Kiem thu server socket TCP da client (select) thanh cong!\n");
    return 0;
}
