#include "auth.h"
#include "logger.h"
#include "../db/db.h"
#include "../../common/protocol_auth.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ======================== CAI DAT SHA-256 THUAN C (FIPS 180-4) ======================== */

typedef struct {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t data[64];
    size_t datalen;
} Sha256Ctx;

static const uint32_t SHA256_K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static uint32_t rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32u - n));
}

static void sha256_transform(Sha256Ctx *ctx, const uint8_t block[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)block[i * 4] << 24) |
               ((uint32_t)block[i * 4 + 1] << 16) |
               ((uint32_t)block[i * 4 + 2] << 8) |
               ((uint32_t)block[i * 4 + 3]);
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = ctx->state[0];
    uint32_t b = ctx->state[1];
    uint32_t c = ctx->state[2];
    uint32_t d = ctx->state[3];
    uint32_t e = ctx->state[4];
    uint32_t f = ctx->state[5];
    uint32_t g = ctx->state[6];
    uint32_t h = ctx->state[7];

    for (int i = 0; i < 64; i++) {
        uint32_t S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + S1 + ch + SHA256_K[i] + w[i];
        uint32_t S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = S0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

static void sha256_init(Sha256Ctx *ctx) {
    ctx->datalen = 0;
    ctx->bitlen = 0;
    ctx->state[0] = 0x6a09e667u;
    ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u;
    ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu;
    ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu;
    ctx->state[7] = 0x5be0cd19u;
}

static void sha256_update(Sha256Ctx *ctx, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        ctx->data[ctx->datalen++] = data[i];
        if (ctx->datalen == 64) {
            sha256_transform(ctx, ctx->data);
            ctx->bitlen += 512;
            ctx->datalen = 0;
        }
    }
}

static void sha256_final(Sha256Ctx *ctx, uint8_t hash[32]) {
    size_t i = ctx->datalen;

    if (ctx->datalen < 56) {
        ctx->data[i++] = 0x80;
        while (i < 56) ctx->data[i++] = 0x00;
    } else {
        ctx->data[i++] = 0x80;
        while (i < 64) ctx->data[i++] = 0x00;
        sha256_transform(ctx, ctx->data);
        memset(ctx->data, 0, 56);
    }

    ctx->bitlen += (uint64_t)ctx->datalen * 8;
    for (int j = 0; j < 8; j++) {
        ctx->data[63 - j] = (uint8_t)((ctx->bitlen >> (j * 8)) & 0xffu);
    }
    sha256_transform(ctx, ctx->data);

    for (int j = 0; j < 8; j++) {
        hash[j * 4]     = (uint8_t)((ctx->state[j] >> 24) & 0xffu);
        hash[j * 4 + 1] = (uint8_t)((ctx->state[j] >> 16) & 0xffu);
        hash[j * 4 + 2] = (uint8_t)((ctx->state[j] >> 8) & 0xffu);
        hash[j * 4 + 3] = (uint8_t)(ctx->state[j] & 0xffu);
    }
}

void auth_hash_password(const char *username, const char *password, char out_hex[AUTH_HASH_HEX_LEN]) {
    static const char *hex_chars = "0123456789abcdef";
    char salted[256];
    snprintf(salted, sizeof(salted), "quiz_castle_v1:%s:%s",
             username ? username : "", password ? password : "");

    Sha256Ctx ctx;
    uint8_t digest[32];
    sha256_init(&ctx);
    sha256_update(&ctx, (const uint8_t *)salted, strlen(salted));
    sha256_final(&ctx, digest);

    for (int i = 0; i < 32; i++) {
        out_hex[i * 2]     = hex_chars[(digest[i] >> 4) & 0x0f];
        out_hex[i * 2 + 1] = hex_chars[digest[i] & 0x0f];
    }
    out_hex[64] = '\0';
}

int auth_verify_password(const char *username, const char *password, const char *stored_hash) {
    if (!username || !password || !stored_hash) return 0;

    char computed[AUTH_HASH_HEX_LEN];
    auth_hash_password(username, password, computed);

    if (strlen(stored_hash) != 64) return 0;

    /* So sanh hang thoi gian */
    unsigned char diff = 0;
    for (int i = 0; i < 64; i++) {
        diff |= (unsigned char)(computed[i] ^ stored_hash[i]);
    }
    return diff == 0 ? 1 : 0;
}

/* ======================== KIEM TRA HOP LE & DANG KY ======================== */

int auth_validate_username(const char *username) {
    if (!username) return 0;
    size_t len = strlen(username);
    if (len < 3 || len > 32) return 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)username[i];
        if (!(isalnum(ch) || ch == '_')) return 0;
    }
    return 1;
}

int auth_validate_password(const char *password) {
    if (!password) return 0;
    size_t len = strlen(password);
    if (len < 3 || len > 64) return 0;
    for (size_t i = 0; i < len; i++) {
        char ch = password[i];
        if (ch == '|' || ch == '\r' || ch == '\n') return 0;
    }
    return 1;
}

static int auth_validate_avatar_id(const char *avatar_id) {
    if (!avatar_id) return 0;
    size_t len = strlen(avatar_id);
    if (len == 0 || len > 63) return 0;
    for (size_t i = 0; i < len; i++) {
        char ch = avatar_id[i];
        if (ch == '|' || ch == ':' || ch == '\r' || ch == '\n') return 0;
    }
    return 1;
}

int auth_handle_register(ClientConn *client, const ProtoMsg *msg, char *out_reply, int out_sz) {
    if (!msg || !out_reply || out_sz <= 0) return 0;
    if (strcmp(msg->cmd, CMD_AUTH_REGISTER) != 0) return 0;

    if (client && client->user_id > 0) {
        snprintf(out_reply, out_sz,
                 "ERR|%s|%s|Phien da dang nhap, vui long dang xuat truoc khi dang ky\n",
                 msg->req_id, ERR_FORBIDDEN);
        return 1;
    }

    if (msg->argc < 2) {
        snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu ten dang nhap hoac mat khau\n",
                 msg->req_id, ERR_BAD_ARGS);
        return 1;
    }

    const char *username = msg->argv[0];
    const char *password = msg->argv[1];
    const char *avatar_id = (msg->argc >= 3 && msg->argv[2][0] != '\0')
                                ? msg->argv[2]
                                : "creature_slime";

    if (!auth_validate_username(username)) {
        snprintf(out_reply, out_sz,
                 "ERR|%s|%s|Ten dang nhap phai dai 3-32 ky tu (chi gom chu, so, _)\n",
                 msg->req_id, ERR_BAD_ARGS);
        return 1;
    }

    if (!auth_validate_password(password)) {
        snprintf(out_reply, out_sz,
                 "ERR|%s|%s|Mat khau phai dai 3-64 ky tu hop le\n",
                 msg->req_id, ERR_BAD_ARGS);
        return 1;
    }

    if (!auth_validate_avatar_id(avatar_id)) {
        snprintf(out_reply, out_sz,
                 "ERR|%s|%s|Avatar khong hop le\n",
                 msg->req_id, ERR_BAD_ARGS);
        return 1;
    }

    char password_hash[AUTH_HASH_HEX_LEN];
    auth_hash_password(username, password, password_hash);

    int new_user_id = 0;
    int rc = db_user_create(username, password_hash, avatar_id, &new_user_id);
    if (rc == DB_ERR_EXISTS) {
        LOG_WARN(0, "AUTH_REGISTER_FAIL", "Ten dang nhap '%s' da ton tai", username);
        snprintf(out_reply, out_sz, "ERR|%s|%s|Ten dang nhap da ton tai\n",
                 msg->req_id, ERR_EXISTS);
        return 1;
    }
    if (rc != DB_OK) {
        LOG_ERROR(0, "AUTH_REGISTER_ERR", "Loi CSDL khi tao tai khoan '%s'", username);
        snprintf(out_reply, out_sz, "ERR|%s|%s|Khong the tao tai khoan\n",
                 msg->req_id, ERR_INTERNAL);
        return 1;
    }

    LOG_INFO(new_user_id, "AUTH_REGISTER", "Dang ky tai khoan '%s' thanh cong", username);
    snprintf(out_reply, out_sz, "OK|%s|%d|%s|%s\n",
             msg->req_id, new_user_id, username, avatar_id);
    return 1;
}

int auth_handle_login(ClientConn *client, const ProtoMsg *msg, char *out_reply, int out_sz) {
    if (!client || !msg || !out_reply || out_sz <= 0) return 0;
    if (strcmp(msg->cmd, CMD_AUTH_LOGIN) != 0) return 0;

    if (msg->argc < 2) {
        snprintf(out_reply, out_sz, "ERR|%s|%s|Thieu ten dang nhap hoac mat khau\n",
                 msg->req_id, ERR_BAD_ARGS);
        return 1;
    }

    if (client->user_id > 0) {
        snprintf(out_reply, out_sz, "ERR|%s|%s|Ket noi nay da dang nhap roi\n",
                 msg->req_id, ERR_ALREADY_ONLINE);
        return 1;
    }

    const char *username = msg->argv[0];
    const char *password = msg->argv[1];

    DbUser user;
    if (db_user_find_by_username(username, &user) != DB_OK) {
        LOG_WARN(0, "AUTH_LOGIN_FAIL", "Khong tim thay tai khoan '%s'", username);
        snprintf(out_reply, out_sz, "ERR|%s|%s|Ten dang nhap hoac mat khau khong dung.\n",
                 msg->req_id, ERR_AUTH);
        return 1;
    }

    if (!auth_verify_password(username, password, user.password_hash)) {
        LOG_WARN(user.id, "AUTH_LOGIN_FAIL", "Sai mat khau cho tai khoan '%s'", username);
        snprintf(out_reply, out_sz, "ERR|%s|%s|Ten dang nhap hoac mat khau khong dung.\n",
                 msg->req_id, ERR_AUTH);
        return 1;
    }

    /* Kiem tra tai khoan co dang dang nhap o ket noi khac khong */
    if (server_find_client_by_user(user.id) != NULL) {
        LOG_WARN(user.id, "AUTH_DUPLICATE", "Tai khoan '%s' dang online o ket noi khac", username);
        snprintf(out_reply, out_sz, "ERR|%s|%s|Tai khoan dang dang nhap o noi khac\n",
                 msg->req_id, ERR_ALREADY_ONLINE);
        return 1;
    }

    client->user_id = user.id;
    LOG_INFO(user.id, "AUTH_LOGIN", "Tai khoan '%s' dang nhap thanh cong (fd=%d)",
             user.username, client->fd);
    snprintf(out_reply, out_sz, "OK|%s|%d|%s|%s\n",
             msg->req_id, user.id, user.username, user.avatar_id);
    return 1;
}

int auth_handle_logout(ClientConn *client, const ProtoMsg *msg, char *out_reply, int out_sz) {
    if (!client || !msg || !out_reply || out_sz <= 0) return 0;
    if (strcmp(msg->cmd, CMD_AUTH_LOGOUT) != 0) return 0;

    if (client->user_id <= 0) {
        snprintf(out_reply, out_sz, "ERR|%s|%s|Chua dang nhap\n",
                 msg->req_id, ERR_UNAUTHORIZED);
        return 1;
    }

    int old_uid = client->user_id;
    client->user_id = 0;
    LOG_INFO(old_uid, "AUTH_LOGOUT", "Nguoi choi dang xuat (fd=%d)", client->fd);
    snprintf(out_reply, out_sz, "OK|%s|%d\n", msg->req_id, old_uid);
    return 1;
}

void auth_on_disconnect(ClientConn *client) {
    if (!client || client->user_id <= 0) return;
    int uid = client->user_id;
    LOG_INFO(uid, "SESSION_CLEANUP", "Giai phong phien dang nhap do mat ket noi (fd=%d)",
             client->fd);
    client->user_id = 0;
}
