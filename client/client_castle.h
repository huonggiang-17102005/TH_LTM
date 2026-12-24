#ifndef CLIENT_CASTLE_H
#define CLIENT_CASTLE_H

#include <stdint.h>
#include "../common/castle_protocol.h"

typedef struct {
    void *context;
    /* Calls the shared Client Core line sender, which handles partial TCP writes. */
    int (*send_line)(void *, const char *);
    const char *request_id;
} CastleClient;

typedef struct {
    int castle_id;
    int attacker_team;
    CastleItem weapon;
    CastleItem wall;
    int destroyed;
} CastleAttackEvent;

int client_castle_info(CastleClient client, int castle_id);
int client_castle_equip(CastleClient client, int castle_id, CastleItem wall);
int client_castle_attack(CastleClient client, int castle_id, CastleItem weapon,
                         CastleItem wall, uint32_t revision);
int client_castle_question(CastleClient client, int castle_id);
int client_castle_capture(CastleClient client, int castle_id, uint32_t revision, unsigned option);
/* Pass each complete inbound line, with its newline stripped, to the push decoder. */
int client_castle_attack_event(const char *line, CastleAttackEvent *event);

#endif
