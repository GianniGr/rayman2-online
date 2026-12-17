"""Install passive Bast_22 sector comparisons on a disposable diagnostic tree."""
import argparse
from pathlib import Path


DECL = b"static void oso_native_step(HIE_tdstSuperObject *hCharacter);"
STEP = b"        fn_vUpdateDynamicHierarchy();"
FINAL = b"            oso_world(pos->xX, pos->xY, pos->xZ);"
HELPER = br"""
#ifdef RAYMAN2_REGRESS
/* Only serialize one-based sector ordinals, not engine pointers. */
static int oso_sector_number(HIE_tdstSuperObject *sector)
{
    HIE_tdstSuperObject *so;
    int number=0;
    if (!sector || !SECT_hFatherSector) return 0;
    for (so=SECT_hFatherSector->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        ++number;
        if (so==sector) return number;
    }
    return -1;
}

static HIE_tdstSuperObject *oso_sector_of(HIE_tdstSuperObject *actor)
{
    tdstEngineObject *obj;
    if (!actor || !(obj=HIE_fn_hGetSuperObjectObject(actor)) || !obj->h_SectInfo) return NULL;
    return fn_h_SectInfoGetCurrentSector(obj->h_SectInfo);
}

static int oso_sector_near(HIE_tdstSuperObject *from,HIE_tdstSuperObject *to)
{
    SECT_tdxHandleOfElementLstActivityInteraction link;
    int i;
    if (!from || !to) return 0;
    if (from==to) return 1;
    SECT_M_ForEachActivityNodeInActivityInteractionList(from,link,i) {
        if (SECT_GetSectorInActivityList(link)==to) return 2;
    }
    return 0;
}

static void oso_sector_trace(int phase)
{
    unsigned long t=GAM_g_ulEngineTrameNumber;
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld}, *so;
    HIE_tdstSuperObject *s[5], *where;
    const char *path;
    char name[1024];
    FILE *f;
    int i,n;
    if (oso_seat() || t<180 || ((t<1010 || t>1080) && t%15) ||
        strcmp(g_stEngineStructure.szLevelName,"Bast_22") || !SECT_hFatherSector ||
        !(path=getenv("OSO_INTERACTION_LOG")) || !*path) return;
    n=snprintf(name,sizeof name,"%s.sectors",path);
    if (n<=0 || n>=(int)sizeof name || !(f=fopen(name,"ab"))) return;
    s[0]=g_hSOCurrentMainSector;
    fprintf(f,"AREAS %lu %d %d",t,phase,oso_sector_number(s[0]));
    for (i=1;i<=4;++i) {
        DNM_tdstDynamics *dyn;
        MTH3D_tdstVector point;
        int flags=0;
        so=oso_player_actor(i);
        s[i]=oso_sector_of(so);
        where=NULL;
        if (so && so->hGlobalMatrix) {
            point=*POS_fn_p_stGetTranslationVector(so->hGlobalMatrix);
            point.xZ+=0.2f;
            where=SECT_fn_hResearchInWhatSectorIAm(SECT_hFatherSector,&point);
            dyn=oso_life_dyn(so);
            if (dyn && DNM_M_bDynamicsIsOnGround(dyn)) flags|=1;
            if (dyn && DNM_M_bDynamicsIsHanging(dyn)) flags|=2;
        }
        fprintf(f," %d,%d,%d",oso_sector_number(s[i]),oso_sector_number(where),flags);
    }
    for (i=0;i<2;++i) if (roots[i]) {
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            long id;
            if (!st) continue;
            id=(long)st->otObjectPersonalType+1;
            if (id!=20 && id!=21 && id!=48 && id!=60) continue;
            where=oso_sector_of(so);
            fprintf(f," %ld,%d,%d,%u,%d,%d",id,i,oso_sector_number(where),
                    (unsigned)st->ucMiscFlags,oso_sector_near(s[0],where),oso_sector_near(s[2],where));
        }
    }
    fputc('\n',f);
    fclose(f);
}
#else
#define oso_sector_trace(phase) ((void)0)
#endif
"""


def instrument(data):
    nl = b"\r\n" if b"\r\n" in data else b"\n"
    if b"oso_sector_trace" in data or any(data.count(a)!=1 for a in (DECL,STEP,FINAL)):
        raise ValueError("Unexpected or repeated Bast_22 sector trace anchors")
    data = data.replace(DECL,HELPER.replace(b"\n",nl)+nl+DECL)
    data = data.replace(STEP,b"        oso_sector_trace(0);"+nl+STEP+nl+b"        oso_sector_trace(1);")
    return data.replace(FINAL,b"            oso_sector_trace(2);"+nl+FINAL)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("checkout", type=Path)
    cli.add_argument("--check", action="store_true", help="Check all anchors in memory")
    args = cli.parse_args()
    path = args.checkout/"Rayman2.exe/src/GAM/GameEng.c"
    output = instrument(path.read_bytes())
    if not args.check:
        path.write_bytes(output)
    print("Checked" if args.check else "Instrumented",path)
