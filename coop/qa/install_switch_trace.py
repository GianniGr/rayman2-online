"""Install a read-only switch diagnostic in a disposable co-op host.

Run python -B qa/install_switch_trace.py patched before the host build.
Then python -B qa/switch_live.py --feedback enables switch-bits.log.
Refresh the host checkout to remove this optional instrumentation.
"""
import argparse
from pathlib import Path


CODE = br"""#ifdef RAYMAN2_REGRESS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The engine has evaluated the bit argument and returned the condition.
   The target may differ from the switch running the script. */
static void oso_switch_trace(HIE_tdstSuperObject *caller, HIE_tdstSuperObject *target,
                             long bit, unsigned long mask, unsigned long flags, long result)
{
    static int checked;
    static FILE *out;
    MS_tdxHandleToStandardGame source, tested;
    if (!checked) {
        const char *path = getenv("OSO_SWITCH_BITS_LOG");
        if (path && *path) out = fopen(path,"ab");
        checked = 1;
    }
    if (!out || strcmp(g_stEngineStructure.szLevelName,"Morb_20") ||
        !caller || !HIE_fn_hGetSuperObjectObject(caller) ||
        !target || !HIE_fn_hGetSuperObjectObject(target)) return;
    source = M_GetMSHandle(caller,StandardGame);
    if (!source || source->otObjectPersonalType != 27 ||
        source->otObjectFamilyType != 20 || source->otObjectModelType != 22) return;
    tested = M_GetMSHandle(target,StandardGame);
    if (!tested) return;
    fprintf(out,"SWBIT Morb_20 %lu 28 %ld %ld %ld %ld %lu %lu %ld\n",
            (unsigned long)GAM_g_ulEngineTrameNumber, (long)tested->otObjectPersonalType+1,
            (long)tested->otObjectFamilyType, (long)tested->otObjectModelType,
            bit,mask,flags,result);
    fflush(out);
}
#endif
"""
ANCHOR = b"/* 0x0048B0C0 */"
RESULT = b"            *p_lValue = (long)((ulMask & ulCustomBits) != 0);"
CALL = br"""
#ifdef RAYMAN2_REGRESS
            oso_switch_trace(p_SuperObjPerso,hNewSuperObjPerso,
                (long)M_GetSetParam_lValue(&stParam),ulMask,ulCustomBits,*p_lValue);
#endif"""


def instrument(data):
    if b"oso_switch_trace" in data:
        raise ValueError("Already instrumented")
    case = b"case eCond_IsCustomBitSet:"
    end = b"case eCond_IsCurrentStateCustomBitSet:"
    sites = (ANCHOR, case, RESULT, end)
    if any(data.count(a) != 1 for a in sites) or list(map(data.index,sites)) != sorted(map(data.index,sites)):
        raise ValueError("Unexpected native custom-bit condition layout")
    nl = b"\r\n" if b"\r\n" in data else b"\n"
    return data.replace(ANCHOR, CODE.replace(b"\n",nl)+ANCHOR).replace(RESULT, RESULT+CALL.replace(b"\n",nl))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path, help="Disposable co-op host checkout")
    args = parser.parse_args()
    src = args.checkout/"Rayman2.exe/src"
    if not (src/"oso_director.h").is_file():
        parser.error("Expected a disposable co-op host checkout")
    path = src/"AI/Cond.c"
    path.write_bytes(instrument(path.read_bytes()))
    print("Switch trace installed in",path)
