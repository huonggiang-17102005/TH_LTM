#include "server_net.h"
#include "logger.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef FD_SETSIZE
#define FD_SETSIZE 256
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int socklen_t;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

static ClientConn g_clients[SERVER_MAX_CLIENTS];
static volatile int g_running = 0;
static ServerLineHandler g_on_line = NULL;
static ServerDisconnectHandler g_on_disconnect = NULL;
static void (*g_tick)(time_t) = NULL;

void server_set_tick(void (*tick)(time_t)) {
    g_tick = tick;
}

int server_net_startup(void) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return -1;
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    for (int i = 0; i < SERVER_MAX_CLIENTS; i++) {
        g_clients[i].fd = -1;
        g_clients[i].user_id = 0;
    }
    return 0;
}

void server_net_cleanup(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

void server_close_socket(int fd) {
    if (fd < 0) return;
#ifdef _WIN32
    closesocket((SOCKET)fd);
#else
    close(fd);
#endif
}

void server_set_handlers(ServerLineHandler on_line, ServerDisconnectHandler on_disconnect) {
    g_on_line = on_line;
    g_on_disconnect = on_disconnect;
}

void server_stop(void) {
    g_running = 0;
}

int server_create_listener(int port) {
#ifdef _WIN32
    SOCKET fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd == INVALID_SOCKET) return -1;
#else
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
#endif

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)port);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        server_close_socket((int)fd);
        return -1;
    }

    if (listen(fd, 32) < 0) {
        server_close_socket((int)fd);
        return -1;
    }

    return (int)fd;
}

ClientConn *server_find_client_by_user(int user_id) {
    if (user_id <= 0) return NULL;
    for (int i = 0; i < SERVER_MAX_CLIENTS; i++) {
        if (g_clients[i].fd >= 0 && g_clients[i].user_id == user_id) {
            return &g_clients[i];
        }
    }
    return NULL;
}

int server_send_to_user(int user_id, const char *line) {
    if (!line) return -1;
    if (!user_id) {
        int result = 0;
        for (int i = 0; i < SERVER_MAX_CLIENTS; ++i)
            if (g_clients[i].fd >= 0 && g_clients[i].user_id > 0 &&
                net_send_line(g_clients[i].fd, line) < 0) result = -1;
        return result;
    }
    ClientConn *c = server_find_client_by_user(user_id);
    if (!c || !line) return -1;
    return net_send_line(c->fd, line);
}

static int add_client(int fd, const struct sockaddr_in *addr) {
    for (int i = 0; i < SERVER_MAX_CLIENTS; i++) {
        if (g_clients[i].fd < 0) {
            g_clients[i].fd = fd;
            g_clients[i].user_id = 0;
            g_clients[i].port = ntohs(addr->sin_port);
            if (!inet_ntop(AF_INET, &addr->sin_addr, g_clients[i].ip, sizeof(g_clients[i].ip))) {
                snprintf(g_clients[i].ip, sizeof(g_clients[i].ip), "unknown");
            }
            line_buf_init(&g_clients[i].lb);
            return i;
        }
    }
    return -1;
}

static void remove_client(int idx) {
    if (idx < 0 || idx >= SERVER_MAX_CLIENTS || g_clients[idx].fd < 0) return;

    ClientConn *c = &g_clients[idx];
    if (g_on_disconnect) {
        g_on_disconnect(c);
    }

    LOG_INFO(c->user_id, "DISCONNECT", "Client %s:%d (fd=%d) da ngat ket noi",
             c->ip, c->port, c->fd);

    server_close_socket(c->fd);
    c->fd = -1;
    c->user_id = 0;
    line_buf_init(&c->lb);
}

int server_run(int listen_fd) {
    if (listen_fd < 0) return -1;
    g_running = 1;

    while (g_running) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(listen_fd, &read_fds);
        int max_fd = listen_fd;

        for (int i = 0; i < SERVER_MAX_CLIENTS; i++) {
            if (g_clients[i].fd >= 0) {
                FD_SET(g_clients[i].fd, &read_fds);
                if (g_clients[i].fd > max_fd) {
                    max_fd = g_clients[i].fd;
                }
            }
        }

        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 200000; /* 200ms de kiem tra co dung server_stop() kip thoi */

        int ready = select(max_fd + 1, &read_fds, NULL, NULL, &tv);
        if (ready < 0) {
#ifdef _WIN32
            if (WSAGetLastError() == WSAEINTR) continue;
#else
            if (errno == EINTR) continue;
#endif
            LOG_ERROR(0, "SELECT_ERR", "Loi select() tren vong lap server");
            break;
        }
        if (g_tick) g_tick(time(NULL));
        if (ready == 0) {
            continue;
        }

        /* 1. Chap nhan ket noi moi */
        if (FD_ISSET(listen_fd, &read_fds)) {
            struct sockaddr_in cli_addr;
            socklen_t cli_len = sizeof(cli_addr);
#ifdef _WIN32
            SOCKET cfd = accept((SOCKET)listen_fd, (struct sockaddr *)&cli_addr, &cli_len);
            if (cfd != INVALID_SOCKET) {
                int idx = add_client((int)cfd, &cli_addr);
#else
            int cfd = accept(listen_fd, (struct sockaddr *)&cli_addr, &cli_len);
            if (cfd >= 0) {
                int idx = add_client(cfd, &cli_addr);
#endif
                if (idx < 0) {
                    net_send_line((int)cfd, "ERR|0|ERR_INTERNAL|Server da day ket noi\n");
                    server_close_socket((int)cfd);
                } else {
                    LOG_INFO(0, "CONNECT", "Chap nhan ket noi tu %s:%d (fd=%d)",
                             g_clients[idx].ip, g_clients[idx].port, g_clients[idx].fd);
                }
            }
        }

        /* 2. Doc du lieu tu cac client dang hoat dong */
        for (int i = 0; i < SERVER_MAX_CLIENTS; i++) {
            if (g_clients[i].fd < 0) continue;
            if (!FD_ISSET(g_clients[i].fd, &read_fds)) continue;

            int n = net_recv_feed(g_clients[i].fd, &g_clients[i].lb);
            if (n <= 0) {
                remove_client(i);
                continue;
            }

            /* Tach tat ca cac dong hoan chinh co trong buffer (chong dinh goi) */
            char line[PROTO_MAX_LINE];
            for (;;) {
                int pop_rc = line_buf_pop_line(&g_clients[i].lb, line, sizeof(line));
                if (pop_rc == LINE_NEED_MORE) {
                    break;
                }
                if (pop_rc == LINE_ERR_TOO_LONG) {
                    net_send_line(g_clients[i].fd, "ERR|0|ERR_BAD_ARGS|Dong lenh vuot qua gioi han\n");
                    continue;
                }
                if (pop_rc == LINE_OK && line[0] != '\0') {
                    if (g_on_line) {
                        g_on_line(&g_clients[i], line);
                    }
                    /* Neu handler dong ket noi trong luc xu ly thi thoat vong lap */
                    if (g_clients[i].fd < 0) break;
                }
            }
        }
    }

    /* Dong toan bo ket noi client khi tat server */
    for (int i = 0; i < SERVER_MAX_CLIENTS; i++) {
        if (g_clients[i].fd >= 0) {
            remove_client(i);
        }
    }
    return 0;
}
