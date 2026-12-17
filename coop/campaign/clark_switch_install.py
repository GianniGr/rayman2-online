"""Install Morb_20 engine hooks after the guide and quest splices."""
from pathlib import Path


def patch(src):
    edits = {}

    def after(name, anchor, text):
        path = src / name
        data = path.read_bytes()
        if b"oso_cs_" in data or b"oso_clark_switch.h" in data:
            raise ValueError(f"{name}: already spliced")
        if data.count(anchor) != 1:
            raise ValueError(f"{name}: missing or ambiguous {anchor!r}")
        pos = data.index(anchor) + len(anchor)
        nl = b"\r\n" if data[pos:pos+2] == b"\r\n" else b"\n"
        block = b"\n#ifdef RAYMAN2_REGRESS\n" + text + b"\n#endif"
        edits[path] = data.replace(anchor, anchor + block.replace(b"\n", nl))

    after("GAM/GameEng.c", b'#include "../oso_eco_exit.h"', b'#include "../oso_clark_switch.h"')
    after("AI/Intell.c", b'            int oso_routed = 0;', b"""            extern int oso_cs_skip(HIE_tdstSuperObject *,AI_tdstIntelligence *,unsigned);
            if (oso_cs_skip(p_SuperObjPerso,p_stIntelligence,g_ucNRule)) continue;""")
    after("AI/Cond.c", b'            if (*p_lValue && oso_guest_switch_stale(p_SuperObjPerso,hNewSuperObjPerso,ulMask)) *p_lValue = 0;',
          b"""            { extern int oso_cs_signal(void *,void *,unsigned long,int);
              *p_lValue=oso_cs_signal(p_SuperObjPerso,hNewSuperObjPerso,ulMask,(int)*p_lValue); }""")
    after("AI/Operator.c", b'                hSuperObjPerso=oso_jano_position(p_SuperObjPerso,hSuperObjPerso);',
          b"""                { extern void *oso_cs_face(void *,void *,AI_tdstNodeInterpret *);
                  hSuperObjPerso=oso_cs_face(p_SuperObjPerso,hSuperObjPerso,p_stTree); }""")
    header = src / "oso_clark_switch.h"
    if header.exists():
        raise ValueError("Existing Clark switch header")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    return edits


def install(root):
    for path, data in patch(root / "Rayman2.exe/src").items():
        path.write_bytes(data)
