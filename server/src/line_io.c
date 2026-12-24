#include "line_io.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <sys/socket.h>
#include <unistd.h>
#endif

void line_buf_init(LineBuffer *lb) {
    if (!lb) return;
    lb->len = 0;
    lb->discard_oversize = 0;
    lb->buf[0] = '\0';
}

int line_buf_feed(LineBuffer *lb, const char *data, size_t data_len) {
    if (!lb || (!data && data_len > 0)) return LINE_ERR_INVALID;

    size_t i = 0;
    while (i < data_len) {
        if (lb->discard_oversize) {
            /* Đang ở trạng thái dòng quá dài: bỏ qua các byte tới khi gặp '\n' */
            const char *nl = (const char *)memchr(data + i, '\n', data_len - i);
            if (!nl) {
                /* Chưa hết dòng lỗi, bỏ toàn bộ phần mới nhận */
                return 0;
            }
            size_t skip = (size_t)(nl - (data + i)) + 1;
            /* Đánh dấu 2 byte "\x01\n" để pop_line phân biệt dòng quá dài với dòng trống */
            if (lb->len + 2 <= LINE_BUF_CAPACITY) {
                lb->buf[lb->len++] = '\x01';
                lb->buf[lb->len++] = '\n';
            }
            lb->discard_oversize = 0;
            i += skip;
            continue;
        }

        size_t space = LINE_BUF_CAPACITY - lb->len;
        size_t remain = data_len - i;

        /* Kiểm tra xem phần sắp chép có dòng nào vượt quá PROTO_MAX_LINE không */
        const char *nl = (const char *)memchr(data + i, '\n', remain);
        size_t chunk_to_check = nl ? (size_t)(nl - (data + i)) + 1 : remain;

        /* Đếm độ dài của dòng hiện tại (từ sau '\n' cuối cùng trong lb->buf tới cuối buffer) */
        size_t cur_line_start = 0;
        for (size_t k = lb->len; k > 0; k--) {
            if (lb->buf[k - 1] == '\n') {
                cur_line_start = k;
                break;
            }
        }
        size_t cur_line_len = lb->len - cur_line_start;

        if (cur_line_len + chunk_to_check >= PROTO_MAX_LINE) {
            /* Dòng hiện tại vượt ngưỡng PROTO_MAX_LINE: xóa phần dở dang của dòng này */
            lb->len = cur_line_start;
            lb->discard_oversize = 1;
            continue;
        }

        if (chunk_to_check <= space) {
            memcpy(lb->buf + lb->len, data + i, chunk_to_check);
            lb->len += chunk_to_check;
            i += chunk_to_check;
        } else {
            /* Bộ đệm đầy (nhiều dòng dính nhau chưa kịp pop), nạp tối đa phần còn trống */
            if (space == 0) return LINE_ERR_TOO_LONG;
            memcpy(lb->buf + lb->len, data + i, space);
            lb->len += space;
            return 0;
        }
    }

    return 0;
}

int line_buf_pop_line(LineBuffer *lb, char *out_line, size_t out_sz) {
    if (!lb || !out_line || out_sz == 0) return LINE_ERR_INVALID;

    char *nl = (char *)memchr(lb->buf, '\n', lb->len);
    if (!nl) {
        return LINE_NEED_MORE;
    }

    size_t raw_len = (size_t)(nl - lb->buf);
    size_t consume = raw_len + 1;

    /* Kiểm tra dấu hiệu dòng vượt quá kích thước đã bị cắt trong line_buf_feed */
    if (raw_len == 1 && lb->buf[0] == '\x01') {
        if (consume < lb->len) {
            memmove(lb->buf, lb->buf + consume, lb->len - consume);
        }
        lb->len -= consume;
        out_line[0] = '\0';
        return LINE_ERR_TOO_LONG;
    }

    size_t clean_len = raw_len;
    if (clean_len > 0 && lb->buf[clean_len - 1] == '\r') {
        clean_len--;
    }

    if (clean_len + 1 > out_sz || clean_len >= PROTO_MAX_LINE) {
        if (consume < lb->len) {
            memmove(lb->buf, lb->buf + consume, lb->len - consume);
        }
        lb->len -= consume;
        out_line[0] = '\0';
        return LINE_ERR_TOO_LONG;
    }

    memcpy(out_line, lb->buf, clean_len);
    out_line[clean_len] = '\0';

    /* Dịch phần dữ liệu còn lại (nếu dính nhiều gói) về đầu bộ đệm */
    if (consume < lb->len) {
        memmove(lb->buf, lb->buf + consume, lb->len - consume);
    }
    lb->len -= consume;

    return LINE_OK;
}

int net_send_all(int sock_fd, const char *data, size_t len) {
    if (sock_fd < 0 || (!data && len > 0)) return -1;

    size_t total_sent = 0;
    while (total_sent < len) {
#ifdef _WIN32
        int n = send((SOCKET)sock_fd, data + total_sent, (int)(len - total_sent), 0);
        if (n == SOCKET_ERROR) {
            int err = WSAGetLastError();
            if (err == WSAEINTR) continue;
            return -1;
        }
#else
        ssize_t n = send(sock_fd, data + total_sent, len - total_sent, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
#endif
        if (n == 0) return -1;
        total_sent += (size_t)n;
    }
    return 0;
}

int net_send_line(int sock_fd, const char *line) {
    if (!line) return -1;
    size_t len = strlen(line);
    if (len == 0) {
        return net_send_all(sock_fd, "\n", 1);
    }
    if (line[len - 1] == '\n') {
        return net_send_all(sock_fd, line, len);
    }
    if (net_send_all(sock_fd, line, len) != 0) return -1;
    return net_send_all(sock_fd, "\n", 1);
}

int net_recv_feed(int sock_fd, LineBuffer *lb) {
    if (sock_fd < 0 || !lb) return -1;

    char tmp[1024];
#ifdef _WIN32
    int n = recv((SOCKET)sock_fd, tmp, (int)sizeof(tmp), 0);
    if (n == SOCKET_ERROR) {
        int err = WSAGetLastError();
        if (err == WSAEINTR) return 0;
        return -1;
    }
#else
    ssize_t n = recv(sock_fd, tmp, sizeof(tmp), 0);
    if (n < 0) {
        if (errno == EINTR) return 0;
        return -1;
    }
#endif
    if (n == 0) {
        return 0; /* Client đóng kết nối */
    }

    if (line_buf_feed(lb, tmp, (size_t)n) < 0) {
        return -1;
    }
    return (int)n;
}

int proto_parse_line(char *line, ProtoMsg *out_msg) {
    if (!line || !out_msg) return -1;

    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[--len] = '\0';
    }
    if (len == 0) return -1;

    memset(out_msg, 0, sizeof(*out_msg));

    char *tokens[PROTO_MAX_ARGS + 2];
    int count = 0;
    char *p = line;

    while (p && count < PROTO_MAX_ARGS + 2) {
        tokens[count++] = p;
        char *sep = strchr(p, '|');
        if (!sep) break;
        *sep = '\0';
        p = sep + 1;
    }

    if (count < 2 || tokens[0][0] == '\0' || tokens[1][0] == '\0') {
        return -1;
    }

    out_msg->cmd = tokens[0];
    out_msg->req_id = tokens[1];
    out_msg->argc = count - 2;
    for (int i = 0; i < out_msg->argc; i++) {
        out_msg->argv[i] = tokens[i + 2];
    }

    return 0;
}
