#include "../server/db/db.h"
#include "../server/src/team.h"
#include "../client_core/client_team.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static char g_last_push[256];
static int g_last_push_user = 0;

static int mock_send_push(int user_id, const char *line) {
    g_last_push_user = user_id;
    snprintf(g_last_push, sizeof(g_last_push), "%s", line);
    return 0;
}

int main(void) {
    assert(db_init(NULL) == DB_OK);
    team_set_send_fn(mock_send_push);

    int u1 = 0, u2 = 0, u3 = 0, u4 = 0;
    assert(db_user_create("alice", "h1", "creature_knight", &u1) == DB_OK);
    assert(db_user_create("bob", "h2", "creature_slime", &u2) == DB_OK);
    assert(db_user_create("carol", "h3", "creature_mage", &u3) == DB_OK);
    assert(db_user_create("dave", "h4", "creature_orc", &u4) == DB_OK);

    char reply[1024];

    /* 1. Tao doi */
    assert(team_handle_command(u1, "TEAM_CREATE|r1|RongLua|creature_knight\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r1|1|", 8) == 0);

    /* 2. Gui yeu cau tham gia -> push toi doi truong u1 */
    g_last_push_user = 0;
    assert(team_handle_command(u2, "TEAM_JOIN_REQ|r2|1\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r2|1", 7) == 0);
    assert(g_last_push_user == u1);
    assert(client_team_is_push(g_last_push) == 1);

    /* 3. Duyet u2 va u3 */
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|r3|1\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r3|1", 7) == 0);

    assert(team_handle_command(u3, "TEAM_JOIN_REQ|r4|1\n", reply, sizeof(reply)) == 1);
    assert(team_handle_command(u1, "TEAM_JOIN_APPROVE|r5|2\n", reply, sizeof(reply)) == 1);

    /* 4. Nguoi thu 4 bi chan vi toi da 3 nguoi/doi */
    assert(team_handle_command(u4, "TEAM_JOIN_REQ|r6|1\n", reply, sizeof(reply)) == 1);
    assert(strstr(reply, "ERR_TEAM_FULL") != NULL);

    /* 5. Kick u3 */
    assert(team_handle_command(u1, "TEAM_KICK|r7|1|3\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r7|3", 7) == 0);

    /* 6. u2 roi doi */
    assert(team_handle_command(u2, "TEAM_LEAVE|r8|1\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r8|1", 7) == 0);

    /* 7. Xoa doi */
    assert(team_handle_command(u1, "TEAM_DELETE|r9|1\n", reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "OK|r9|1", 7) == 0);

    db_close();
    printf("All team C tests passed!\n");
    return 0;
}
