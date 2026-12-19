#include "../server/db/db.h"
#include "../server/src/logger.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    const char *tmp_log = "test_logger_tmp.log";
    remove(tmp_log);

    assert(db_init(NULL) == DB_OK);
    assert(logger_init(tmp_log) == 0);

    LOG_INFO(0, "SERVER_START", "Lang nghe tren cong %d", 9000);
    LOG_INFO(1, "AUTH_LOGIN", "Tai khoan %s dang nhap thanh cong", "hiepsi_01");
    LOG_WARN(0, "AUTH_FAIL", "Sai mat khau cho tai khoan %s", "hiepsi_01");
    LOG_ERROR(1, "DISCONNECT", "Mat ket noi dot ngot tren fd=%d", 5);

    logger_close();

    /* Kiem tra file log da duoc ghi day du */
    FILE *f = fopen(tmp_log, "r");
    assert(f != NULL);

    char content[2048];
    size_t n = fread(content, 1, sizeof(content) - 1, f);
    content[n] = '\0';
    fclose(f);

    assert(strstr(content, "[INFO] [user=0] [SERVER_START] Lang nghe tren cong 9000") != NULL);
    assert(strstr(content, "[INFO] [user=1] [AUTH_LOGIN] Tai khoan hiepsi_01 dang nhap thanh cong") != NULL);
    assert(strstr(content, "[WARN] [user=0] [AUTH_FAIL] Sai mat khau cho tai khoan hiepsi_01") != NULL);
    assert(strstr(content, "[ERROR] [user=1] [DISCONNECT] Mat ket noi dot ngot tren fd=5") != NULL);

    remove(tmp_log);
    printf("[PASS] Kiem thu module ghi log thanh cong!\n");
    return 0;
}
