#ifndef OSO_PLUM_PRESENCE_H
#define OSO_PLUM_PRESENCE_H

/* Always.c owns the seats. GameEng.c owns the key bindings and life state.
 * The presence notification is synchronous, before ANY slot is changed. */
#ifdef RAYMAN2_REGRESS
#include <stdint.h>

typedef struct {
    uint64_t session,lease,reserved;
    HIE_tdstSuperObject *actor;
} OsoPlumPresence;

extern void oso_plum_recovery_presence(unsigned ready,const unsigned long ids[4]);
extern int oso_plum_presence_read(unsigned seat,OsoPlumPresence *out);
extern AI_tdstMind *oso_plum_private_mind(unsigned seat,HIE_tdstSuperObject *actor,
                                         tdstEngineObject *object);

/* Include after the private declarations and owner/roster getters in
 * oso_actors.h. No clone layout or pointers to seat storage cross TUs. */
#ifdef OSO_ACTORS_IMPLEMENTATION
int oso_plum_presence_read(unsigned seat,OsoPlumPresence *out)
{
    unsigned j=seat-1;
    if (!out || seat<2 || seat>4 || !oso_presence_seen || !oso_native.session ||
        oso_native.local!=1 || !oso_native.hero ||
        oso_native.hero!=g_stEngineStructure.g_hMainActor) return 0;
    *out=(OsoPlumPresence){oso_native.session,oso_native.slot[j].lease,
        oso_native.reserved[j],oso_native.slot[j].actor};
    return 1;
}

/* Only used at capture, while the old actor is still in the live slot.
 * Check even disconnected slots for collisions before touching the hero. */
AI_tdstMind *oso_plum_private_mind(unsigned seat,HIE_tdstSuperObject *actor,tdstEngineObject *object)
{
    unsigned j=seat-1,n;
    OsoClone *c;
    if (seat<2 || seat>4 || !actor || !object || actor==oso_native.hero ||
        oso_player_actor(seat)!=actor || !oso_owner_id(j) || !oso_native.slot[j].lease ||
        (oso_fresh_clones()&(1u<<j))) return NULL;
    for (n=0;n<4;++n)
        if (n!=j && (oso_owner_id(n)==oso_owner_id(j) ||
            oso_native.slot[n].lease==oso_native.slot[j].lease ||
            oso_native.slot[n].actor==actor)) return NULL;
    c=oso_clones+j;
    if (HIE_fn_hGetSuperObjectObject(actor)!=object || object->h_Brain!=&c->brain ||
        c->brain.p_stMind!=&c->mind || c->mind.p_stDsgMem!=&c->dsg ||
        c->dsg.p_cDsgMemBuffer!=c->vars.data) return NULL;
    return &c->mind;
}
#endif
#endif
#endif
