/* GameEng.c, after the actor, life, world and vehicle adapters. This is
 * a per-tick observation only: the native rider state chooses the pilot.
 * A missing or unreadable vehicle never constitutes a dismount. */
#ifndef OSO_VEHICLE_PUBLISH_H
#define OSO_VEHICLE_PUBLISH_H
extern unsigned oso_vehicle_anim(void *actor);

static int oso_vehicle_publish(FILE *out,unsigned long tick,HIE_tdstSuperObject *so,
                               unsigned phase,unsigned pilot,unsigned long owner,unsigned passengers)
{
    const char *map=g_stEngineStructure.szLevelName;
    const OsoShellProfile *shell=oso_shell_map();
    int mine=oso_mine_map();
    int razor=!strcmp(map,"Rhop_10");
    unsigned ski=oso_ski_map();
    MS_tdxHandleToStandardGame st;
    POS_tdstCompletePosition *m;
    MTH3D_tdstVector *pos;
    short axes[6];
    unsigned roster;
    if (!out || !tick || !oso_director_host() ||
        (!razor && !mine && !ski && !shell)) return 0;
    if (!phase) {
        if (so || pilot || owner || passengers || (razor && !oso_razor_recovery_physical())) return 0;
        return fprintf(out,"VEHICLE %lu 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n",tick)>0;
    }
    if (phase>3 || !so || !(st=oso_std(so))) return 0;
    if (razor) {
        if (phase!=2 || so!=oso_razor_vehicle() || !pilot ||
            pilot!=oso_razor_pilot() || passengers!=oso_razor_passengers() ||
            st->otObjectPersonalType!=23 || st->otObjectFamilyType!=17 ||
            st->otObjectModelType!=22) return 0;
    } else if (mine) {
        if (phase!=2 || so!=oso_mine.ship || st->otObjectPersonalType!=18 ||
            st->otObjectFamilyType!=14 || st->otObjectModelType!=18 ||
            st->ucHitPointsMax!=60 || !pilot || pilot!=oso_mine_snapshot_pilot()) return 0;
    } else if (ski) {
        if (phase!=2 || so!=oso_ski.skier ||
            !oso_ski_fixed(so,ski==10 ? 27 : 36,ski==10 ? 14 : 20,ski==10 ? 18 : 26)) return 0;
    } else if (!oso_shell_behavior(so,shell,0) ||
               (phase!=1 && so!=oso_shell_vehicle())) return 0;
    if (
        (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        !(st->ucMiscFlags&GAM_C_Active) || st->ucHitPoints>st->ucHitPointsMax ||
        !(m=HIE_fn_hGetSuperObjectGlobalMatrix(so)) || !oso_read_basis(m,axes) ||
        !(pos=POS_fn_p_stGetTranslationVector(m)) || !oso_coord(pos->xX) ||
        !oso_coord(pos->xY) || !oso_coord(pos->xZ)) return 0;
    if (pilot) {
        if (phase==1 || pilot>4 || !owner || oso_owner_id(pilot-1)!=owner ||
            (passengers&(1u<<(pilot-1)))) return 0;
        roster=oso_active_roster() & oso_combat_roster() & ~oso_campaign_deaths() & 15u;
        if (!(roster&(1u<<(pilot-1))) || (passengers&~roster)) return 0;
        for (unsigned i=0;i<4;i++) {
            if (i+1!=pilot && !(passengers&(1u<<i))) continue;
            if (!oso_owner_id(i) || !oso_actor_generation(i+1) ||
                !oso_player_actor(i+1) || oso_player_actor(i+1)==so) return 0;
        }
    } else if (owner || passengers || phase==2) return 0;
    if (phase==2 && (so!=g_stEngineStructure.g_hMainActor || (!mine && !ski && !st->ucHitPoints))) return 0;
    return fprintf(out,"VEHICLE %lu %ld %ld %ld %u %u %lu %u %.9g %.9g %.9g"
                    " %d %d %d %d %d %d %u %u %u\n",tick,
                    (long)st->otObjectPersonalType+1,(long)st->otObjectFamilyType,
                    (long)st->otObjectModelType,phase,pilot,owner,passengers,
                    (double)pos->xX,(double)pos->xY,(double)pos->xZ,
                    axes[0],axes[1],axes[2],axes[3],axes[4],axes[5],
                    oso_vehicle_anim(so),(unsigned)st->ucHitPoints,(unsigned)st->ucHitPointsMax)>0;
}

/* Called before STATE, alongside EXTRA. The shell's own World entity
   disappears from ordinary replication when it becomes main. Do not
   publish a release just because its transform was missed for a tick. */
void oso_publish_vehicle(FILE *out,unsigned long tick)
{
    const OsoShellProfile *profile=oso_shell_map();
    unsigned pilot,passengers=0;
    HIE_tdstSuperObject *so=NULL;
    if (!oso_director_host() || !gp_stDynamicWorld) return;
    if (!strcmp(g_stEngineStructure.szLevelName,"Rhop_10")) {
        if (oso_razor_recovery_active()) oso_razor_publish_vehicle(out,tick);
        else oso_vehicle_publish(out,tick,NULL,0,0,0,0);
        return;
    }
    if (oso_mine_map()) {
        if (!oso_mine_active() || oso_mine.phase==OSO_MINE_LANDING) {
            if (!g_stEngineStructure.g_hNextMainActor && oso_mine_hero(g_stEngineStructure.g_hMainActor))
                oso_vehicle_publish(out,tick,NULL,0,0,0,0);
        } else if ((pilot=oso_mine_snapshot_pilot())!=0) {
            passengers=oso_campaign_live(0)&~oso_seat_bit(pilot);
            oso_vehicle_publish(out,tick,oso_mine.ship,2,pilot,oso_owner_id(pilot-1),passengers);
        }
        return;
    }
    if (oso_ski_map()) {
#if defined(RAYMAN2_REGRESS) && defined(OSO_DIRECTOR_H)
        oso_ski_journal_world(tick);
#endif
        if (!oso_ski_active() || oso_ski.phase==OSO_SKI_LANDING) {
            if (oso_ski_fixed(g_stEngineStructure.g_hMainActor,1,0,0))
                oso_vehicle_publish(out,tick,NULL,0,0,0,0);
        } else if ((pilot=oso_ski_snapshot_pilot())!=0) {
            passengers=oso_campaign_live(0)&~oso_seat_bit(pilot);
            oso_vehicle_publish(out,tick,oso_ski.skier,2,pilot,oso_owner_id(pilot-1),passengers);
        }
        return;
    }
    if (!profile) return;
    if (oso_shell_active()) {
        so=oso_ride.shell;
        if (oso_ride.phase==OSO_SHELL_LANDING) {
            oso_vehicle_publish(out,tick,NULL,0,0,0,0);
            return;
        }
        if (oso_ride.phase==OSO_SHELL_BLOCKED) return;
        if (oso_ride.phase==OSO_SHELL_RIDING) {
            if (oso_ride.crash) {
                oso_vehicle_publish(out,tick,so,3,0,0,0);
                return;
            }
            if (!(pilot=oso_shell_snapshot_pilot(1))) return;
            /* Late viewers can ride along, never acquire a boarding lease. */
            passengers=oso_campaign_live(0)&~oso_seat_bit(pilot);
            for (unsigned i=0;i<4;i++)
                if (!oso_owner_id(i) || !oso_actor_generation(i+1)) passengers&=~(1u<<i);
            oso_vehicle_publish(out,tick,so,2,pilot,oso_owner_id(pilot-1),passengers);
            return;
        }
    } else {
        for (HIE_tdstSuperObject *p=gp_stDynamicWorld->hFirstElementDyn;p;p=p->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(p);
            if (!st || st->otObjectPersonalType!=profile->id-1 ||
                (st->ucMiscFlags&GAM_C_Always) || !(st->ucMiscFlags&GAM_C_Active)) continue;
            if (so || !oso_shell_behavior(p,profile,0)) return;
            so=p;
        }
        /* Shells can be dormant many sectors from the opening. Explicit
         * on-foot state keeps guest controls live. Never infer a release
         * from a failed pose lookup, pending swap or an installed mount. */
        if (!so && !g_stEngineStructure.g_hNextMainActor &&
            oso_shell_hero(g_stEngineStructure.g_hMainActor))
            oso_vehicle_publish(out,tick,NULL,0,0,0,0);
    }
    if (so && so!=g_stEngineStructure.g_hMainActor && oso_shell_behavior(so,profile,0))
        oso_vehicle_publish(out,tick,so,1,0,0,0);
}
#endif
