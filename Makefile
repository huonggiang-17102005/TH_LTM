CC = gcc
CFLAGS = -Wall -Wextra -g -pthread -Icommon -Iserver/db -Iserver/src -Iclient_core
GAME_SOURCES = server/game.c server/castle.c server/src/game_roster.c
SQLITE_LIBS ?= -lsqlite3

ifeq ($(OS),Windows_NT)
  NET_LIBS = -lws2_32
else
  NET_LIBS =
endif

.PHONY: all clean test-team test-line test-logger test-server test-auth test-acl test-client

all: quiz_server_stub test_team_stub test_line_io test_logger test_server_multi test_auth_register test_auth_session test_access_control test_client_net test_client_auth

quiz_server_stub: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c server/src/main.c $(GAME_SOURCES)
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

quiz_server: server/db/db.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c server/src/main.c $(GAME_SOURCES)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -DUSE_SQLITE -o $@ $^ $(SQLITE_LIBS) $(NET_LIBS)

test_access_control: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c tests/test_access_control.c $(GAME_SOURCES)
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_client_net: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c client_core/client_net.c client_core/client_team.c tests/test_client_net.c $(GAME_SOURCES)
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_client_auth: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c client_core/client_net.c client_core/client_auth.c tests/test_client_auth.c $(GAME_SOURCES)
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_auth_register: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c tests/test_auth_register.c
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_auth_session: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c tests/test_auth_session.c
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_line_io: server/src/line_io.c tests/test_line_io.c
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_logger: server/db/db_stub.c server/src/logger.c tests/test_logger.c
	$(CC) $(CFLAGS) -o $@ $^

test_server_multi: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c tests/test_server_multi.c
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_team_stub: server/db/db_stub.c server/src/team.c client_core/client_team.c tests/test_team.c
	$(CC) $(CFLAGS) -o $@ $^

# Dùng khi đã cài libsqlite3-dev trên Linux/WSL:
test_team_sqlite: server/db/db.c server/src/team.c client_core/client_team.c tests/test_team.c
	$(CC) $(CFLAGS) -o $@ $^ -lsqlite3

test_castle_sqlite: server/db/db.c server/db/castle_db.c server/castle.c tests/castle_db_test.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $(LDFLAGS) -o $@ $^ $(SQLITE_LIBS)

test_game: server/game.c server/castle.c tests/game_test.c
	$(CC) $(CFLAGS) -o $@ $^

test_game_demo: server/game.c server/castle.c tests/game_demo_test.c
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f quiz_server quiz_server_stub test_game_demo test_line_io test_logger test_server_multi test_auth_register test_auth_session test_access_control test_client_net test_client_auth test_team_stub test_team_sqlite test_castle_sqlite test_game *.o *.exe *.log
