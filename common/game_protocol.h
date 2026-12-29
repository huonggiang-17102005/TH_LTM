#ifndef GAME_PROTOCOL_H
#define GAME_PROTOCOL_H

/* Những con số cả nhóm phải dùng giống nhau */

enum { WOOD = 1, STONE = 2, IRON = 3 };          /* 3 loại tài nguyên ở bãi */

/* 7 vật phẩm. Số phải GIỐNG HỆT mã CastleItem của D (castle_protocol.h).
   Đặt tên ITEM_ (không dùng CASTLE_) để không trùng tên với file của D. */
enum {
    ITEM_FENCE = 1,                              /* +200 DEF  */
    ITEM_WOOD_WALL = 2,                          /* +1000 DEF */
    ITEM_STONE_WALL = 3,                         /* +3000 DEF */
    ITEM_LEGEND_WALL = 4,                        /* +8000 DEF */
    ITEM_BALLISTA = 5,                           /* +1000 ATK */
    ITEM_CATAPULT = 6,                           /* +3000 ATK */
    ITEM_CANNON = 7                              /* +8000 ATK */
};

enum {
    MINE_COUNT = 6,                              /* 6 bãi khai thác */
    CASTLE_COUNT = 3,                            /* 3 lâu đài */
    ITEM_COUNT = ITEM_CANNON,                    /* có 7 vật phẩm */
    TEAM_SIZE_MAX = 3,                           /* mỗi đội tối đa 3 người */
    MIN_TEAMS = 2                                /* cần ít nhất 2 đội mới bắt đầu */
};

enum {
    TICK_SECONDS = 30,                           /* 30 giây phát tài nguyên một lần */
    MATCH_SECONDS = 4 * 60 * 60,                 /* trận dài 4 tiếng */
    ANSWER_COOLDOWN_SECONDS = 60                 /* trả lời sai đợi 1 phút mới được trả lời câu khác */
};

enum { LINE_CAP = 512 };                         /* một dòng lệnh dài tối đa 512 byte */

#endif