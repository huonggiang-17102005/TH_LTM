CC = gcc
CFLAGS = -Wall -Wextra -g -pthread -Icommon -Iserver/db -Iserver/src -Iclient_core

ifeq ($(OS),Windows_NT)
  NET_LIBS = -lws2_32
else
  NET_LIBS =
endif

.PHONY: all clean test-team test-line test-logger test-server test-auth test-acl test-client

all: quiz_server_stub test_team_stub test_line_io test_logger test_server_multi test_auth_register test_auth_session test_access_control test_client_net test_client_auth

quiz_server_stub: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c server/src/main.c
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

quiz_server: server/db/db.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c server/src/main.c
	$(CC) $(CFLAGS) -DUSE_SQLITE -o $@ $^ -lsqlite3 $(NET_LIBS)

test_access_control: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c tests/test_access_control.c
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_client_net: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c client_core/client_net.c client_core/client_team.c tests/test_client_net.c
	$(CC) $(CFLAGS) -o $@ $^ $(NET_LIBS)

test_client_auth: server/db/db_stub.c server/src/line_io.c server/src/logger.c server/src/server_net.c server/src/auth.c server/src/dispatcher.c server/src/team.c client_core/client_net.c client_core/client_auth.c tests/test_client_auth.c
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

clean:
	rm -f quiz_server quiz_server_stub test_line_io test_logger test_server_multi test_auth_register test_auth_session test_access_control test_client_net test_client_auth test_team_stub test_team_sqlite *.o *.exe *.log
