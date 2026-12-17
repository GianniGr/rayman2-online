#ifndef OSO_JOIN_NOTICE_H
#define OSO_JOIN_NOTICE_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* One entry per socket slot. A roster replay, NAME edit or map load
 * must never be treated as another join. Times are unsigned Win32 ms. */
typedef struct {
    unsigned previous, waiting, showing;
    uint32_t when[4];
    char text[4][24];
} OsoJoinNotices;

static void oso_join_roster(OsoJoinNotices *q, int local, unsigned mask, uint32_t now)
{
    unsigned changed;
    int i;
    if (local < 1 || local > 4 || mask > 15 || !(mask & (1u << (local-1)))) return;
    changed = q->previous ? mask & ~q->previous : 1u << (local-1);
    q->previous = mask;
    q->waiting = (q->waiting & mask) | changed;
    q->showing &= mask & ~changed;
    for (i=0; i<4; ++i) {
        if (changed & (1u << i)) q->when[i] = now;
        if (!(mask & (1u << i)) || (changed & (1u << i))) q->text[i][0] = 0;
    }
}

static const char *oso_join_line(OsoJoinNotices *q, int local, int slot,
                                 const char *name, uint32_t now)
{
    int i = slot - 1;
    unsigned bit;
    if (slot < 1 || slot > 4 || local < 1 || local > 4) return NULL;
    bit = 1u << i;
    if (q->waiting & bit) {
        /* The first roster can arrive before the player's saved NAME.
         * Count display time only once a gameplay HUD is available. */
        if (local != slot && (uint32_t)(now - q->when[i]) < 600u) return NULL;
        q->waiting &= ~bit;
        q->showing |= bit;
        q->when[i] = now;
        if (local == slot) strcpy(q->text[i], "You joined");
        else if (name && *name) snprintf(q->text[i], sizeof(q->text[i]), "%.15s joined", name);
        else snprintf(q->text[i], sizeof(q->text[i]), "Player %d joined", slot);
    }
    if ((uint32_t)(now - q->when[i]) >= 3500u) q->showing &= ~bit;
    return (q->showing & bit) ? q->text[i] : NULL;
}
#endif
