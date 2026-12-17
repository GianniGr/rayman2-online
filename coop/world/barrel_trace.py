"""Install passive barrel traces, optionally trial one actor, on a disposable checkout."""
import argparse
from pathlib import Path

from world.barrel_route import ROUTE_TARGETS

TRIALS = ("Cask_10",)

DECL = b"extern void oso_barrel_observe(void *,void *,void *,const char *);"
HELPER = b"""
void oso_barrel_observe(void *caller,void *a,void *b,const char *node)
{
    extern long oso_ai_watch;
    extern void oso_ai_observe(void *,unsigned,const char *,int);
    unsigned seat;
    if (!oso_ai_watch || !caller || !a || !b || oso_seat()) return;
    /* A seat is only attributed when the calling actor and that hero are
       the two exact native operands. Never pick a hero from a distance. */
    seat = caller==a ? oso_interaction_seat(b) : caller==b ? oso_interaction_seat(a) : 0;
    oso_ai_observe(caller,0,node,(int)seat);
}

static int oso_barrel_rule(AI_tdstIntelligence *ai);

/* Read both heroes immediately after the barrel script. DSG 59 stores
   the superobject (fn_ucSetDsgVarPerso). Log only the comparison. */
static void oso_barrel_heroes(HIE_tdstSuperObject *so,const char *record)
{
    extern void oso_ai_observe(void *,unsigned,const char *,int);
    unsigned seat;
    tdstEngineObject *barrel;
    if (strcmp(record,"Cask_30:23:tonneau_boum:BNT_TonneauFuse") &&
        strcmp(record,"Cask_10:42:tonneau_boum:BNT_TonneauFuse") &&
        strcmp(record,"Bast_22:21:tonneau_boum:BNT_TonneauFuse") &&
        strcmp(record,"Cask_10:41:tonneau_boum:BNT_TonneauFuse")) return;
    barrel = HIE_fn_hGetSuperObjectObject(so);
    if (barrel && barrel->h_Brain && barrel->h_Brain->p_stMind) {
        AI_tdstMind *mind = barrel->h_Brain->p_stMind;
        oso_ai_observe(so,0,"BARREL_AI",oso_barrel_rule(mind->p_stIntelligence));
        oso_ai_observe(so,0,"BARREL_REFLEX",oso_barrel_rule(mind->p_stReflex));
    }
    for (seat=1;seat<=2;++seat) {
        HIE_tdstSuperObject *hero = oso_player_actor(seat);
        tdstEngineObject *obj;
        HIE_tdstSuperObject *ref=NULL;
        AI_tdstMind *mind;
        AI_tdstDsgMem *mem;
        AI_tdstDsgVar *model;
        AI_tdstDsgVarInfo *v;
        OsoCreditVars vars;
        if (!hero || !(obj=HIE_fn_hGetSuperObjectObject(hero)) || !obj->h_Brain ||
            !(mind=obj->h_Brain->p_stMind) || !(mem=mind->p_stDsgMem) ||
            !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
            !model->p_stDsgVarInfo || model->ucNbDsgVar<=80 || model->ulSize>65536) continue;
        oso_ai_observe(so,seat,"HERO_AI",oso_barrel_rule(mind->p_stIntelligence));
        oso_ai_observe(so,seat,"HERO_REFLEX",oso_barrel_rule(mind->p_stReflex));
        oso_credit_vars(hero,&vars);
        if (vars.width[16]) oso_ai_observe(so,seat,"HERO_16",(int)vars.values[16]);
        if (vars.width[37]) oso_ai_observe(so,seat,"HERO_37",(int)vars.values[37]);
        if (vars.width[80]) oso_ai_observe(so,seat,"HERO_80",(int)vars.values[80]);
        v = &model->p_stDsgVarInfo[59];
        if (v->eDsgVarTypeId==eDsgVarType_Perso && model->ulSize>=sizeof ref &&
            v->ulOffsetInDsgMem<=model->ulSize-sizeof ref) {
            memcpy(&ref,mem->p_cDsgMemBuffer+v->ulOffsetInDsgMem,sizeof ref);
            oso_ai_observe(so,seat,"HERO_59_MATCH",ref==so);
        }
    }
}
"""
COPY = b"    oso_modules[seat-1] = (OsoModuleHold){GAM_g_ulEngineTrameNumber,id,oso_actor_generation(seat)};"
POST = b"    if (!oso_interaction_record(so,check) || strcmp(record,check)) return;"
DISTANCE = b'        if (scoped) oso_ai_observe(p_SuperObjPerso,0,"PORTAL_RANGE_SEAT",seat);'
COLLISION = b"""                                       hCharacter2, ucModuleOrCharacter2, ucChannelNumber2));
            else
                *p_lValue = (long)FALSE;"""
RULE = b"""                                   == (void *)M_GetSetParam_lValue(&stParam));
            else
                *p_lValue = (long)FALSE;"""


def instrument(name, data):
    nl = b"\r\n" if b"\r\n" in data else b"\n"
    if b"oso_barrel_observe" in data:
        raise ValueError(f"Already instrumented {name}")

    def insert(source, before, extra):
        anchor = before.replace(b"\n",nl)
        if source.count(anchor) != 1:
            raise ValueError(f"Unexpected barrel trace anchor in {name}")
        return source.replace(anchor,anchor + nl + extra.replace(b"\n",nl))

    if name == "oso_pickups.h":
        anchor = b"void oso_module_copy(void *child, void *owner)"
        if data.count(anchor)!=1 or data.index(anchor) >= data.index(COPY):
            raise ValueError("Missing or unexpected module hook")
        data = data.replace(anchor,HELPER.replace(b"\n",nl)+nl+anchor)
        data = insert(data,POST,b'    oso_barrel_heroes(so,record);')
        return insert(data,COPY,b'    oso_barrel_observe(child,child,owner,"BARREL_COPY");')
    if name == "AI/Function.c":
        return DECL+nl+insert(data,DISTANCE,
            b'        if (!scoped) oso_barrel_observe(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,"BARREL_RANGE");')
    if name == "AI/Cond.c":
        data = insert(data,COLLISION,
            b'            if (eCondId == eCond_CollidePersoZDENoWithPersoZDENo)\n'
            b'                oso_barrel_observe(p_SuperObjPerso,hCharacter1,hCharacter2,*p_lValue ? "BARREL_TOUCH" : "BARREL_MISS");')
        return DECL+nl+insert(data,RULE,
            b'            if (eCondId == eCond_IsInComport)\n'
            b'                oso_barrel_observe(p_SuperObjPerso,p_SuperObjPerso,hTempPerso,*p_lValue ? "BARREL_READY" : "BARREL_WAIT");')
    raise ValueError(name)


def trial(data, level):
    """Opt in to one more entry barrel. Share all production phase checks."""
    if level not in TRIALS or data.count(b"void oso_barrel_observe(") != 1:
        raise ValueError("A trial needs the diagnostic hooks and one surveyed actor")
    record = (level+":"+ROUTE_TARGETS[level]).encode("ascii")
    personal = str(int(ROUTE_TARGETS[level].split(":")[0])-1).encode("ascii")
    edits = (
        (b"return personal==20 || personal==22;",
         b"return personal==20 || personal==22 || personal=="+personal+b";"),
        (b"if (!oso_fixed_barrel(record,oso_barrel_returned)) return 0;",
         b'if (!oso_fixed_barrel(record,oso_barrel_returned) && strcmp(record,"'+record+b'")) return 0;'),
    )
    for anchor, replacement in edits:
        if data.count(anchor)!=1:
            raise ValueError("Unexpected barrel trial anchor")
        data = data.replace(anchor,replacement)
    return data


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("checkout", type=Path)
    cli.add_argument("--check", action="store_true", help="Check all anchors without writing files")
    cli.add_argument("--trial", choices=TRIALS,
                     help="Also enable the single entry barrel for this diagnostic build")
    args = cli.parse_args()
    root = args.checkout/"Rayman2.exe"/"src"
    edits = {root/name:instrument(name,(root/name).read_bytes())
             for name in ("oso_pickups.h","AI/Function.c","AI/Cond.c")}
    if args.trial:
        edits[root/"oso_pickups.h"] = trial(edits[root/"oso_pickups.h"],args.trial)
        print("Trial binding",args.trial,ROUTE_TARGETS[args.trial])
    for path, data in edits.items():
        if not args.check:
            path.write_bytes(data)
        print("Checked" if args.check else "Instrumented",path)
