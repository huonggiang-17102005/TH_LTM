#ifndef CASTLE_H
#define CASTLE_H

#include <stdint.h>
#include "../common/castle_protocol.h"

enum { CASTLE_WALL_TYPES = 4, CASTLE_OPTION_COUNT = 4 };
enum { CASTLE_LINE_CAP = 512 };

typedef struct {
    char prompt[CASTLE_LINE_CAP];
    char options[CASTLE_OPTION_COUNT][CASTLE_LINE_CAP];
    unsigned answer;
    unsigned next_id;
} CastleQuestion;

typedef struct {
    int owner_team; /* 0 for an unclaimed castle */
    unsigned walls[CASTLE_WALL_TYPES];
    unsigned question;
    uint32_t revision;
} CastleState;

typedef struct {
    int team_id;  /* derived from the authenticated session by the dispatcher */
    int match_id;
} CastleActor;

typedef struct {
    void *context;
    /* Begin serializes access to castle + inventory and validates active match membership.
       Return 1 on success, 0 on denied access, -1 on storage failure. */
    int (*begin)(void *, CastleActor);
    /* Load/take: 1 for success, 0 for missing castle/item, -1 for storage failure.
       Save: 1 for success. All three operate inside the transaction. */
    int (*load)(void *, int match_id, int castle_id, CastleState *);
    int (*save)(void *, int match_id, int castle_id, const CastleState *);
    int (*take_item)(void *, int match_id, int team_id, CastleItem);
    /* End commits or rolls back and always releases the lock. Return 1 on success. */
    int (*end)(void *, int commit);
    /* Optional: enqueue a team-targeted push after a successful commit. */
    void (*push)(void *, int team_id, const char *line);
    /* 1 = found, 0 = unavailable, -1 = invalid data or storage error. */
    int (*question)(void *, unsigned current_id, CastleQuestion *);
} CastleStore;

/* Input is a single framed line with its delimiter stripped.
   Unknown commands return 0; handled commands write a newline-terminated reply. */
int castle_handle(const CastleStore *store, CastleActor actor, const char *line,
                  char reply[CASTLE_LINE_CAP]);

#endif
