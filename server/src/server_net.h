#ifndef SERVER_NET_H
#define SERVER_NET_H

#include "line_io.h"
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SERVER_MAX_CLIENTS 128

typedef struct {
    int fd;
    int user_id; /* 0 = chua dang nhap, > 0 = da dang nhap */
    char ip[64];
    int port;
    LineBuffer lb;
} ClientConn;

typedef void (*ServerLineHandler)(ClientConn *client, const char *line);
typedef void (*ServerDisconnectHandler)(ClientConn *client);

/* Khoi tao / don dep tang mang (Winsock tren Windows, bo qua SIGPIPE tren POSIX) */
int server_net_startup(void);
void server_net_cleanup(void);

/* Tao socket TCP lang nghe: socket -> setsockopt(SO_REUSEADDR) -> bind -> listen */
int server_create_listener(int port);

/* Dang ky ham xu ly dong lenh va su kien ngat ket noi */
void server_set_handlers(ServerLineHandler on_line, ServerDisconnectHandler on_disconnect);
void server_set_tick(void (*tick)(time_t));

/* Vong lap select() phuc vu da client dong thoi (tra ve khi goi server_stop) */
int server_run(int listen_fd);
void server_stop(void);

/* Tien ich quan ly client & gui Push (dung cho team_set_send_fn) */
int server_send_to_user(int user_id, const char *line); /* 0 broadcasts to authenticated clients */
ClientConn *server_find_client_by_user(int user_id);
void server_close_socket(int fd);

#ifdef __cplusplus
}
#endif

#endif /* SERVER_NET_H */
