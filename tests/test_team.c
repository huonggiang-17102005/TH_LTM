#include "../server/db/db.h"
#include "../server/src/team.h"
#include "../client_core/client_team.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static char g_last_push[256];
static int g_last_push_user = 0;
static char g_last_client_line[256];

static int mock_send_push(int user_id, const char *line) {
    g_last_push_user = user_id;
    snprintf(g_last_push, sizeof(g_last_push), "%s", line);
    return 0;
}

static int mock_client_send(int sock_fd, const char *line) {
    (void)sock_fd;
    snprintf(g_last_client_line, sizeof(g_last_client_line), "%s", line);
    return 0;
}

int main(void) {
    assert(db_init(NULL) == DB_OK);
    assert(db_begin() == DB_OK);
    assert(db_commit() == DB_OK);
    assert(db_begin() == DB_OK);
    assert(db_rollback() == DB_OK);
    team_set_send_fn(mock_send_push);

    /* 0. Test toàn bộ hàm client_team_* */
    assert(client_team_list(1, "c0") == -1); /* chưa gắn send_fn */
    client_team_set_send_fn(mock_client_send);
    assert(client_team_create(1, "c1", "RongLua", "creature_knight") == 0);
    assert(strcmp(g_last_client_line, "TEAM_CREATE|c1|RongLua|creature_knight\n") == 0);
    assert(client_team_delete(1, "c2", 1) == 0);
    assert(strcmp(g_last_client_line, "TEAM_DELETE|c2|1\n") == 0);
    assert(client_team_list(1, "c3") == 0);
    assert(strcmp(g_last_client_line, "TEAM_LIST|c3\n") == 0);
    assert(client_team_members(1, "c4", 1) == 0);
    assert(strcmp(g_last_client_line, "TEAM_MEMBERS|c4|1\n") == 0);
    assert(client_team_join_request(1, "c5", 1) == 0);
    assert(strcmp(g_last_client_line, "TEAM_JOIN_REQ|c5|1\n") == 0);
    assert(client_team_requests(1, "c6", 1) == 0);
    assert(strcmp(g_last_client_line, "TEAM_REQUESTS|c6|1\n") == 0);
    assert(client_team_approve(1, "c7", 9) == 0);
    assert(strcmp(g_last_client_line, "TEAM_JOIN_APPROVE|c7|9\n") == 0);
    assert(client_team_reject(1, "c8", 9) == 0);
    assert(strcmp(g_last_client_line, "TEAM_JOIN_REJECT|c8|9\n") == 0);
    assert(client_team_leave(1, "c9", 1) == 0);
    assert(strcmp(g_last_client_line, "TEAM_LEAVE|c9|1\n") == 0);
    assert(client_team_kick(1, "c10", 1, 3) == 0);
    assert(strcmp(g_last_client_line, "TEAM_KICK|c10|1|3\n") == 0);
    assert(client_team_is_push("PUSH_JOIN_REQ|0|1") == 1);
    assert(client_team_is_push("PUSH_TEAM_UPDATE|0|1|approved") == 1);
    assert(client_team_is_push("PUSH_KICKED|0|1") == 1);
    assert(client_team_is_push("OK|c1|1") == 0);
    assert(client_team_is_push(NULL) == 0);

    int u1 = 0, u2 = 0, u3 = 0, u4 = 0, u5 = 0;
    assert(db_user_create(NULL, "h", NULL, NULL) == DB_ERR);
    assert(db_user_create("alice", "h1", "creature_knight", &u1) == DB_OK);
    assert(db_user_create("alice", "h1", "creature_knight", &u1) == DB_ERR_EXISTS);
    assert(db_user_create("bob", "h2", "creature_slime", &u2) == DB_OK);
    assert(db_user_create("carol", "h3", "creature_mage", &u3) == DB_OK);
    assert(db_user_create("dave", "h4", "creature_orc", &u4) == DB_OK);
    assert(db_user_create("eve", "h5", NULL, &u5) == DB_OK);

    DbUser tmp_u;
    assert(db_user_find_by_username(NULL, &tmp_u) == DB_ERR);
    assert(db_user_find_by_username("alice", &tmp_u) == DB_OK && tmp_u.id == u1);
    assert(db_user_find_by_username("nobody", &tmp_u) == DB_ERR_NOT_FOUND);
    assert(db_user_find_by_id(u1, NULL) == DB_ERR);
    assert(db_user_find_by_id(999, &tmp_u) == DB_ERR_NOT_FOUND);

    char reply[1024];

    /* 1. Tạo đội + các nhánh lỗi */
    assert(team_handle_command(u1, NULL, reply, sizeof(reply)) == 0);
    assert(team_handle_command(u1, "ONLYONE\n", reply, sizeof(reply)) == 0);
    assert(team_handle_command(u1, "UNKNOWN|r0\n", reply, sizeof(reply)) == 0);
    assert(team_handle_command(u1, "TEAM_CREATE|r0\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);

    assert(team_handle_command(u1, "TEAM_CREATE|r1|RongLua|creature_knight\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r1|1|", 8) == 0);
    assert(team_handle_command(u1, "TEAM_CREATE|r1b|DoiKhac\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_EXISTS") != NULL);
    assert(team_handle_command(u2, "TEAM_CREATE|r1c|RongLua\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_EXISTS") != NULL);

    /* TEAM_LIST và TEAM_MEMBERS */
    assert(team_handle_command(u1, "TEAM_LIST|rl1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "OK|rl1|1|1:RongLua:") != NULL);
    assert(team_handle_command(u1, "TEAM_MEMBERS|rm0\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);
    assert(team_handle_command(u1, "TEAM_MEMBERS|rm1|999\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u1, "TEAM_MEMBERS|rm2|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "alice:creature_knight:1") != NULL);

    /* 2. Gửi yêu cầu tham gia, liệt kê yêu cầu, từ chối và phê duyệt */
    assert(team_handle_command(u2, "TEAM_JOIN_REQ|r2a\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);
    assert(team_handle_command(u2, "TEAM_JOIN_REQ|r2b|999\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);

    g_last_push_user = 0;
    assert(team_handle_command(u2, "TEAM_JOIN_REQ|r2|1\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r2|1", 7) == 0);
    assert(g_last_push_user == u1);
    assert(client_team_is_push(g_last_push) == 1);
    /* Trùng yêu cầu pending */
    assert(team_handle_command(u2, "TEAM_JOIN_REQ|r2dup|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_EXISTS") != NULL);

    /* TEAM_REQUESTS: thiếu args, không tìm thấy, không phải leader, và leader xem */
    assert(team_handle_command(u1, "TEAM_REQUESTS|rq0\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);
    assert(team_handle_command(u1, "TEAM_REQUESTS|rq1|999\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u2, "TEAM_REQUESTS|rq2|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_FORBIDDEN") != NULL);
    assert(team_handle_command(u1, "TEAM_REQUESTS|rq3|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "OK|rq3|1|1:2:bob:") != NULL);

    /* TEAM_JOIN_REJECT: lỗi + từ chối hợp lệ */
    assert(team_handle_command(u1, "TEAM_JOIN_REJECT|rj0\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);
    assert(team_handle_command(u1, "TEAM_JOIN_REJECT|rj1|999\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u2, "TEAM_JOIN_REJECT|rj2|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_FORBIDDEN") != NULL);
    assert(team_handle_command(u1, "TEAM_JOIN_REJECT|rj3|1\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|rj3|1", 8) == 0);
    assert(strstr(g_last_push, "rejected") != NULL);

    /* 3. u2 gửi lại và duyệt u2, u3 */
    assert(team_handle_command(u2, "TEAM_JOIN_REQ|r2re|1\n", reply, sizeof(reply)) == 1); /* req 2 */
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|ra0\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|ra1|999\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u2, "TEAM_JOIN_APPROVE|ra2|2\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_FORBIDDEN") != NULL);
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|r3|2\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r3|1", 7) == 0);
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|r3dup|2\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);

    assert(team_handle_command(u2, "TEAM_JOIN_REQ|r3in|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_EXISTS") != NULL);

    assert(team_handle_command(u3, "TEAM_JOIN_REQ|r4|1\n", reply, sizeof(reply)) == 1); /* req 3 */
    assert(team_handle_command(u5, "TEAM_JOIN_REQ|r4b|1\n", reply, sizeof(reply)) == 1); /* req 4 */
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|r5|3\n", reply, sizeof(reply)) == 1);

    /* 4. Đội đã đủ 3 người: người thứ 4 xin vào & duyệt req 4 đều bị ERR_TEAM_FULL */
    assert(team_handle_command(u4, "TEAM_JOIN_REQ|r6|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_FULL") != NULL);
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|r6b|4\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_FULL") != NULL);

    /* 5. Kick: thiếu args, không tìm thấy, không phải leader, tự kick, kick người ngoài, kick u3 */
    assert(team_handle_command(u1, "TEAM_KICK|rk0|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);
    assert(team_handle_command(u1, "TEAM_KICK|rk1|999|3\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u2, "TEAM_KICK|rk2|1|3\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_FORBIDDEN") != NULL);
    assert(team_handle_command(u1, "TEAM_KICK|rk3|1|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_FORBIDDEN") != NULL);
    assert(team_handle_command(u1, "TEAM_KICK|rk4|1|4\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u1, "TEAM_KICK|r7|1|3\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r7|3", 7) == 0);
    assert(strstr(g_last_push, "PUSH_KICKED") != NULL);

    /* 6. Rời đội: thiếu args, không tìm thấy, leader rời, người ngoài rời, u2 rời */
    assert(team_handle_command(u2, "TEAM_LEAVE|rlv0\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);
    assert(team_handle_command(u2, "TEAM_LEAVE|rlv1|999\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u1, "TEAM_LEAVE|rlv2|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_FORBIDDEN") != NULL);
    assert(team_handle_command(u4, "TEAM_LEAVE|rlv3|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u2, "TEAM_LEAVE|r8|1\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r8|1", 7) == 0);

    /* Thêm lại u5 vào đội trước khi xóa đội để kiểm tra push deleted tới thành viên */
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|r8b|4\n", reply, sizeof(reply)) == 1);
    assert(team_handle_command(u4, "TEAM_CREATE|r8c|HacLong\n", reply, sizeof(reply)) == 1);

    /* Kiểm tra các hàm tiện ích DB stub còn lại */
    DbTeam tmp_t;
    assert(db_team_get(1, NULL) == DB_ERR);
    assert(db_team_get_by_user(u5, NULL) == DB_ERR);
    assert(db_team_get_by_user(u5, &tmp_t) == DB_OK && tmp_t.id == 1);
    assert(db_team_get_by_user(u3, &tmp_t) == DB_ERR_NOT_FOUND);
    assert(db_team_list(NULL, 1, NULL) == DB_ERR);
    assert(db_team_list_members(1, NULL, 1, NULL) == DB_ERR);
    assert(db_join_request_list_by_team(1, NULL, 1, NULL) == DB_ERR);
    assert(db_join_request_get(1, NULL) == DB_ERR);
    assert(db_team_create(NULL, u3, NULL, NULL) == DB_ERR);
    assert(db_team_create("NoLeader", 999, NULL, NULL) == DB_ERR_NOT_FOUND);
    assert(db_team_update_resources(999, 10, 0, 0, 0) == DB_ERR_NOT_FOUND);
    assert(db_team_update_resources(1, 100, 50, 20, 5) == DB_OK);
    assert(db_team_update_resources(1, -200, 0, 0, 0) == DB_ERR);
    assert(db_inventory_add(1, "defense", "fence", 1) == DB_OK);
    DbCastle tmp_c;
    assert(db_castle_get(1, NULL) == DB_ERR);
    assert(db_castle_get(1, &tmp_c) == DB_ERR_NOT_FOUND);
    assert(db_castle_update_defense(1, "fence", 200) == DB_OK);
    assert(db_castle_set_owner(1, 1, 2) == DB_OK);
    assert(db_log_add(u1, "TEST", "ok") == DB_OK);

    /* 7. Xóa đội: thiếu args, không tìm thấy, không phải leader, và leader xóa khi còn thành viên u5 */
    assert(team_handle_command(u1, "TEAM_DELETE|rd0\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_BAD_ARGS") != NULL);
    assert(team_handle_command(u1, "TEAM_DELETE|rd1|999\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_NOT_FOUND") != NULL);
    assert(team_handle_command(u5, "TEAM_DELETE|rd2|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_FORBIDDEN") != NULL);
    g_last_push_user = 0;
    assert(team_handle_command(u1, "TEAM_DELETE|r9|1\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r9|1", 7) == 0);
    assert(g_last_push_user == u5 && strstr(g_last_push, "deleted") != NULL);

    db_close();
    printf("All team C tests passed!\n");
    return 0;
}
