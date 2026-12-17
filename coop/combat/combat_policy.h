#ifndef OSO_COMBAT_POLICY_H
#define OSO_COMBAT_POLICY_H

/* Pure C, one tracker per native enemy life. No client data enters here. */
typedef struct {
    unsigned long life;
    unsigned hp;
} OsoCombatVictim;

typedef struct {
    unsigned long life;
    unsigned before, after, damage, defeated, owner;
} OsoCombatEvent;

enum { OSO_CAUSE_UNKNOWN, OSO_CAUSE_DIRECT, OSO_CAUSE_GENERATOR };

/* Use DIRECT only for an engine-confirmed damaging hero, GENERATOR for a
 * confirmed projectile's native generator. No assignment from aim or range. */
static unsigned oso_combat_owner(unsigned evidence, unsigned seat)
{
    if (evidence != OSO_CAUSE_DIRECT && evidence != OSO_CAUSE_GENERATOR) return 0;
    return seat >= 1 && seat <= 4 ? seat : 0;
}

/* Evidence is only valid for a change observed immediately around a verified
 * damage operation. Pass UNKNOWN for ordinary frame samples. */
static int oso_combat_observe(OsoCombatVictim *v, unsigned hp, unsigned evidence,
                              unsigned seat, OsoCombatEvent *e)
{
    unsigned prior;
    if (!v || !e || hp > 255u) return 0;
    prior = v->hp;
    v->hp = hp;
    if (!prior) {
        if (hp) ++v->life;
        return 0;
    }
    if (hp >= prior) return 0;
    e->life = v->life;
    e->before = prior;
    e->after = hp;
    e->damage = prior - hp;
    e->defeated = hp == 0;
    e->owner = oso_combat_owner(evidence, seat);
    return 1;
}
#endif
