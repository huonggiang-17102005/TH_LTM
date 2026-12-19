CC = gcc
CFLAGS = -Wall -Wextra -g -pthread -Icommon -Iserver/db -Iserver/src -Iclient_core

.PHONY: all clean test-team

all: test_team_stub

test_team_stub: server/db/db_stub.c server/src/team.c client_core/client_team.c tests/test_team.c
	$(CC) $(CFLAGS) -o $@ $^

# Dùng khi đã cài libsqlite3-dev trên Linux/WSL:
test_team_sqlite: server/db/db.c server/src/team.c client_core/client_team.c tests/test_team.c
	$(CC) $(CFLAGS) -o $@ $^ -lsqlite3

test_castle_sqlite: server/db/db.c server/db/castle_db.c server/castle.c tests/castle_db_test.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) -o $@ $^ -lsqlite3

clean:
	rm -f test_team_stub test_team_sqlite test_castle_sqlite *.o
