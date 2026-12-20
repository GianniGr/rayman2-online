"""Splice after Vulca. Return exact edits for either role, never edit the input."""
from pathlib import Path


def overlay(src):
    header = src / "oso_glob20_movie.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    edits = {header: Path(__file__).with_name(header.name).read_bytes()}

    def splice(unit, marker, extra, before=False):
        path = src / "AI" / (unit + ".c")
        raw = edits.setdefault(path, path.read_bytes())
        nl = b"\r\n" if b"\r\n" in raw else b"\n"
        marker, extra = (v.encode("ascii").replace(b"\n", nl) for v in (marker, extra))
        if raw.count(marker) != 1 or extra in raw:
            raise ValueError(f"{path}: missing or duplicate {marker!r}")
        edits[path] = raw.replace(marker, extra+nl+marker if before else marker+nl+extra)

    splice("Function", "oso_vulca_range(p_SuperObjPerso,hNewSuperObjPerso,p_stValue->uParam.p_stEngObjValue,p_stTree,xReal); }",
           """            { extern float oso_g20_range(void *,void *,void *,void *,float);
              xReal=oso_g20_range(p_SuperObjPerso,hNewSuperObjPerso,
                  p_stValue->uParam.p_stEngObjValue,p_stTree,xReal); }""")
    splice("Cond", "/* 0x0048A330 */", """int oso_g20_supported(void *so)
{
    DNM_tdstReport *r=fn_pstGetDNMReport(so);
    return r && (DNM_M_ulReportGetSurfaceState(r)&C_WOT_ulGround)==C_WOT_ulGround;
}
""", before=True)
    # Check before the default early return for a missing P1 report.
    splice("Cond", """    p_stDynamReport = fn_pstGetDNMReport(hNewSuperObjPerso);
    if (p_stDynamReport == NULL) { *p_lValue = (long)FALSE; return p_stTree; }

    ulSurfState = DNM_M_ulReportGetSurfaceState(p_stDynamReport);
    switch (eCondId)""", """    if (eCondId==eCond_CollideWithGround) {
        extern int oso_g20_ground(void *,void *,void *,long *);
        extern int oso_mine_board_ground(void *,void *,void *,long *);
        if (oso_g20_ground(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,p_lValue)) return p_stTree;
        if (oso_mine_board_ground(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,p_lValue)) return p_stTree;
    }""", before=True)
    splice("Cond", "        *p_lValue = MTH_M_bLess(xParam1, xParam2);",
           """        if (xParam2==5.f && lIsFloat==E_vt_Float && M_GetSetParam_Type(&stParam2)==E_vt_Float) {
            extern long oso_g20_compare(void *,void *,void *,long);
            *p_lValue=oso_g20_compare(p_SuperObjPerso,oso_water_args,p_stTree,*p_lValue);
        }""")
    for unit, name, args, call in (
            ("Procedur", "active", "void *", "p_stActivateObject"),
            ("Procedur", "signal", "void *,unsigned", "oso_object,ucValue"),
            ("Intell", "event", "long", "M_GetSetParam_lValue(p_stValue)")):
        params = "p_SuperObjPerso,p_stTree," + call
        splice(unit, f"oso_vulca_{name}({params}); }}",
               f"            {{ extern void oso_g20_{name}(void *,void *,{args}); oso_g20_{name}({params}); }}")
    splice("Cond", "pressed=oso_vulca_button(p_SuperObjPerso,hHandle,p_stTree,pressed); }",
           """        { extern long oso_g20_button(void *,void *,void *,long);
          pressed=oso_g20_button(p_SuperObjPerso,hHandle,p_stTree,pressed); }""")
    return edits
