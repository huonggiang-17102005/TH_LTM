#ifndef CASTLE_DB_H
#define CASTLE_DB_H

/* Called after authentication. Input and output use the shared request-ID
   protocol. The optional push function sends a framed line to a user. */
int castle_db_handle(int user_id, const char *line, char *reply, int reply_size,
                     int (*send_to_user)(int, const char *));

#endif
