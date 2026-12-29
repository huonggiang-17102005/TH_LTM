#include "../server/db/db.h"
#include "../server/game.h"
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

static int recv_reply_skip_push(int fd, LineBuffer *lb, char *out, size_t out_sz) {
    for (;;) {
        if (recv_one_line(fd, lb, out, out_sz) != 0) return -1;
        if (strncmp(out, "PUSH_", 5) != 0) return 0;
    }
}

static void send_game_push(int user, const char *line) {
    const char *payload = strchr(line, '|');
    char framed[PROTO_MAX_LINE];
    snprintf(framed, sizeof framed, "PUSH_%.*s|0%s",
             (int)strcspn(line, "|\r\n"), line, payload ? payload : "\n");
    server_send_to_user(user, framed);
}

int main(void) {
    const int port = 19099;
    assert(server_net_startup() == 0);
    assert(db_init(NULL) == DB_OK);
    logger_init(NULL);
    team_set_send_fn(server_send_to_user);
    game_init(send_game_push);
    server_set_tick(game_tick);
    server_set_handlers(server_dispatch_line, auth_on_disconnect);

    assert(server_is_public_command(NULL) == 0);
    assert(server_is_public_command("PING") == 1);
    assert(server_is_public_command("AUTH_LOGIN") == 1);
    assert(server_is_public_command("TEAM_LIST") == 0);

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

    /* 5. Kiem tra dinh dang sai, auth edge cases va SHA-256 nhieu block (>56 byte) */
    assert(net_send_line(c, "BADLINE_NO_PIPE") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|0|ERR_BAD_ARGS|", 19) == 0);

    assert(net_send_line(c, "AUTH_REGISTER|r11|onlyone") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r11|ERR_BAD_ARGS|", 21) == 0);

    assert(net_send_line(c, "AUTH_REGISTER|r12|u_short|ab") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r12|ERR_BAD_ARGS|", 21) == 0);

    assert(net_send_line(c, "AUTH_REGISTER|r13|user_long|012345678901234567890123456789012345678901234567890123456789|creature_knight") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "OK|r13|2|user_long|", 19) == 0);

    assert(net_send_line(c, "AUTH_LOGIN|r14|onlyone") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r14|ERR_BAD_ARGS|", 21) == 0);

    assert(net_send_line(c, "AUTH_LOGIN|r15|nobody|123456") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r15|ERR_AUTH|", 17) == 0);

    assert(net_send_line(c, "AUTH_LOGIN|r16|hiepsi_01|123456") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "OK|r16|1|", 9) == 0);

    assert(net_send_line(c, "AUTH_LOGIN|r17|hiepsi_01|123456") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r17|ERR_ALREADY_ONLINE|", 27) == 0);

    assert(net_send_line(c, "UNKNOWN_CMD_XYZ|r18|1") == 0);
    assert(recv_one_line(c, &lb, line, sizeof(line)) == 0);
    assert(strncmp(line, "ERR|r18|ERR_UNKNOWN_CMD|", 24) == 0);

    /* 6. Tich hop dispatcher -> game_roster -> game -> castle + audit log */
    int c2 = connect_local(port);
    int c3 = connect_local(port);
    int c4 = connect_local(port);
    assert(c2 >= 0 && c3 >= 0 && c4 >= 0);
    LineBuffer lb2, lb3, lb4;
    line_buf_init(&lb2);
    line_buf_init(&lb3);
    line_buf_init(&lb4);

    assert(net_send_line(c2, "AUTH_REGISTER|r20|player2|123456|creature_dragon") == 0);
    assert(recv_reply_skip_push(c2, &lb2, line, sizeof(line)) == 0 && strncmp(line, "OK|r20|3|", 9) == 0);
    assert(net_send_line(c2, "AUTH_LOGIN|r21|player2|123456") == 0);
    assert(recv_reply_skip_push(c2, &lb2, line, sizeof(line)) == 0 && strncmp(line, "OK|r21|3|", 9) == 0);
    assert(net_send_line(c2, "TEAM_CREATE|r22|HacLong|creature_dragon") == 0);
    assert(recv_reply_skip_push(c2, &lb2, line, sizeof(line)) == 0 && strncmp(line, "OK|r22|2|", 9) == 0);

    assert(net_send_line(c3, "AUTH_REGISTER|r23|player3|123456|creature_mage") == 0);
    assert(recv_reply_skip_push(c3, &lb3, line, sizeof(line)) == 0 && strncmp(line, "OK|r23|4|", 9) == 0);
    assert(net_send_line(c3, "AUTH_LOGIN|r24|player3|123456") == 0);
    assert(recv_reply_skip_push(c3, &lb3, line, sizeof(line)) == 0 && strncmp(line, "OK|r24|4|", 9) == 0);
    assert(net_send_line(c3, "TEAM_JOIN_REQ|r25|1") == 0);
    assert(recv_reply_skip_push(c3, &lb3, line, sizeof(line)) == 0 && strncmp(line, "OK|r25|", 7) == 0);

    assert(net_send_line(c4, "AUTH_LOGIN|r26|user_long|012345678901234567890123456789012345678901234567890123456789") == 0);
    assert(recv_reply_skip_push(c4, &lb4, line, sizeof(line)) == 0 && strncmp(line, "OK|r26|2|", 9) == 0);

    /* Moi player3 (da co join_req -> nhanh DB_ERR_EXISTS) va user_long (nhanh DB_OK) qua game_roster */
    assert(net_send_line(c, "TEAM_INVITE|r27|player3") == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 && strcmp(line, "OK|r27|1") == 0);
    assert(net_send_line(c3, "INVITE_REPLY|r28|1|1") == 0);
    assert(recv_reply_skip_push(c3, &lb3, line, sizeof(line)) == 0 && strcmp(line, "OK|r28") == 0);

    assert(net_send_line(c, "TEAM_INVITE|r29|user_long") == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 && strcmp(line, "OK|r29|2") == 0);
    assert(net_send_line(c4, "INVITE_REPLY|r30|2|1") == 0);
    assert(recv_reply_skip_push(c4, &lb4, line, sizeof(line)) == 0 && strcmp(line, "OK|r30") == 0);

    /* Bat dau tran va goi cac lenh CASTLE_* qua dispatcher + log_castle_command */
    assert(net_send_line(c, "MATCH_START|r31") == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 && strcmp(line, "OK|r31") == 0);

    assert(net_send_line(c, "CASTLE_INFO|r32|1") == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 && strncmp(line, "OK|r32|0|", 9) == 0);

    assert(net_send_line(c, "CASTLE_QUESTION|r33|1") == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0);
    unsigned rev = 0;
    assert(sscanf(line, "OK|r33|%u|", &rev) == 1);

    char cmd_buf[128];
    snprintf(cmd_buf, sizeof(cmd_buf), "CASTLE_CAPTURE|r34|1|%u|1", rev);
    assert(net_send_line(c, cmd_buf) == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 && strncmp(line, "ERR|r34|WRONG_ANSWER|", 21) == 0);

    /* Sau khi tra loi sai, cung nguoi choi phai doi 1 phut (bi chan ANSWER_COOLDOWN) */
    snprintf(cmd_buf, sizeof(cmd_buf), "CASTLE_CAPTURE|r34b|1|%u|2", rev);
    assert(net_send_line(c, cmd_buf) == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 && strncmp(line, "ERR|r34b|ANSWER_COOLDOWN|", 25) == 0);

    /* Dong doi khac (c3 thuoc cung doi 1) van co the chiem lau dai */
    snprintf(cmd_buf, sizeof(cmd_buf), "CASTLE_CAPTURE|r35|1|%u|2", rev);
    assert(net_send_line(c3, cmd_buf) == 0);
    assert(recv_reply_skip_push(c3, &lb3, line, sizeof(line)) == 0 && strncmp(line, "OK|r35|1|", 9) == 0);

    assert(net_send_line(c, "CASTLE_EQUIP|r36|1|1") == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 && strncmp(line, "ERR|r36|ITEM_UNAVAILABLE|", 25) == 0);

    snprintf(cmd_buf, sizeof(cmd_buf), "CASTLE_ATTACK|r37|1|5|1|%u", rev + 1);
    assert(net_send_line(c2, cmd_buf) == 0);
    assert(recv_reply_skip_push(c2, &lb2, line, sizeof(line)) == 0 && strncmp(line, "ERR|r37|NO_WALL|", 16) == 0);

    /* 7. Kiem thu Broken Access Control (IDOR, phan quyen ngang/doc, protocol injection) */
    /* 7a. Goi truc tiep team_handle_command khi user_id == 0 phai bi chan (defense-in-depth) */
    char direct_reply[256];
    assert(team_handle_command(0, "TEAM_LIST|t0\n", direct_reply, sizeof(direct_reply)) == 1);
    assert(strncmp(direct_reply, "ERR|t0|ERR_UNAUTHORIZED|", 24) == 0);

    /* 7b. Phien da dang nhap khong duoc goi AUTH_REGISTER */
    assert(net_send_line(c, "AUTH_REGISTER|r38|newuser99|123456|creature_slime") == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 &&
           strncmp(line, "ERR|r38|ERR_FORBIDDEN|", 22) == 0);

    /* 7c. Chan ky tu ':' trong ten doi/avatar de tranh protocol injection */
    assert(net_send_line(c, "TEAM_CREATE|r39|Bad:Name|creature_knight") == 0);
    assert(recv_reply_skip_push(c, &lb, line, sizeof(line)) == 0 &&
           strncmp(line, "ERR|r39|ERR_BAD_ARGS|", 21) == 0);

    /* 7d. Thanh vien thuong (c3) khong duoc xem yeu cau, xoa doi hoac kick doi truong */
    assert(net_send_line(c3, "TEAM_REQUESTS|r40|1") == 0);
    assert(recv_reply_skip_push(c3, &lb3, line, sizeof(line)) == 0 &&
           strncmp(line, "ERR|r40|ERR_FORBIDDEN|", 22) == 0);
    assert(net_send_line(c3, "TEAM_DELETE|r41|1") == 0);
    assert(recv_reply_skip_push(c3, &lb3, line, sizeof(line)) == 0 &&
           strncmp(line, "ERR|r41|ERR_FORBIDDEN|", 22) == 0);
    assert(net_send_line(c3, "TEAM_KICK|r42|1|1") == 0);
    assert(recv_reply_skip_push(c3, &lb3, line, sizeof(line)) == 0 &&
           strncmp(line, "ERR|r42|ERR_FORBIDDEN|", 22) == 0);

    /* 7e. Doi khac (c2 - doi 2) khong duoc trang bi cho lau dai cua doi 1 */
    assert(net_send_line(c2, "CASTLE_EQUIP|r43|1|1") == 0);
    assert(recv_reply_skip_push(c2, &lb2, line, sizeof(line)) == 0 &&
           strncmp(line, "ERR|r43|FORBIDDEN|", 18) == 0);

    server_close_socket(c4);
    server_close_socket(c3);
    server_close_socket(c2);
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
