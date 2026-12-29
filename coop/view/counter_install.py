"""Last-stage source transform, identical for both PC trees; no filesystem writes."""
import hashlib

AGO = "4a796538a7098ecf7bc229ea2c5d3eedc6850ef6d3faf765c44b0d0b43a13225"
PROJECTION = b"""
/* Use a stack copy for each geometry or drawing call. The original slot,
 * text pointer, fade, visibility and script-owned string stay untouched. */
static AGO_JFFTXT *oso_counter_view(AGO_JFFTXT *p,AGO_JFFTXT *copy,unsigned char text[8])
{
    extern int oso_stage_hud(const char *,int,unsigned char *);
    int slot,x;
    if (p==&AGO_g_JFFTXT[15]) slot=15;
    else if (p==&AGO_g_JFFTXT[16]) slot=16;
    else return p;
    if (g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || GAM_g_bEngineFrozen ||
        !p->ucTransparency || !p->pString || p->vPos.xZ!=MTH_M_xLongToReal(18) ||
        p->vPos.xY!=MTH_M_xLongToReal((slot==15 ? 70 : 180)) ||
        (p->vPos.xX!=MTH_M_xLongToReal(690) &&
         (slot!=15 || p->vPos.xX!=MTH_M_xLongToReal(650)))) return p;
    x=oso_stage_hud(g_stEngineStructure.szLevelName,slot,text);
    if (!x) return p;
    *copy=*p;
    copy->pString=text;
    copy->vPos.xX=MTH_M_xLongToReal(x);
    return copy;
}

"""


def instrument(raw):
    if hashlib.sha256(raw).hexdigest() != AGO:
        raise ValueError("Unreviewed or already patched AGO.c")
    mark = b"void __cdecl JFFTXT_vGetStringExtents(AGO_JFFTXT *p, MTH3D_tdstVector *x1, MTH3D_tdstVector *x2)\n{"
    if raw.count(mark) != 1:
        raise ValueError("Missing AGO text extent routine")
    raw = raw.replace(mark, PROJECTION + mark)
    for anchor in (b"    pt = (unsigned char *)p->pString;", b"    g_GLI_bForceAAAColor = 1;\n\n    pt = p->pString;"):
        if raw.count(anchor) != 1:
            raise ValueError("Missing AGO text read")
        raw = raw.replace(anchor, b"""    AGO_JFFTXT counter;
    unsigned char counter_text[8];
    p = oso_counter_view(p,&counter,counter_text);
""" + anchor)
    return raw
