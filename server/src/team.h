#ifndef TEAM_H
#define TEAM_H

#ifdef __cplusplus
extern "C" {
#endif

/* Callback do lõi server (Người A) cung cấp để gửi 1 dòng tới socket của user_id đang online */
typedef int (*TeamSendFn)(int user_id, const char *line);

void team_set_send_fn(TeamSendFn send_fn);

/* Xử lý 1 dòng lệnh thuộc dải TEAM_* cho user_id đã xác thực.
 * Trả về 1 nếu đã xử lý lệnh, 0 nếu không phải lệnh của module team.
 */
int team_handle_command(int user_id, const char *line, char *out_reply, int out_sz);

#ifdef __cplusplus
}
#endif

#endif /* TEAM_H */
