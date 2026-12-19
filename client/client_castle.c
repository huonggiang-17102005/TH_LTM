#include "client_castle.h"

#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int send_castle(CastleClient client, const char *command, const char *arguments)
{
    const char *id = client.request_id;
    if (!client.send_line || !id || !*id || strlen(id) > 63 || strpbrk(id, "|\r\n"))
        return -1;
    char line[128];
    int length = snprintf(line, sizeof line, "%s|%s|%s\n", command, id, arguments);
    if (length < 0 || (size_t)length >= sizeof line) return -1;
    return client.send_line(client.context, line);
}

int client_castle_info(CastleClient client, int castle_id)
{
    char args[48];
    snprintf(args, sizeof args, "%d", castle_id);
    return send_castle(client, CASTLE_INFO, args);
}

int client_castle_equip(CastleClient client, int castle_id, CastleItem wall)
{
    char args[48];
    snprintf(args, sizeof args, "%d|%d", castle_id, (int)wall);
    return send_castle(client, CASTLE_EQUIP, args);
}

int client_castle_attack(CastleClient client, int castle_id, CastleItem weapon,
                         CastleItem wall, uint32_t revision)
{
    char args[48];
    snprintf(args, sizeof args, "%d|%d|%d|%" PRIu32,
             castle_id, (int)weapon, (int)wall, revision);
    return send_castle(client, CASTLE_ATTACK, args);
}

int client_castle_question(CastleClient client, int castle_id)
{
    char args[48];
    snprintf(args, sizeof args, "%d", castle_id);
    return send_castle(client, CASTLE_QUESTION, args);
}

int client_castle_capture(CastleClient client, int castle_id, uint32_t revision, unsigned option)
{
    char args[48];
    snprintf(args, sizeof args, "%d|%" PRIu32 "|%u",
             castle_id, revision, option);
    return send_castle(client, CASTLE_CAPTURE, args);
}

int client_castle_attack_event(const char *line, CastleAttackEvent *event)
{
    int64_t id, attacker;
    int weapon, wall, destroyed, consumed = 0;
    if (strlen(line) >= 60 ||
        sscanf(line, "PUSH_" CASTLE_ATTACKED "|0|%10" SCNd64 "|%10" SCNd64 "|%1d|%1d|%1d%n",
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
