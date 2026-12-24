#ifndef AUTH_H
#define AUTH_H

#include "line_io.h"
#include "server_net.h"

#define AUTH_HASH_HEX_LEN 65

/* Bam mat khau bang SHA-256 (kem salt theo username) ra chuoi hex 64 ky tu */
void auth_hash_password(const char *username, const char *password, char out_hex[AUTH_HASH_HEX_LEN]);

/* Kiem tra mat khau nhap vao voi chuoi hash da luu trong CSDL (1 = khop, 0 = sai) */
int auth_verify_password(const char *username, const char *password, const char *stored_hash);

/* Kiem tra hop le ten dang nhap va mat khau (1 = hop le, 0 = khong hop le) */
int auth_validate_username(const char *username);
int auth_validate_password(const char *password);

/* Xu ly lenh AUTH_REGISTER|req_id|username|password|[avatar_id]
 * Tra ve 1 neu da xu ly lenh, 0 neu khong phai lenh dang ky.
 */
int auth_handle_register(ClientConn *client, const ProtoMsg *msg, char *out_reply, int out_sz);

/* Xu ly lenh AUTH_LOGIN|req_id|username|password (kem kiem tra trung phien online) */
int auth_handle_login(ClientConn *client, const ProtoMsg *msg, char *out_reply, int out_sz);

/* Xu ly lenh AUTH_LOGOUT|req_id */
int auth_handle_logout(ClientConn *client, const ProtoMsg *msg, char *out_reply, int out_sz);

/* Don dep phien khi client mat ket noi TCP */
void auth_on_disconnect(ClientConn *client);

#endif /* AUTH_H */
