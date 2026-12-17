#ifndef GAME_PROTOCOL_H
#define GAME_PROTOCOL_H

/* Những con số cả nhóm phải dùng giống nhau */

enum { WOOD = 1, STONE = 2, IRON = 3 };          /* 3 loại tài nguyên ở bãi */

enum {
    MINE_COUNT = 6,                              /* 6 bãi khai thác */
    CASTLE_COUNT = 3,                            /* 3 lâu đài */
    ITEM_COUNT = 7,                              /* 7 vật phẩm, mã 1..7 giống D */
    TEAM_SIZE_MAX = 3,                           /* mỗi đội tối đa 3 người */
    MIN_TEAMS = 2                                /* cần ít nhất 2 đội mới bắt đầu */
};

enum {
    TICK_SECONDS = 30,                           /* 30 giây phát tài nguyên một lần */
    MATCH_SECONDS = 4 * 60 * 60                  /* trận dài 4 tiếng */
};

enum { LINE_CAP = 512 };                         /* một dòng lệnh dài tối đa 512 byte */

#endif