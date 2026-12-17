"""Install after life and campaign. Only operate on a disposable checkout."""
from pathlib import Path
import sys


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    header = src / "oso_checkpoint.h"
    if header.exists():
        raise ValueError("Checkpoint hooks already installed")
    edits = {}
    def sub(file, old, new):
        path = src / file
        raw = edits.get(path, path.read_bytes().replace(b"\r\n", b"\n"))
        if raw.count(old.encode()) != 1:
            raise ValueError(f"{path}: expected {old}")
        edits[path] = raw.replace(old.encode(), new.encode())
    line = '#include "../oso_life.h"'
    sub("GAM/GameEng.c", line, line + '\n#include "../oso_checkpoint.h"')
    line = "        fn_vTreatDynamicHierarchyOfPlatForms(gp_stDynamicWorld);"
    sub("GAM/GameEng.c", line, """        oso_cp_first_update();
#ifdef OSO_HEALTH_RUNTIME
        oso_cp_health_step();
#endif
""" + line)
    sub("GAM/GameEng.c", "        oso_life_tick();", "        oso_life_tick();\n        oso_cp_tick();")
    line = "            oso_world(pos->xX, pos->xY, pos->xZ);"
    sub("GAM/GameEng.c", line, "            if (!oso_cp_world_pending()) " + line.strip())
    sub("oso.h", "        ++tick;", "        ++tick;\n        { extern void oso_cp_clock(unsigned long); oso_cp_clock(tick); }")
    line = "extern int oso_life_mark(void *actor);"
    sub("AI/Procedur.c", line, line + "\nextern void oso_cp_placement(void *actor, void *target);")
    line = "case eProc_PlayerIsDeadWithPlacement:"
    sub("AI/Procedur.c", line, line + """
        { extern int oso_life_mine_loss(void *,void *,int,void *,void *,int);
          if (oso_life_mine_loss(p_SuperObjPerso,p_stTree,1,
                  stParam1.eType==E_vt_Perso ? M_GetSetParam_p_stEngineObjValue(&stParam1) : NULL,
                  stParam2.eType==E_vt_Perso ? M_GetSetParam_p_stEngineObjValue(&stParam2) : NULL,
                  stParam1.eType==E_vt_Perso && stParam2.eType==E_vt_Perso))
              return p_stTree; }
        oso_cp_placement(p_SuperObjPerso,
            M_GetSetParam_p_stEngineObjValue(&stParam1) ? M_GetSetParam_p_stSupObjValue(&stParam1) : NULL);""")
    # Keep test-only death injection reproducible after a later checkpoint.
    sub("oso_life.h", '    if (getenv("R2_REGRESS_OUT") && (oso_sim == 120 || oso_sim == 300)) {',
        """    {
    const char *test_at = getenv("OSO_TEST_WIPE_AT");
    unsigned long last_test = test_at ? strtoul(test_at,NULL,10) : 300ul;
    if (last_test < 181 || last_test > 216000) last_test = 300;
    if (getenv("R2_REGRESS_OUT") && (oso_sim == last_test - 180 || oso_sim == last_test)) {""")
    sub("oso_life.h", "(oso_sim == 120 || (wipe", "(oso_sim == last_test - 180 || (wipe")
    sub("oso_life.h", "(oso_sim == 300);", "(oso_sim == last_test);")
    sub("oso_life.h", "#endif\n    {\n        int pause =", "    }\n#endif\n    {\n        int pause =")
    for name in (header.name, "oso_landing.h", "oso_placement.h"):
        (src / name).write_bytes(Path(__file__).with_name(name).read_bytes())
    for path, data in edits.items():
        path.write_bytes(data.replace(b"\n", b"\r\n") if b"\r\n" in path.read_bytes() else data)


if __name__ == "__main__":
    install(sys.argv[1])
