"""Install passive Morb_20 door/switch bit tracing in a disposable co-op checkout."""
import argparse
from pathlib import Path

DECL = b"extern void oso_door_trace(void *,void *,const char *,long,unsigned long,unsigned long,unsigned long);"
CODE = br"""
void oso_door_trace(void *caller,void *target,const char *node,long value,
                    unsigned long mask,unsigned long before,unsigned long after)
{
    static int checked;
    static FILE *out;
    MS_tdxHandleToStandardGame a, b;
    long id, tested;
    if (!caller || !target || strcmp(g_stEngineStructure.szLevelName,"Morb_20") ||
        !(a=oso_std(caller)) || !(b=oso_std(target))) return;
    id=(long)a->otObjectPersonalType+1;
    tested=(long)b->otObjectPersonalType+1;
    if (id!=19 && (!mask || (id!=28 && id!=20 && id!=15 &&
                             tested!=28 && tested!=19 && tested!=20 && tested!=15))) return;
    if (!checked) {
        const char *path=getenv(oso_seat() ? "OSO_SWITCH_EDGE_LOG" : "OSO_SWITCH_BITS_LOG");
        if (path && *path && getenv("R2_REGRESS_OUT") && strlen(path)<4080) {
            char file[4096];
            snprintf(file,sizeof file,"%s.door",path);
            out=fopen(file,"ab");
        }
        checked=1;
    }
    if (!out) return;
    fprintf(out,"DOOR %lu %lu %d %ld %ld %s %ld %lu %lu %lu %u %u\n",
            (unsigned long)GAM_g_ulEngineTrameNumber,oso_snapshot_tick(),oso_seat(),
            id,tested,node,value,mask,before,after,(unsigned)a->ucMiscFlags,(unsigned)b->ucMiscFlags);
    fflush(out);
}
"""
COND = b"            *p_lValue = (long)((ulMask & ulCustomBits) != 0);"
WRITE = b"      fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);"
OBSERVE = b"    if (oso_ai_watch && (unsigned)(id) < sizeof(table)/sizeof((table)[0])) " + bytes([92])
CALLBACK = b"void oso_director_change(void *actor, int reflex, void *intel, void *old)"


def patch(path, data):
    if b"oso_door_trace" in data:
        raise ValueError(f"Already instrumented {path}")
    nl = b"\r\n" if b"\r\n" in data else b"\n"
    if path=="oso_director.h":
        if data.count(CALLBACK)!=1:
            raise ValueError("Unexpected director")
        return data.replace(CALLBACK,CODE.replace(b"\n",nl)+CALLBACK)
    if path=="oso_ai_watch.h":
        if data.count(OBSERVE)!=1:
            raise ValueError("Unexpected watch")
        trace = nl.join((b"    if ((unsigned)(id) < sizeof(table)/sizeof((table)[0])) "+bytes([92]),
                         b"        oso_door_trace(p_SuperObjPerso,p_SuperObjPerso,(table)[id],result,0,0,0); "+bytes([92])))
        return DECL+nl+data.replace(OBSERVE,trace+nl+OBSERVE)
    if path=="AI/Cond.c":
        if data.count(COND)!=1:
            raise ValueError("Unexpected custom bit read")
        call = b'            oso_door_trace(p_SuperObjPerso,hNewSuperObjPerso,"READ",*p_lValue,ulMask,ulCustomBits,ulCustomBits);'
        return DECL+nl+data.replace(COND,COND+nl+call)
    if path!="AI/Procedur.c":
        raise ValueError(path)
    start, end = b"case eProc_ChangeOneCustomBit:", b"case eProc_ChangeManyCustomBits:"
    if data.count(start)!=1 or data.count(end)!=1 or data.index(start)>=data.index(end):
        raise ValueError("Unexpected custom bit cases")
    a,b = data.index(start), data.index(end)
    body = data[a:b]
    marker = b"      unsigned long ulMask = "
    if body.count(marker)!=1 or body.count(WRITE)!=1:
        raise ValueError("Unexpected custom bit write")
    body = body.replace(marker,b"      unsigned long oso_prior_bits = ulCurrentBits;"+nl+marker)
    call = (b'      oso_door_trace(p_SuperObjPerso,hNewSuperObjPerso,"WRITE",0,ulMask,oso_prior_bits,'
            b'fn_ulStandardGameGetCustomBits(hStdGame));')
    return DECL+nl+data[:a]+body.replace(WRITE,WRITE+nl+call)+data[b:]


if __name__=="__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("checkout",type=Path)
    src = cli.parse_args().checkout/"Rayman2.exe/src"
    files = ("oso_director.h","oso_ai_watch.h","AI/Cond.c","AI/Procedur.c")
    edits = {src/f:patch(f,(src/f).read_bytes()) for f in files}
    for path,data in edits.items():
        path.write_bytes(data)
        print("Installed native door trace in",path)
