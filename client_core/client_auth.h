#ifndef CLIENT_AUTH_H
#define CLIENT_AUTH_H

#include <stddef.h>
#include "client_net.h"

#define CLIENT_AUTH_MAX_NAME 64
#define CLIENT_AUTH_MAX_MSG  256

/* Ket qua tra ve tu server sau lenh dang ky / dang nhap / dang xuat */
typedef struct {
    int ok;                                /* 1 = OK, 0 = ERR */
    int user_id;
    char username[CLIENT_AUTH_MAX_NAME];
    char avatar_id[CLIENT_AUTH_MAX_NAME];
    char err_code[CLIENT_AUTH_MAX_NAME];
    char err_msg[CLIENT_AUTH_MAX_MSG];
} ClientAuthResult;

/* Gui lenh xac thuc qua TCP (khong cho phan hoi) */
int client_auth_send_register(int sock_fd, const char *req_id,
                              const char *username, const char *password,
                              const char *avatar_id);
int client_auth_send_login(int sock_fd, const char *req_id,
                           const char *username, const char *password);
int client_auth_send_logout(int sock_fd, const char *req_id);

/* Phan tich 1 dong phan hoi OK|... hoac ERR|... khop voi req_id */
int client_auth_parse_reply(const char *line, const char *req_id, ClientAuthResult *out);

/* Gui lenh va cho phan hoi tuong ung (tu bo qua ban tin PUSH_* den xen ngang).
 * Tra ve 0 neu nhan duoc phan hoi (kiem tra out->ok), -1 neu loi mang / mat ket noi.
 */
int client_auth_register(int sock_fd, ClientRecvBuf *rb,
                         const char *username, const char *password,
                         const char *avatar_id, ClientAuthResult *out);
int client_auth_login(int sock_fd, ClientRecvBuf *rb,
                      const char *username, const char *password,
                      ClientAuthResult *out);
int client_auth_logout(int sock_fd, ClientRecvBuf *rb, ClientAuthResult *out);

#endif /* CLIENT_AUTH_H */
