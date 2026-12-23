/* SERVER TẠM để C tự thử khi chưa có server thật của A.
   Mỗi người nối vào được đặt tên u1, u2, u3... Xóa file này khi đã ghép với A. */
#include "game.h"
#include "roster.h"
#include <arpa/inet.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

typedef struct { int fd; char buf[LINE_CAP]; size_t len; } Client;

static Client clients[MAX_USERS + 1];                  /* clients[3] = người u3. fd = -1 là ô trống */
static pthread_mutex_t clients_lock = PTHREAD_MUTEX_INITIALIZER;

/* send() có thể gửi thiếu, nên gửi lặp lại tới khi hết */
static int send_all(int fd, const char *text) {
    size_t left = strlen(text);
    while (left > 0) {
        ssize_t n = send(fd, text, left, MSG_NOSIGNAL);
        if (n <= 0) return -1;
        text += n;
        left -= (size_t)n;
    }
    return 0;
}

/* Hàm push: user = 0 gửi cho tất cả, khác 0 gửi cho đúng người đó */
static void push(int user, const char *line) {
    pthread_mutex_lock(&clients_lock);
    for (int u = 1; u <= MAX_USERS; u++)
        if (clients[u].fd >= 0 && (user == 0 || user == u)) send_all(clients[u].fd, line);
    pthread_mutex_unlock(&clients_lock);
}

static time_t now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);              /* đồng hồ chỉ chạy tới, không bị chỉnh giờ */
    return ts.tv_sec;
}

static void *timer_thread(void *unused) {
    (void)unused;
    for (;;) {
        sleep(1);
        game_tick(now_seconds());
    }
    return NULL;
}

static void close_client(int u) {
    pthread_mutex_lock(&clients_lock);
    close(clients[u].fd);
    clients[u].fd = -1;
    clients[u].len = 0;
    pthread_mutex_unlock(&clients_lock);
    printf("u%d da thoat\n", u);
}

/* Đọc dữ liệu mới, cắt thành từng dòng theo \n */
static void read_client(int u) {
    Client *c = &clients[u];
    ssize_t n = recv(c->fd, c->buf + c->len, sizeof c->buf - c->len, 0);
    if (n <= 0) { close_client(u); return; }
    c->len += (size_t)n;

    char *newline;
    while ((newline = memchr(c->buf, '\n', c->len))) {
        size_t used = (size_t)(newline - c->buf) + 1;
        *newline = '\0';
        if (newline > c->buf && newline[-1] == '\r') newline[-1] = '\0';   /* bỏ \r nếu có */

        char reply[LINE_CAP];
        if (!game_handle(u, c->buf, reply, now_seconds())) snprintf(reply, sizeof reply, "ERR|UNKNOWN_COMMAND\n");
        push(u, reply);
        printf("u%d: %s  ->  %s", u, c->buf, reply);

        memmove(c->buf, c->buf + used, c->len - used); /* dồn phần còn lại lên đầu */
        c->len -= used;
    }
    if (c->len == sizeof c->buf) close_client(u);      /* một dòng quá dài: cắt kết nối */
}

int main(int argc, char **argv) {
    if (argc > 1) g_tick_seconds = atoi(argv[1]);
    if (argc > 2) g_match_seconds = atoi(argv[2]);
    if (g_tick_seconds < 1 || g_match_seconds < 1) { printf("Thoi gian phai >= 1\n"); return 1; }
    setvbuf(stdout, NULL, _IOLBF, 0);                  /* in ra màn hình ngay từng dòng */
    for (int u = 0; u <= MAX_USERS; u++) clients[u].fd = -1;

    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9000);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof addr) < 0 || listen(listen_fd, 10) < 0) {
        perror("bind/listen");
        return 1;
    }

    game_init(push);
    pthread_t timer;
    pthread_create(&timer, NULL, timer_thread, NULL);
    printf("Server tam o cong 9000. Phat tai nguyen moi %d giay, tran dai %d giay\n",
           g_tick_seconds, g_match_seconds);

    for (;;) {
        struct pollfd fds[MAX_USERS + 1];              /* ô 0 = cửa chính, ô u = người u */
        fds[0] = (struct pollfd){ .fd = listen_fd, .events = POLLIN };
        for (int u = 1; u <= MAX_USERS; u++)
            fds[u] = (struct pollfd){ .fd = clients[u].fd, .events = POLLIN };
        if (poll(fds, MAX_USERS + 1, -1) < 0) continue; /* ngủ tới khi có ai gửi gì */

        for (int u = 1; u <= MAX_USERS; u++)
            if (fds[u].fd >= 0 && fds[u].revents) read_client(u);

        if (fds[0].revents) {
            int fd = accept(listen_fd, NULL, NULL);
            if (fd < 0) continue;
            int slot = 0;
            for (int u = MAX_USERS; u >= 1; u--) if (clients[u].fd < 0) slot = u;
            if (!slot) { close(fd); continue; }        /* hết chỗ */

            char name[NAME_CAP], hello[LINE_CAP];
            snprintf(name, sizeof name, "u%d", slot);
            game_dev_add_user(slot, name);
            pthread_mutex_lock(&clients_lock);
            clients[slot].fd = fd;
            pthread_mutex_unlock(&clients_lock);
            snprintf(hello, sizeof hello, "HELLO|%d|%s\n", slot, name);
            push(slot, hello);
            printf("%s da vao\n", name);
        }
    }
}