#include "../server/db/db.h"
#include "../server/src/auth.h"
#include "../server/src/line_io.h"
#include "../server/src/logger.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    assert(db_init(NULL) == DB_OK);
    logger_init(NULL);

    /* 1. Kiem tra ham bam SHA-256 va so khop mat khau */
    char h1[AUTH_HASH_HEX_LEN];
    char h2[AUTH_HASH_HEX_LEN];
    auth_hash_password("hiepsi_01", "matkhau123", h1);
    auth_hash_password("hiepsi_01", "matkhau123", h2);
    assert(strlen(h1) == 64);
    assert(strcmp(h1, h2) == 0);
    assert(strcmp(h1, "matkhau123") != 0);
    assert(auth_verify_password("hiepsi_01", "matkhau123", h1) == 1);
    assert(auth_verify_password("hiepsi_01", "saimatkhau", h1) == 0);

    /* 2. Kiem tra lenh AUTH_REGISTER hop le */
    ClientConn dummy;
    memset(&dummy, 0, sizeof(dummy));
    dummy.fd = -1;

    char line1[] = "AUTH_REGISTER|r1|hiepsi_01|123456|creature_knight";
    ProtoMsg msg;
    char reply[512];
    assert(proto_parse_line(line1, &msg) == 0);
    assert(auth_handle_register(&dummy, &msg, reply, sizeof(reply)) == 1);
    assert(strcmp(reply, "OK|r1|1|hiepsi_01|creature_knight\n") == 0);

    /* Xac nhan mat khau trong DB la dang hash 64 ky tu, khong phai plaintext */
    DbUser saved;
    assert(db_user_find_by_username("hiepsi_01", &saved) == DB_OK);
    assert(strcmp(saved.password_hash, "123456") != 0);
    assert(auth_verify_password("hiepsi_01", "123456", saved.password_hash) == 1);

    /* 3. Kiem tra dang ky trung ten -> ERR_EXISTS */
    char line2[] = "AUTH_REGISTER|r2|hiepsi_01|999999";
    assert(proto_parse_line(line2, &msg) == 0);
    assert(auth_handle_register(&dummy, &msg, reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "ERR|r2|ERR_EXISTS|", 18) == 0);

    /* 4. Kiem tra ten dang nhap khong hop le -> ERR_BAD_ARGS */
    char line3[] = "AUTH_REGISTER|r3|ab|123456";
    assert(proto_parse_line(line3, &msg) == 0);
    assert(auth_handle_register(&dummy, &msg, reply, sizeof(reply)) == 1);
    assert(strncmp(reply, "ERR|r3|ERR_BAD_ARGS|", 20) == 0);

    db_close();
    logger_close();
    printf("[PASS] Kiem thu dang ky tai khoan va bam mat khau SHA-256 thanh cong!\n");
    return 0;
}
