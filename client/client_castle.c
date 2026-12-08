#include "client_castle.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

int client_castle_info(CastleClient client, int castle_id)
{
    char line[96];
    snprintf(line, sizeof line, CASTLE_INFO "|%d\n", castle_id);
    return client.send_line(client.context, line);
}

int client_castle_equip(CastleClient client, int castle_id, CastleItem wall)
{
    char line[96];
    snprintf(line, sizeof line, CASTLE_EQUIP "|%d|%d\n", castle_id, (int)wall);
    return client.send_line(client.context, line);
}

int client_castle_attack(CastleClient client, int castle_id, CastleItem weapon,
                         CastleItem wall, uint32_t revision)
{
    char line[96];
    snprintf(line, sizeof line, CASTLE_ATTACK "|%d|%d|%d|%" PRIu32 "\n",
             castle_id, (int)weapon, (int)wall, revision);
    return client.send_line(client.context, line);
}

int client_castle_question(CastleClient client, int castle_id)
{
    char line[96];
    snprintf(line, sizeof line, CASTLE_QUESTION "|%d\n", castle_id);
    return client.send_line(client.context, line);
}

int client_castle_capture(CastleClient client, int castle_id, uint32_t revision, unsigned option)
{
    char line[96];
    snprintf(line, sizeof line, CASTLE_CAPTURE "|%d|%" PRIu32 "|%u\n",
             castle_id, revision, option);
    return client.send_line(client.context, line);
}

int client_castle_attack_event(const char *line, CastleAttackEvent *event)
{
    int64_t id, attacker;
    int weapon, wall, destroyed, consumed = 0;
    if (strlen(line) >= 60 ||
        sscanf(line, CASTLE_ATTACKED "|%10" SCNd64 "|%10" SCNd64 "|%1d|%1d|%1d%n",
               &id, &attacker, &weapon, &wall, &destroyed, &consumed) != 5 ||
        !consumed || line[consumed] || id <= 0 || id > INT_MAX ||
        attacker <= 0 || attacker > INT_MAX ||
        weapon < CASTLE_BALLISTA || weapon > CASTLE_CANNON ||
        wall < CASTLE_FENCE || wall > CASTLE_LEGEND_WALL ||
        (destroyed != 0 && destroyed != 1)) return 0;
    *event = (CastleAttackEvent){
        (int)id, (int)attacker, (CastleItem)weapon, (CastleItem)wall, destroyed
    };
    return 1;
}
