"""Use python -B -m unittest world.test_native_hooks from the patch kit."""
import unittest

if __package__:
    from .install import hook_interactions, hook_pool, hook_switch_visibility
else:
    from install import hook_interactions, hook_pool, hook_switch_visibility


SOURCE = b"""
POS_fn_vCopyMatrix(hGLobalMovedMatrix, HIE_fn_hGetSuperObjectGlobalMatrix(hChannelSuperObject));
fn_vSetHitPointsToMaxValue(M_GetSetParam_p_stEngineObjValue(&stParam));
fn_vSetHitPoints(p_stObject,ucValue);
fn_vAddHitPoints(p_stObject,ucValue);
MEC_fn_vForcePlatformLink(pstDynamic, hNewSuperObjPerso, hPlatform);
case eProc_FreePlatformLink:
HIE_fn_vChangeFather(hNewSuperObjPerso, HIE_M_hGetSuperObjectFather(hNewSuperObjPerso), fn_bStandardGameIsAPlatform(hNewSuperObjPerso));
hPlatform = (HIE_tdstSuperObject *) M_GetSetParam_p_stSupObjValue( &stValue );
case eProc_HierFreeFather:
"""


class NativeHooks(unittest.TestCase):
    def test_sector_instrumentation_preserves_hierarchy_and_world_calls(self):
        from world.sector_trace import DECL, STEP, FINAL, instrument
        for nl in (b"\n",b"\r\n"):
            source = nl.join((DECL,STEP,FINAL))
            result = instrument(source)
            self.assertIn(b"oso_sector_trace(0);"+nl+STEP+nl+b"        oso_sector_trace(1);",result)
            self.assertIn(b"oso_sector_trace(2);"+nl+FINAL,result)
            self.assertEqual(result.count(STEP),1)
            self.assertNotIn(b"\n",result.replace(nl,b""))
            for bad in (source+source,source.replace(DECL,b""),result):
                with self.assertRaises(ValueError):
                    instrument(bad)

    def test_sector_report_keeps_distinct_phases_and_relations(self):
        from pathlib import Path
        import tempfile
        from world.sector_report import parse, changes, describe
        begin = "AREAS 1053 0 2 2,2,1 5,5,2 0,0,0 0,0,0 21,1,6,6,0,2"
        line = begin.replace("1053 0","1053 1").replace("21,1,6,6","21,0,6,14")
        self.assertIn("P2=5/5/hang",describe(parse(begin)))
        self.assertIn("id21=inactive/6/0x6/outside/neighbor",describe(parse(begin)))
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"sector.fixture"
            path.write_text("\n".join((begin,line,line.replace("1053 1","1053 2"))))
            self.assertEqual(list(changes(path,1,1053)),[parse(begin),parse(line)])
            path.write_text(begin+"\n"+begin)
            with self.assertRaises(ValueError):
                list(changes(path,1,1053))
        for bad in (begin+" 21,1,6,6,0,2",begin[:-2],begin.replace("5,5,2","5,5,4")):
            with self.assertRaises(ValueError):
                parse(bad)

    def test_sector_union_needs_native_and_wire_activation_and_a_stable_party(self):
        from pathlib import Path
        import tempfile
        from world.sector_report import verify_union
        with tempfile.TemporaryDirectory() as work:
            logs = Path(work)
            trace = logs/"a.interaction.log.sectors"
            levels = logs/"a.interaction.log"
            world = logs/"a.world.log"
            records = []
            frames = []
            for t in range(900,946):
                w = t+100
                p2 = 8 if t<915 else 9 if t<930 else 2
                if t%15==0:
                    flags = "1,2,10,0,0" if t<915 else "0,2,14,0,2" if t<930 else "0,2,14,0,1"
                    records.append(f"AREAS {t} 2 6 6,6,1 {p2},{p2},1 6,6,1 6,6,1 "
                                   f"60,0,6,14,1,0 20,{flags} 21,{flags}\n")
                actors = ("0 0" if t<915 else "2 0 20,Cage,SUN_Tono_Genera,14,0,0,185,-63,-45 "
                          "21,tonneau_boum,BNT_TonneauFuse,14,0,0,185,-70,-47")
                frames.append(f"LIFE {w} 0 0\nOWNERS {w} 1 2 3 4\nKEYS {w} 0 1 0 0\n"
                              f"STATE {w} 92 -85 -16 1 {184 if t>=930 else 155} -70 -47\n"
                              f"EXTRA {w} 12 92 -85 -16 12 30 92 -85 -16 12 30\n"
                              f"WORLD {w} 12 12 {actors}\n")
            trace.write_text("".join(records))
            levels.write_text("".join(f"LEVEL {t+100} {t} Bast_22\n" for t in range(900,946)))
            world.write_text("".join(frames))
            self.assertEqual(verify_union(logs),dict(inactive=900,adjacent=915,local=930,end=945,
                                                     nearest=1.,under_three=16))
            for path, before, after in (
                (trace,"21,0,2,14,0,2","21,1,2,10,0,2"),
                (trace,"6,6,1 9,9,1","6,6,0 9,9,1"),
                (trace,"2,2,1 6,6,1","2,9,1 6,6,1"),
                (world,"OWNERS 1020 1 2","OWNERS 1020 1 7"),
                (world,"LIFE 1031 0","LIFE 1031 4"),
                (world,"STATE 1025 92 -85 -16","STATE 1025 92 -85 -22"),
                (world,"SUN_Tono_Genera","SUN_Other"),
                (world,"WORLD 1017 12 12 2 0","WORLD 1017 12 12 2 1"),
                (world,"STATE 1035 92 -85 -16 1 184","STATE 1035 92 -85 -16 1 171"),
                (levels,"LEVEL 1025 925 Bast_22","LEVEL 1026 925 Bast_22")):
                original = path.read_text()
                self.assertIn(before,original)
                path.write_text(original.replace(before,after,1))
                with self.subTest(before=before), self.assertRaises(ValueError):
                    verify_union(logs)
                path.write_text(original)

    def test_barrel_trial_is_exact_and_opt_in(self):
        from pathlib import Path
        from world.barrel_trace import instrument, trial
        source = Path(__file__).with_name("oso_pickups.h").read_bytes().replace(b"\r\n",b"\n")
        for nl in (b"\n", b"\r\n"):
            passive = instrument("oso_pickups.h",source.replace(b"\n",nl))
            edited = trial(passive,"Cask_10")
            self.assertNotIn(b"\n",edited.replace(nl,b""))
            phase = edited.split(b"static int oso_barrel_phase(",1)[1].split(b"void oso_barrel_touch(",1)[0]
            self.assertIn(b'!oso_fixed_barrel(record,oso_barrel_returned) && strcmp(record,"Cask_10:42:tonneau_boum:BNT_TonneauFuse")',phase)
            self.assertNotIn(b"Bast_22:21",phase)
            self.assertIn(b"reflex==5) oso_barrel_contact=(OsoBarrelContact){0}",phase)
            self.assertIn(b"return oso_barrel_pose(rule,reflex);",phase)
            self.assertIn(b"oso_barrel_held(&oso_modules[seat-1],id",edited)
            self.assertIn(b"return personal==20 || personal==22 || personal==41;",edited)
            self.assertNotIn(b"personal==41",passive)
            for bad in (source,edited,passive+passive,passive.replace(b"personal==22;",b"personal==23;")):
                with self.assertRaises(ValueError):
                    trial(bad,"Cask_10")
            for invalid in ("Bast_22","Cask_30","Water_10","Cask_10:41",""):
                with self.assertRaises(ValueError):
                    trial(passive,invalid)

    def test_barrel_touch_after_unmodified_native_collision(self):
        from world.barrel_trace import instrument, COLLISION, COPY, POST, RULE, DISTANCE
        from world.install import hook_barrel_touch
        for nl in (b"\n", b"\r\n"):
            for name, anchors in (("AI/Cond.c", (COLLISION,RULE)), ("AI/Function.c",(DISTANCE,)),
                                  ("oso_pickups.h",(b"void oso_module_copy(void *child, void *owner)",COPY,POST))):
                source = nl.join(a.replace(b"\n",nl) for a in anchors) + nl
                if name=="AI/Cond.c":
                    source = hook_barrel_touch(source)
                    self.assertEqual(source,hook_barrel_touch(source))
                    self.assertLess(source.index(COLLISION.replace(b"\n",nl)),source.index(b"if (*p_lValue &&"))
                    with self.assertRaises(SystemExit):
                        hook_barrel_touch(source.replace(b"if (*p_lValue",b"if (1"))
                out = instrument(name,source)
                for a in anchors:
                    self.assertEqual(out.count(a.replace(b"\n",nl)),1)
                self.assertNotIn(b"\n",out.replace(nl,b""))
                if name=="oso_pickups.h":
                    self.assertLess(out.index(COPY),out.index(b'"BARREL_COPY"'))
                for bad in (out, source+source, b""):
                    with self.assertRaises(ValueError):
                        instrument(name,bad)

    def test_complete_reinstall_and_combat_anchors(self):
        for nl in (b"\n", b"\r\n"):
            result = hook_interactions(SOURCE.replace(b"\n", nl))
            self.assertEqual(result, hook_interactions(result))
            self.assertEqual(result.count(b"if (!oso_interaction_link("), 5)
            self.assertEqual(result.count(b"oso_module_copy("), 2)
            self.assertLess(result.index(b"POS_fn_vCopyMatrix("),
                            result.index(b"oso_module_copy(hNewSuperObjPerso,p_SuperObjPerso);"))
            self.assertEqual(result.count(b"oso_lum_recipient(p_SuperObjPerso,"), 3)
            self.assertEqual(result.count(b"fn_vAddHitPoints(p_stObject,ucValue);"), 1)
            self.assertEqual(result.count(b"fn_vSetHitPoints(p_stObject,ucValue);"), 1)
            self.assertNotIn(b"\n", result.replace(nl, b""))

    def test_reject_incomplete_or_duplicated_input(self):
        for source in (SOURCE + SOURCE, SOURCE.replace(b"HierFreeFather", b"Missing"),
                       hook_interactions(SOURCE).replace(b"oso_lum_recipient(", b"other(", 1)):
            with self.assertRaises(SystemExit):
                hook_interactions(source)

    def test_switch_hook_preserves_one_native_test(self):
        for nl in (b"\n", b"\r\n"):
            result = b"            *p_lValue = (long)((ulMask & ulCustomBits) != 0);"
            source = nl.join((b"case eCond_IsCustomBitSet:", result,
                              b"case eCond_IsCurrentStateCustomBitSet:"))
            out = hook_switch_visibility(source)
            self.assertEqual(out, hook_switch_visibility(out))
            self.assertEqual(out.count(result), 1)
            self.assertIn(result + nl + b"            if (oso_switch_visible(p_SuperObjPerso,hNewSuperObjPerso,ulMask))", out)
            self.assertEqual(out.count(b"oso_cage_visible"), 2)
            self.assertIn(b"if (*p_lValue && oso_cage_visible(p_SuperObjPerso,hNewSuperObjPerso,ulMask))", out)
            legacy = nl.join(line for line in out.split(nl) if b"oso_cage_visible" not in line)
            self.assertEqual(hook_switch_visibility(legacy), out)
            with self.assertRaises(SystemExit):
                hook_switch_visibility(out.replace(b"*p_lValue && oso_cage_visible", b"oso_cage_visible"))
            self.assertNotIn(b"\n", out.replace(nl, b""))
            for bad in (source + result, source.replace(result, b""), out.replace(b"ulMask))", b"0))")):
                with self.assertRaises(SystemExit):
                    hook_switch_visibility(bad)

    def test_pool_success_retirement_and_reset_hooks(self):
        for nl in (b"\n", b"\r\n"):
            source = nl.join((b'#include "../oso_actors.h"', b"return NULL;",
                              b"return h_stSuperObject;", b"oso_actor_freed(h_SuperObject);",
                              b"oso_actor_teardown();"))
            result = hook_pool(source)
            self.assertEqual(hook_pool(result), result)
            self.assertIn(b"if (!oso_source) oso_pool_created(i);", result)
            self.assertLess(result.index(b"return NULL;"), result.index(b"oso_pool_created(i)"))
            self.assertLess(result.index(b"oso_pool_retired(ulRank)"), result.index(b"oso_actor_freed("))
            self.assertNotIn(b"\n", result.replace(nl, b""))
            with self.assertRaises(SystemExit):
                hook_pool(source + source)
            with self.assertRaises(SystemExit):
                hook_pool(result.replace(b"oso_pool_retired(ulRank)", b"missing()"))
