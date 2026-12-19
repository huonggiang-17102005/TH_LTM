#include "../server/src/line_io.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    LineBuffer lb;
    char line[PROTO_MAX_LINE];

    /* 1. Kiem tra truong hop vo goi (1 ban tin bi chia thanh 3 lan recv) */
    line_buf_init(&lb);
    assert(line_buf_feed(&lb, "AUTH_LO", 7) == 0);
    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_NEED_MORE);

    assert(line_buf_feed(&lb, "GIN|r1|hiepsi_", 14) == 0);
    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_NEED_MORE);

    assert(line_buf_feed(&lb, "01|123456\n", 10) == 0);
    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_OK);
    assert(strcmp(line, "AUTH_LOGIN|r1|hiepsi_01|123456") == 0);
    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_NEED_MORE);

    /* 2. Kiem tra truong hop dinh goi (3 ban tin gop chung trong 1 lan recv) */
    const char *sticky = "PING|r10\nAUTH_LOGIN|r11|alice|pass\r\nTEAM_LIST|r12\n";
    assert(line_buf_feed(&lb, sticky, strlen(sticky)) == 0);

    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_OK);
    assert(strcmp(line, "PING|r10") == 0);

    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_OK);
    assert(strcmp(line, "AUTH_LOGIN|r11|alice|pass") == 0);

    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_OK);
    assert(strcmp(line, "TEAM_LIST|r12") == 0);

    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_NEED_MORE);

    /* 3. Kiem tra ket hop vua dinh goi vua vo goi */
    const char *mixed1 = "PING|r20\nTEAM_CRE";
    const char *mixed2 = "ATE|r21|BachHo|creature_knight\n";
    assert(line_buf_feed(&lb, mixed1, strlen(mixed1)) == 0);
    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_OK);
    assert(strcmp(line, "PING|r20") == 0);
    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_NEED_MORE);

    assert(line_buf_feed(&lb, mixed2, strlen(mixed2)) == 0);
    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_OK);
    assert(strcmp(line, "TEAM_CREATE|r21|BachHo|creature_knight") == 0);

    /* 4. Kiem tra dong vuot qua PROTO_MAX_LINE va khoi phuc o dong tiep theo */
    char big_chunk[2500];
    memset(big_chunk, 'A', sizeof(big_chunk));
    assert(line_buf_feed(&lb, big_chunk, sizeof(big_chunk)) == 0);
    assert(line_buf_feed(&lb, big_chunk, sizeof(big_chunk)) == 0);
    assert(line_buf_feed(&lb, "\nPING|r99\n", 10) == 0);

    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_ERR_TOO_LONG);
    assert(line_buf_pop_line(&lb, line, sizeof(line)) == LINE_OK);
    assert(strcmp(line, "PING|r99") == 0);

    /* 5. Kiem tra tach truong lenh proto_parse_line */
    ProtoMsg msg;
    char sample[] = "AUTH_REGISTER|req_5|hiepsi_01|mk123|creature_mage";
    assert(proto_parse_line(sample, &msg) == 0);
    assert(strcmp(msg.cmd, "AUTH_REGISTER") == 0);
    assert(strcmp(msg.req_id, "req_5") == 0);
    assert(msg.argc == 3);
    assert(strcmp(msg.argv[0], "hiepsi_01") == 0);
    assert(strcmp(msg.argv[1], "mk123") == 0);
    assert(strcmp(msg.argv[2], "creature_mage") == 0);

    printf("[PASS] Tat ca kiem thu truyen dong, tach message, dinh/vo goi thanh cong!\n");
    return 0;
}
