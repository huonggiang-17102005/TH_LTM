#ifndef CLIENT_TEAM_H
#define CLIENT_TEAM_H

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*ClientSendLineFn)(int sock_fd, const char *line);

void client_team_set_send_fn(ClientSendLineFn fn);

int client_team_create(int sock_fd, const char *req_id, const char *team_name, const char *avatar_id);
int client_team_delete(int sock_fd, const char *req_id, int team_id);
int client_team_list(int sock_fd, const char *req_id);
int client_team_members(int sock_fd, const char *req_id, int team_id);
int client_team_join_request(int sock_fd, const char *req_id, int team_id);
int client_team_requests(int sock_fd, const char *req_id, int team_id);
int client_team_approve(int sock_fd, const char *req_id, int join_req_id);
int client_team_reject(int sock_fd, const char *req_id, int join_req_id);
int client_team_leave(int sock_fd, const char *req_id, int team_id);
int client_team_kick(int sock_fd, const char *req_id, int team_id, int target_user_id);

/* Kiểm tra và phân loại message push từ server (trả về 1 nếu là push của team) */
int client_team_is_push(const char *line);

#ifdef __cplusplus
}
#endif

#endif /* CLIENT_TEAM_H */
