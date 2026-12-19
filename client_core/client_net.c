#include "client_net.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

int client_net_startup(void) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return -1;
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    return 0;
}

void client_net_cleanup(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

int client_connect(const char *host, int port) {
    if (!host || port <= 0 || port > 65535) return -1;

    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%d", port);

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *res = NULL;
    if (getaddrinfo(host, port_str, &hints, &res) != 0 || !res) {
        return -1;
    }

    int sock_fd = -1;
    for (struct addrinfo *p = res; p != NULL; p = p->ai_next) {
#ifdef _WIN32
        SOCKET fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd == INVALID_SOCKET) continue;
        if (connect(fd, p->ai_addr, (int)p->ai_addrlen) == 0) {
            sock_fd = (int)fd;
            break;
        }
        closesocket(fd);
#else
        int fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd < 0) continue;
        if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) {
            sock_fd = fd;
            break;
        }
        close(fd);
#endif
    }

    freeaddrinfo(res);
    return sock_fd;
}

void client_disconnect(int sock_fd) {
    if (sock_fd < 0) return;
#ifdef _WIN32
    closesocket((SOCKET)sock_fd);
#else
    close(sock_fd);
#endif
}

int send_all(int sock_fd, const char *data, size_t len) {
    if (sock_fd < 0 || (!data && len > 0)) return -1;

    size_t sent = 0;
    while (sent < len) {
#ifdef _WIN32
        int n = send((SOCKET)sock_fd, data + sent, (int)(len - sent), 0);
        if (n == SOCKET_ERROR) {
            if (WSAGetLastError() == WSAEINTR) continue;
            return -1;
        }
#else
        ssize_t n = send(sock_fd, data + sent, len - sent, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
#endif
        if (n == 0) return -1;
        sent += (size_t)n;
    }
    return 0;
}

int client_send_line(int sock_fd, const char *line) {
    if (!line) return -1;
    size_t len = strlen(line);
    if (len == 0) return send_all(sock_fd, "\n", 1);
    if (line[len - 1] == '\n') {
        return send_all(sock_fd, line, len);
    }
    if (send_all(sock_fd, line, len) != 0) return -1;
    return send_all(sock_fd, "\n", 1);
}

void client_recv_buf_init(ClientRecvBuf *rb) {
    if (!rb) return;
    rb->len = 0;
    rb->buf[0] = '\0';
}

static int try_extract_line(ClientRecvBuf *rb, char *out_line, size_t out_sz) {
    char *nl = (char *)memchr(rb->buf, '\n', rb->len);
    if (!nl) return 0;

    size_t raw_len = (size_t)(nl - rb->buf);
    size_t consume = raw_len + 1;
    size_t clean_len = raw_len;
    if (clean_len > 0 && rb->buf[clean_len - 1] == '\r') {
        clean_len--;
    }

    if (clean_len + 1 > out_sz) {
        if (consume < rb->len) {
            memmove(rb->buf, rb->buf + consume, rb->len - consume);
        }
        rb->len -= consume;
        return -1;
    }

    memcpy(out_line, rb->buf, clean_len);
    out_line[clean_len] = '\0';

    if (consume < rb->len) {
        memmove(rb->buf, rb->buf + consume, rb->len - consume);
    }
    rb->len -= consume;
    return 1;
}

int recv_line(int sock_fd, ClientRecvBuf *rb, char *out_line, size_t out_sz) {
    if (sock_fd < 0 || !rb || !out_line || out_sz == 0) return -1;

    for (;;) {
        int extracted = try_extract_line(rb, out_line, out_sz);
        if (extracted != 0) {
            return extracted; /* 1 = co dong, -1 = dong qua dai */
        }

        if (rb->len >= CLIENT_RECV_BUF_CAP) {
            return -1; /* Bo dem day ma chua thay '\n' */
        }

        size_t space = CLIENT_RECV_BUF_CAP - rb->len;
#ifdef _WIN32
        int n = recv((SOCKET)sock_fd, rb->buf + rb->len, (int)space, 0);
        if (n == SOCKET_ERROR) {
            if (WSAGetLastError() == WSAEINTR) continue;
            return -1;
        }
#else
        ssize_t n = recv(sock_fd, rb->buf + rb->len, space, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
#endif
        if (n == 0) {
            return 0; /* Server dong ket noi */
        }
        rb->len += (size_t)n;
    }
}
