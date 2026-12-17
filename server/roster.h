#ifndef ROSTER_H
#define ROSTER_H

/* Những hàm C cần hỏi phần của B (người dùng, đội).
   Bây giờ dùng bản giả roster_stub.c. B làm xong thì thay bằng bản thật. */

enum { MAX_USERS = 30, MAX_TEAMS = 10, NAME_CAP = 32 };

int roster_find_user(const char *name);      /* mã người dùng theo tên, 0 nếu không có */
const char *roster_user_name(int user);
int roster_team_of(int user);                /* mã đội của người này, 0 nếu chưa có đội */
int roster_is_leader(int user);              /* 1 nếu là đội trưởng */
int roster_team_exists(int team);
const char *roster_team_name(int team);
int roster_member_count(int team);
int roster_add_member(int team, int user);   /* 1 nếu thêm được */

/* Hai hàm chỉ bản giả có, để tự thử */
int roster_dev_add_user(int user, const char *name);
int roster_dev_create_team(int leader, const char *team_name);

#endif