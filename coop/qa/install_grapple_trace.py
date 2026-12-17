"""Instrument only a disposable host checkout, before compiling it.

From OpenSpace-Parallel run python -B qa/install_grapple_trace.py patched
then build that host and use python -B qa/grapple_live.py --watch 73.
Refresh the disposable checkout to remove the instrumentation.

Only RAYMAN2_REGRESS with OSO_GRAPPLE_LOG set records these observations.
No operation writes to the original result table or collision flags.
"""
import argparse
from pathlib import Path
import re


CODE = r"""
#ifdef RAYMAN2_REGRESS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Learn_40 or Bast_22 Alw_Projectile_ material query. The query line
   gives the one-based zone number and geometric activation. A candidate
   is logged only when a sector iteration really reaches anchor 73. */
static FILE *oso_grapple_trace(HIE_tdstSuperObject *so)
{
    static int checked;
    static FILE *out;
    MS_tdxHandleToStandardGame st;
    if (!checked) {
        const char *path=getenv("OSO_GRAPPLE_LOG");
        if (path && *path) out=fopen(path,"ab");
        checked=1;
    }
    if (!out || (strcmp(g_stEngineStructure.szLevelName,"Learn_40") &&
                 strcmp(g_stEngineStructure.szLevelName,"Bast_22")) ||
        !so || !HIE_fn_hGetSuperObjectObject(so)) return NULL;
    st=M_GetMSHandle(so,StandardGame);
    if (!st || st->otObjectPersonalType<65536 ||
        st->otObjectFamilyType!=5 || st->otObjectModelType!=5 ||
        !(fn_ulStandardGameGetCustomBits(st) & GAM_C_CustBitProjectile)) return NULL;
    return out;
}

static void oso_grapple_query(HIE_tdstSuperObject *so, unsigned index,
                              unsigned mask, int active, long count)
{
    FILE *out=oso_grapple_trace(so);
    MS_tdxHandleToStandardGame s;
    if (!out) return;
    s=M_GetMSHandle(so,StandardGame);
    fprintf(out,"QUERY %lu %ld %u %u %d %ld\n",(unsigned long)GAM_g_ulEngineTrameNumber,
            (long)s->otObjectPersonalType+1,index,mask,active,count);
    fflush(out);
}

static void oso_grapple_candidate(HIE_tdstSuperObject *so,HIE_tdstSuperObject *target,
        ACP_tdxHandleOfObject geo,POS_tdstCompletePosition *matrix,
        GMT_tdxMask mask,int neighbor)
{
    FILE *out=oso_grapple_trace(so);
    MS_tdxHandleToStandardGame s,t;
    MS_tdxHandleToCollSet set;
    tdstZoneSetList *zones;
    int active,noProjectile=-1,n=-1,masked=-1,any=-1;
    unsigned matched=0,bit;
    if (!out || strcmp(g_stEngineStructure.szLevelName,"Learn_40") ||
        !target || !HIE_fn_hGetSuperObjectObject(target)) return;
    t=M_GetMSHandle(target,StandardGame);
    if (!t || t->otObjectPersonalType!=72 || t->otObjectFamilyType!=9 ||
        t->otObjectModelType!=31) return;
    s=M_GetMSHandle(so,StandardGame);
    active=!!M_ObjectIsActive((struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(target));
    set=M_GetMSHandle(target,CollSet);
    if (set) {
        noProjectile=!!fn_bCollSetGetCharacterNoCollisionZdeWithProjectile(set);
        zones=(tdstZoneSetList *)fn_p_stGetCurrentZoneSetOfType2(C_ucTypeZde,target);
        n=zones ? (int)LST2_M_StaticGetNumberOfElements(&zones->hZdxIndexList) : 0;
        if (active && M_GetMSHandle(target,3dData) && geo && matrix) {
            masked=!!fn_bIsThisZdeInClashWithCharacterZdeOfTypes(geo,matrix,target,mask);
            any=mask ? !!fn_bIsThisZdeInClashWithCharacterZdeOfTypes(geo,matrix,target,0) : masked;
            if (any && !masked) {
                for (bit=1;bit<=0x8000;bit<<=1)
                    if (fn_bIsThisZdeInClashWithCharacterZdeOfTypes(geo,matrix,target,(GMT_tdxMask)bit))
                        matched|=bit;
                fprintf(out,"MATERIAL %lu %ld 73 %u %u\n",
                    (unsigned long)GAM_g_ulEngineTrameNumber,(long)s->otObjectPersonalType+1,
                    (unsigned)mask,matched);
            }
        }
    }
    fprintf(out,"CANDIDATE %lu %ld 73 %u %d %d %d %d %d %d\n",
            (unsigned long)GAM_g_ulEngineTrameNumber,(long)s->otObjectPersonalType+1,
            (unsigned)mask,neighbor,active,noProjectile,n,masked,any);
    fflush(out);
}
#endif
"""


def instrument(data):
    if b"oso_grapple_trace" in data:
        raise ValueError("Already instrumented")
    prefix = b"/* 0x0040CCA0 */"
    suffix = b"/* 0x0040CF00 */"
    if data.count(prefix)!=1 or data.count(suffix)!=1:
        raise ValueError("Unrecognized native collision source")
    head,rest=data.split(prefix)
    body,tail=rest.split(suffix)
    newline=b"\r\n" if b"\r\n" in body else b"\n"
    body=body.replace(newline,b"\n")
    query=b"lMaxNumberOfObjects,&lCurrentNumberOfObjects);\n   }\n   *_p_uwNumber ="
    if body.count(query)!=1:
        raise ValueError("Unknown character contact query")
    body=body.replace(query,b"""lMaxNumberOfObjects,&lCurrentNumberOfObjects);
#ifdef RAYMAN2_REGRESS
      oso_grapple_query(_hSuperObj,_ucChannelNumber,_wMaterialMask,!!hGeoObj,lCurrentNumberOfObjects);
#endif
   }
   *_p_uwNumber =""")
    site=rb"hCharInList = SECT_GetCharacterInList\(hCharacterList\);"
    if len(re.findall(site,body))!=2:
        raise ValueError("Expected both native sector searches")
    neighbor=iter((b"0",b"1"))
    def log(match):
        return match.group()+b"""
#ifdef RAYMAN2_REGRESS
            oso_grapple_candidate(_hSuperObj,hCharInList,_hGeoObj,_hMatrix,_wMaterialMask,"""+next(neighbor)+b""");
#endif"""
    body=re.sub(site,log,body)
    return head+CODE.encode("ascii").replace(b"\n",newline)+prefix+body.replace(b"\n",newline)+suffix+tail


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout",type=Path,help="Disposable host source checkout")
    args=parser.parse_args()
    source=args.checkout/"Rayman2.exe/src/GAM/ZdxStuff.c"
    if not (args.checkout/"Rayman2.exe/src/oso_director.h").is_file():
        parser.error("Expected a disposable co-op host checkout")
    source.write_bytes(instrument(source.read_bytes()))
    print("Grapple trace installed in",source)

