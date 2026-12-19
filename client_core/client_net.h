#ifndef CLIENT_NET_H
#define CLIENT_NET_H

#include <stddef.h>
#include "../common/protocol_auth.h"

#define CLIENT_RECV_BUF_CAP (PROTO_MAX_LINE * 2)

/* Bo dem doc dong cho Client Core C (xu ly dinh/vo goi TCP) */
typedef struct {
    char buf[CLIENT_RECV_BUF_CAP];
    size_t len;
} ClientRecvBuf;

/* Khoi tao / don dep tang mang phia Client */
int client_net_startup(void);
void client_net_cleanup(void);

/* Mo ket noi TCP toi server (tra ve sock_fd >= 0 neu thanh cong, -1 neu loi) */
int client_connect(const char *host, int port);
void client_disconnect(int sock_fd);

/* Gui du len byte qua socket TCP */
int send_all(int sock_fd, const char *data, size_t len);

/* Gui 1 dong lenh ket thuc bang '\n' (tuong thich ClientSendLineFn cua client_team.h) */
int client_send_line(int sock_fd, const char *line);

/* Khoi tao bo dem va doc 1 dong hoan chinh (bo '\r' va '\n').
 * Tra ve:
 *   1  : doc duoc 1 dong hop le vao out_line
 *   0  : server da dong ket noi
 *  -1  : loi socket hoac dong qua dai
 */
void client_recv_buf_init(ClientRecvBuf *rb);
int recv_line(int sock_fd, ClientRecvBuf *rb, char *out_line, size_t out_sz);

#endif /* CLIENT_NET_H */
