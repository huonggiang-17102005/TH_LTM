CC = gcc
CFLAGS = -Wall -Wextra -g -pthread -Icommon -Iserver/db -Iserver/src -Iclient_core

.PHONY: all clean test-team test-line test-logger

all: test_team_stub test_line_io test_logger

test_line_io: server/src/line_io.c tests/test_line_io.c
	$(CC) $(CFLAGS) -o $@ $^

test_logger: server/db/db_stub.c server/src/logger.c tests/test_logger.c
	$(CC) $(CFLAGS) -o $@ $^

test_team_stub: server/db/db_stub.c server/src/team.c client_core/client_team.c tests/test_team.c
	$(CC) $(CFLAGS) -o $@ $^

# Dùng khi đã cài libsqlite3-dev trên Linux/WSL:
test_team_sqlite: server/db/db.c server/src/team.c client_core/client_team.c tests/test_team.c
	$(CC) $(CFLAGS) -o $@ $^ -lsqlite3

clean:
	rm -f test_line_io test_logger test_team_stub test_team_sqlite *.o *.exe *.log
