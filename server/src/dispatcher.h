#ifndef DISPATCHER_H
#define DISPATCHER_H

#include "server_net.h"

/* Kiem tra lenh co duoc phep goi khi chua dang nhap hay khong (1 = cong khai, 0 = can dang nhap) */
int server_is_public_command(const char *cmd);

/* Bo dieu phoi lenh trung tam:
 * - Kiem soat quyen truy cap truoc moi lenh (chan moi lenh nghiep vu neu client->user_id == 0)
 * - Phan luong toi module Auth (A), Team (B), va san sang cho Map (C) / Castle (D)
 */
void server_dispatch_line(ClientConn *client, const char *raw_line);

#endif /* DISPATCHER_H */
