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
extern void oso_plum_recovery_batch(int applied,uint64_t session,uint64_t tick,const uint64_t lease[4]);
extern int oso_plum_fresh_slot(unsigned seat,HIE_tdstSuperObject *actor,tdstEngineObject *object);
extern uint64_t oso_plum_main_session(HIE_tdstSuperObject *actor,uint64_t lease,uint64_t *tick);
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

/* P1 is a retained template, never a removed clone. Read its committed
 * identity without extending guest presence or granting player status. */
uint64_t oso_plum_main_session(HIE_tdstSuperObject *actor,uint64_t lease,uint64_t *tick)
{
    unsigned j;
    if (!actor || !tick || !lease || !oso_presence_seen || !oso_native.seen ||
        oso_native.local!=1 || oso_native.hero!=actor || actor!=g_stEngineStructure.g_hMainActor ||
        oso_native.slot[0].actor!=actor || oso_native.localLease!=lease ||
        oso_native.slot[0].lease!=lease || oso_native.reserved[0] || !oso_owner_id(0)) return 0;
    for (j=1;j<4;++j)
        if (oso_native.slot[j].actor==actor || oso_native.slot[j].lease==lease ||
            oso_native.reserved[j]==lease || oso_owner_id(j)==oso_owner_id(0)) return 0;
    *tick=oso_native.tick;
    return oso_native.session;
}

/* Check even disconnected slots for collisions before touching the hero. */
static AI_tdstMind *oso_plum_slot_mind(unsigned seat,HIE_tdstSuperObject *actor,
                                      tdstEngineObject *object,int allocated)
{
    unsigned j=seat-1,n;
    OsoClone *c;
    if (seat<2 || seat>4 || !actor || !object || actor==oso_native.hero ||
        oso_player_actor(seat)!=actor || !oso_owner_id(j) || !oso_native.slot[j].lease ||
        !!(oso_fresh_clones()&(1u<<j))!=allocated) return NULL;
    for (n=0;n<4;++n)
        if (n!=j && (oso_owner_id(n)==oso_owner_id(j) ||
            oso_native.slot[n].lease==oso_native.slot[j].lease ||
            (allocated && oso_native.reserved[n]==oso_native.slot[j].lease) ||
            oso_native.slot[n].actor==actor)) return NULL;
    c=oso_clones+j;
    if (HIE_fn_hGetSuperObjectObject(actor)!=object || object->h_Brain!=&c->brain ||
        c->brain.p_stMind!=&c->mind || c->mind.p_stDsgMem!=&c->dsg ||
        c->dsg.p_cDsgMemBuffer!=c->vars.data) return NULL;
    return &c->mind;
}

AI_tdstMind *oso_plum_private_mind(unsigned seat,HIE_tdstSuperObject *actor,tdstEngineObject *object)
{
    return oso_plum_slot_mind(seat,actor,object,0);
}

/* Identity only. Never expose a fresh mind to pickup or control callers. */
int oso_plum_fresh_slot(unsigned seat,HIE_tdstSuperObject *actor,tdstEngineObject *object)
{
    return oso_plum_slot_mind(seat,actor,object,1)!=NULL;
}
#endif
#endif
#endif
