from pathlib import Path
import sys
import shutil

def install(root):
    kit = Path(__file__).resolve().parent
    src = Path(root) / "Rayman2.exe/src"
    edits = {
        "GAM/Collisio.c": [
            ('    if (! M_ObjectIsActive ((struct tdstEngineObject_ *) HIE_fn_hGetSuperObjectObject (hStaticCharacter)))',
             '    extern int oso_skip_character_collision(void *, void *);\n'
             '    if (oso_skip_character_collision(hCharacter, hStaticCharacter)) return;\n'
             '    if (! M_ObjectIsActive ((struct tdstEngineObject_ *) HIE_fn_hGetSuperObjectObject (hStaticCharacter)))')],
        "GAM/GameEng.c": [
            ('#include "../oso_actors.h"', '#include "../oso_actors.h"\n#include "../oso_life.h"'),
            # Keep each player and their attached actors on the normal hero
            # path, even when the party splits across the level.
            ('if (hSuperObj == hMainChar)', 'if (hSuperObj == hMainChar || oso_life_slot(hSuperObj))'),
            ('if (hChild == hMainChar)', 'if (hChild == hMainChar || oso_life_slot(hChild))'),
            ('if (hSuperObj == GAM_g_hMainCharacterSO)',
             'if (hSuperObj == GAM_g_hMainCharacterSO || oso_life_slot(hSuperObj))'),
            *[(f'\n{" " * indent}MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(hStdGame))))',
               f'\n{" " * indent}MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(hStdGame))) ||\n'
               f'{" " * indent}oso_near_player({actor}, fn_ucStandardGameGetTooFarLimit(hStdGame)))')
              for indent,actor in ((40,"hSuperObj"),(44,"hChild"))],
            ('    int borrowed = oso_actor_enter(hCharacter);',
             '    extern int oso_guest_return_wait(void *);\n    int borrowed;\n    if (oso_life_stopped(hCharacter)) return;\n    if (oso_guest_return_wait(hCharacter)) return;\n    borrowed = oso_actor_enter(hCharacter);'),
            ('        oso_actor_tick(hMainChar);',
             '        oso_actor_tick(hMainChar);\n        oso_life_sync_roster();'),
            ('            if (!GAM_g_bEngineFrozen\n                || (fn_ulStandardGameGetCustomBits(hStdGame)',
             '            if ((!GAM_g_bEngineFrozen && !oso_party_paused())\n                || (fn_ulStandardGameGetCustomBits(hStdGame)'),
            ('        fn_vUpdateDynamicHierarchy();', '        hMainChar = GAM_g_hMainCharacterSO;\n        /* While the server is paused, only the local menu needs a step.\n           Never advance players, platform motion, life or checkpoints. */\n        if (oso_party_paused() && oso_local_menu_open() && !oso_reconnecting() &&\n            !oso_life_wiped() && hMainChar && gp_stDynamicWorld) {\n            HIE_fn_vInitMatrixStack();\n            fn_vTreatDynamicHierarchy(gp_stDynamicWorld, hMainChar,\n                POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hMainChar)));\n        }\n        if (!oso_life_wiped() && !oso_party_paused() && !oso_reconnecting()) {\n        fn_vUpdateDynamicHierarchy();'),
            ('        oso_view_apply();', '        oso_life_tick();\n        }\n        oso_view_apply();')],
        "AI/Procedur.c": [
            ('    case eProc_PlayerIsDead:\n        fn_vSnifThePlayerIsDead();',
             '    case eProc_PlayerIsDead:\n'
             '        { extern void oso_life_script_death(void *,void *);\n'
             '          oso_life_script_death(p_SuperObjPerso,p_stTree); }'),
            ('\t\tfn_vSnifThePlayerIsDeadWithResurrectionAt(', '\t\tif (oso_life_mark(p_SuperObjPerso)) return p_stTree;\n\t\tfn_vSnifThePlayerIsDeadWithResurrectionAt(')],
        "GAM/Objinit.c": [
            ('void __cdecl fn_vSnifThePlayerIsDead(void)\n{','void __cdecl fn_vSnifThePlayerIsDead(void)\n{\n    if (oso_life_mark(NULL)) return;')]
    }
    out = {}
    for name, changes in edits.items():
        path = src / name
        raw = path.read_bytes()
        data = raw.replace(b'\r\n', b'\n')
        for anchor, replacement in changes:
            if data.count(anchor.encode()) != 1 or replacement.encode() in data:
                raise ValueError(f"{name}: expected fresh anchor {anchor!r}")
            data = data.replace(anchor.encode(), replacement.encode())
        if name in ("AI/Procedur.c", "GAM/Objinit.c"):
            data = b'extern int oso_life_mark(void *actor);\nextern void oso_life_notify(void *actor);\n' + data
        out[path] = data.replace(b'\n',b'\r\n') if b'\r\n' in raw else data
    shutil.copyfile(kit / 'oso_life.h', src / 'oso_life.h')
    shutil.copyfile(kit / 'oso_death_health.h', src / 'oso_death_health.h')
    shutil.copyfile(kit.parent / 'abilities/oso_grapple_progress.h', src / 'oso_grapple_progress.h')
    shutil.copyfile(kit.parent / 'world/oso_respawn.h', src / 'oso_respawn.h')
    for path, data in out.items():
        path.write_bytes(data)

if __name__ == '__main__':
    install(sys.argv[1])
