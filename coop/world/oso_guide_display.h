#ifndef OSO_GUIDE_DISPLAY_H
#define OSO_GUIDE_DISPLAY_H
#include <stdint.h>
#include <stdio.h>

/* Adapter contract, NOT a binary wire layout. Position is in the paired
 * WORLD. Only the exact SCENE token supplies the speaker and page. */
typedef struct {
    uint32_t tick,token,actor,pose;
    short axes[6];
} OsoGuideDisplay;

/* Local metadata latched when accepting this snapshot. Never deserialize
 * epoch, seat or lease from an actor row or fill these in at draw time. */
typedef struct {
    OsoGuideDisplay sample;
    unsigned long visit,epoch;
    int seat;
    uint64_t lease;
} OsoGuideReceipt;

/* Transport supplies both functions. Put copies before returning. Get is
 * read-only and returns 1 only for one immutable, fully paired sample. */
extern void oso_guide_display_put(FILE *,const OsoGuideDisplay *);
extern int oso_guide_display_get(OsoGuideReceipt *);
#endif
