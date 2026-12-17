"""Validate every installer anchor against narrow interpreter fixtures."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

if __package__:
    from .install import collider_delivery, grapple_reaction, launch_references, pool, guardian_contact, clark_contact
    from .install import pool_calls, projectile_direction, collider_operand, projectile_bits, collider_reports, collider_consumption, hp_functions, procedures, targeting
else:
    from install import collider_delivery, grapple_reaction, launch_references, pool, guardian_contact, clark_contact
    from install import pool_calls, projectile_direction, collider_operand, projectile_bits, collider_reports, collider_consumption, hp_functions, procedures, targeting


EXPRESSIONS = b"""#include "GAM/HitPts.h"
fn_vAddHitPoints(p_stObject, (unsigned char)M_ReturnParam_lValue(p_stValue));
lValue = (long)fn_ucGetHitPoints(p_stObject);
lValue = (long)fn_ucSubHitPoints(p_stObject, (unsigned char)M_ReturnParam_lValue(p_stValue));
fn_vAddHitPointsMax(p_stObject, (unsigned char)M_ReturnParam_lValue(p_stValue));
lValue = (long)fn_ucGetHitPointsMax(p_stObject);
lValue = (long)fn_ucSubHitPointsMax(p_stObject, (unsigned char)M_ReturnParam_lValue(p_stValue));
"""

PROCEDURES = b"""fn_vSetHitPoints(p_stObject,ucValue);
fn_vAddHitPoints(p_stObject,ucValue);
(void) fn_ucSubHitPoints(p_stObject,ucValue);
fn_vSetHitPointsToInitValue(M_GetSetParam_p_stEngineObjValue(&stParam));
fn_vSetHitPointsInit ( hPerso, ( unsigned char ) M_GetSetParam_lValue(&stParam)) ;
fn_vSetHitPointsMax(p_stObject,ucValue);
fn_vAddHitPointsMax(p_stObject,ucValue);
(void) fn_ucSubHitPointsMax(p_stObject,ucValue);
fn_vSetHitPointsMaxToInitValue(M_GetSetParam_p_stEngineObjValue(&stParam));
fn_vSetHitPointsMaxToMaxValue(M_GetSetParam_p_stEngineObjValue(&stParam));
fn_vSetHitPointsToMaxValue(recipient);
fn_vKillEngineObjectOrAlwaysByPointer(hKilledObject);
fn_vKillEngineObjectOrAlwaysByPointer(hKilledObject);
"""


class CombatHooks(unittest.TestCase):
    def test_guardian_credit_preserves_the_world_completion_observer(self):
        for nl in (b"\n", b"\r\n"):
            setter = b"fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);"
            campaign = b"      if (ulMask==(1ul<<16) && !(oso_bits_before & ulMask) &&"
            raw = projectile_bits(nl.join([setter, campaign, b"    test) observe();", setter]))
            patched = guardian_contact(raw)
            self.assertEqual(patched.count(setter), 2)
            self.assertEqual(patched.count(campaign), 1)
            self.assertLess(patched.index(setter), patched.index(b"if (ulMask==(1ul<<28))"))
            self.assertLess(patched.index(b"oso_guardian_drop_bit(p_SuperObjPerso"), patched.index(campaign))
            self.assertNotIn(b"\n", patched.replace(nl, b""))
            for bad in (raw * 2, patched, raw.replace(campaign, b"")):
                with self.assertRaises(ValueError):
                    guardian_contact(bad)

    def test_pool_filters_raw_generator_queries_and_retires_before_actor_free(self):
        for nl in (b"\n", b"\r\n"):
            lines=[
                b'#include "../oso_actors.h"',
                b"fn_vSectInfoSetCurrentSector(p_stEngineObject->h_SectInfo, h_SOSector);",
                b"oso_actor_freed(h_SuperObject);",
                b"if (g_stAlways.d_hAlwaysGenerator[i] == _hGenerator)",
                b"return (unsigned char)(g_stAlways.d_hAlwaysGenerator[ulRank] == (void *)_hGenerator);",
                b"oso_actor_teardown();",
            ]
            fixture=nl.join(lines)
            out=pool(fixture)
            self.assertIn(b"== _hGenerator && oso_generator_matches(i,_hGenerator))",out)
            self.assertIn(b"== (void *)_hGenerator && oso_generator_matches(ulRank,_hGenerator));",out)
            self.assertLess(out.index(lines[1]),out.index(b"oso_record_generator("))
            self.assertLess(out.index(b"oso_forget_generator("),out.index(lines[2]))
            self.assertLess(out.index(b"oso_combat_reset();"),out.index(lines[-1]))
            self.assertNotIn(b"\n",out.replace(nl,b""))
            for line in lines:
                for bad in (fixture.replace(line,b""),fixture+nl+line):
                    with self.assertRaises(ValueError):
                        pool(bad)

    def test_eligibility_header_is_installed_before_combat_activation(self):
        from targeting.install import install
        with TemporaryDirectory() as tmp:
            src=Path(tmp)/"Rayman2.exe/src"
            (src/"GAM").mkdir(parents=True)
            (src/"AI").mkdir()
            (src/"GAM/GameEng.c").write_bytes(
                b'#include "../oso_life.h"\noso_react_pickup(hCharacter);')
            (src/"AI/Keyword.c").write_bytes(b"oso_pickup_target(a);\n"*2)
            (src/"AI/Function.c").write_bytes(b"\n".join([
                b"/* 0x0047B480 */",
                b"p_SuperObjTarget=M_GetSetParam_p_stSupObjValue(p_stValue);\n"*2,
                b"p_SuperObjTarget = M_GetSetParam_p_stSupObjValue(p_stValue);",
                b"hAimedPerso = M_GetSetParam_p_stSupObjValue(p_stValue);",
                b"M_Full_GetSetParam_p_stVertex(p_stValue, POS_fn_vGetTranslationVectorReadOnly(hNewSuperObjPerso->hGlobalMatrix));",
                b"POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso), &stVector);",
                b"/* 0x0047BB70 */",
            ]))
            install(tmp)
            expected=Path(__file__).resolve().parents[1]/"targeting/oso_eligible.h"
            self.assertEqual((src/"oso_eligible.h").read_bytes(), expected.read_bytes())
            actual=targeting((src/"oso_targeting.h").read_bytes())
            self.assertIn(b'#include "oso_eligible.h"',actual)
            self.assertIn(b"oso_living_hero(hero,bit)",actual)

    def test_invisible_grapple_keeps_native_ai_vetoes_and_skips_mechanics(self):
        for nl in (b"\n", b"\r\n"):
            vetoes = nl.join([
                b"        if (!((ulCurrentBits & GAM_C_CustBitNoAI)",
                b"              || (ulCurrentBits & GAM_C_CustBitProtection)",
                b"              || ((ulCurrentBits & GAM_C_CustBitNoAIWhenTooFar)",
                b"                  && fn_bStandardGameIsTooFar(hStdGame))))",
                b"            fn_vMakeCharacterThink(p_stSuperObj);",
                b"        if (oso_metrics_enabled) ++oso_ai[0];",
            ])
            mask = b"(GAM_C_CustBitUnseenFrozen | GAM_C_CustBitOutOfVisibility)"
            fixture = nl.join([
                b"void __cdecl fn_vMakeCharacterReact(HIE_tdstSuperObject *p_stSuperObj)",
                b"{",
                b"    if ((ulCurrentBits & " + mask + b")",
                b"        != " + mask + b")",
                b"    {", vetoes,
                b"        if (hStdGame",
                b"            && !((ulCurrentBits & GAM_C_CustBitNoMechanic)))",
                b"            fn_vMakeCharacterMechanicallyReact(p_stSuperObj);",
                b"    }", b"}",
            ])
            out = grapple_reaction(fixture)
            self.assertIn(b"int oso_visible = (ulCurrentBits & " + mask + b")" + nl +
                          b"        != " + mask + b";", out)
            self.assertIn(b"if (oso_visible || oso_grapple_due(p_stSuperObj) || oso_sector_controller_due(p_stSuperObj))" + nl +
                          b"    {" + nl + vetoes + nl + b"        if (oso_visible && hStdGame", out)
            self.assertEqual(out.count(b"fn_vMakeCharacterThink("), 1)
            self.assertEqual(out.count(b"fn_vMakeCharacterMechanicallyReact("), 1)
            self.assertNotIn(b"\n", out.replace(nl, b""))
            for bad in (out, fixture*2, fixture.replace(mask, b"mask"),
                        fixture.replace(b"GAM_C_CustBitNoMechanic", b"other")):
                with self.assertRaises(ValueError):
                    grapple_reaction(bad)

    def test_expression_authority_preserves_return_and_single_evaluation(self):
        for nl in (b"\n", b"\r\n"):
            out = hp_functions(EXPRESSIONS.replace(b"\n", nl))
            self.assertEqual(out.count(b"M_ReturnParam_lValue(p_stValue)"), 4)
            self.assertEqual(out.count(b"if (oso_token >= 0)"), 3)
            self.assertEqual(out.count(b"oso_combat_end(oso_target, oso_token)"), 3)
            self.assertEqual(out.count(b"if (oso_combat_script("), 1)
            self.assertEqual(out.count(b"p_stObject = oso_lum_recipient("), 1)
            for suffix in (b"", b"Max"):
                self.assertIn(b"else lValue = (long)fn_ucGetHitPoints" + suffix + b"(p_stObject);", out)
            self.assertNotIn(b"\n", out.replace(nl, b""))

    def test_procedure_authority_includes_maximum_clamp_and_saved_health(self):
        out = procedures(PROCEDURES)
        self.assertIn(b"if (OSO_SCRIPT_ALLOWED(hPerso,3,0u)) fn_vSetHitPointsInit", out)
        self.assertEqual(out.count(b"if (oso_hp_token >= 0)"), 5)
        self.assertEqual(out.count(b"OSO_SCRIPT_ALLOWED(hKilledObject,0,0u)"), 2)
        self.assertIn(b"fn_ucSubHitPointsMax(oso_hp_object,ucValue);", out)
        self.assertIn(b"oso_hp_object->h_StandardGame->ucSaveHitPoints : 0u", out)
        self.assertIn(b"oso_object->h_StandardGame->ucSaveHitPointsMax : 0u", out)

    def test_both_custom_bit_updates_preserve_their_order(self):
        setter = b"fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);"
        raw = projectile_bits((setter + b"\r\n") * 2)
        self.assertEqual(raw.count(setter), 2)
        self.assertEqual(raw.count(b"oso_note_projectile(hNewSuperObjPerso,"), 2)
        self.assertLess(raw.index(b"GAM_C_CustBitProjectile"), raw.index(setter))
        for bad in (setter, setter*3, raw):
            with self.assertRaises(ValueError):
                projectile_bits(bad)

    def test_native_indirect_damage_scopes_both_subtract_operations(self):
        for nl in (b"\n", b"\r\n"):
            procs = procedures(PROCEDURES.replace(b"\n", nl)) + nl.join([
                b"fn_vCollSetSetColliderReal(hCollSet, wIndex, M_ReturnParam_xValue(&stParam));",
                b"return(fn_p_stSubHitPoints(p_SuperObjPerso, p_stTree, M_GetSetParam_p_stEngineObjValue(&stParam)));",
            ])
            expr = hp_functions(EXPRESSIONS.replace(b"\n",nl))
            expr = b"case eFunc_SubAndGetHitPoints:" + nl + expr
            query = b"M_Full_GetSetParam_Float(p_stValue, _hCollSet ? fn_xCollSetGetColliderReal(_hCollSet, wIndex) : MTH_C_ZERO );"
            a,b,c = collider_operand(procs,expr,query)
            for raw in (a,b):
                self.assertEqual(raw.count(b"oso_operand_begin(p_SuperObjPerso);"),1)
                self.assertEqual(raw.count(b"oso_operand_end(p_SuperObjPerso,"),1)
                self.assertLess(raw.index(b"oso_operand_end(p_SuperObjPerso,"),raw.index(b"fn_ucSubHitPoints("))
            self.assertEqual(a.count(b"fn_vCollSetSetColliderReal("),1)
            self.assertLess(a.index(b"fn_vCollSetSetColliderReal("),a.index(b"oso_impact_field(hNewSuperObjPerso"))
            self.assertEqual(a.count(b"M_ReturnParam_xValue(&stParam)"),1)
            self.assertIn(b"oso_impact_field(hNewSuperObjPerso,hCollSet,ucPriority,wIndex,"
                          b"(double)fn_xCollSetGetColliderReal(hCollSet,wIndex));", a)
            self.assertEqual(c.count(b"fn_xCollSetGetColliderReal("),1)
            self.assertLess(c.index(query),c.index(b"oso_operand_read(p_SuperObjPerso"))
            for bad in (b"",query*2):
                with self.assertRaises(ValueError):
                    collider_operand(procs,expr,bad)

    def test_collider_delivery_trace_follows_native_writes(self):
        for nl in (b"\n", b"\r\n"):
            type_write=b"fn_vCollSetSetColliderType(hCollSet, (unsigned char)stParam.uParam.cValue);"
            vector_write=b"(MTH3D_tdstVector *)stParam.uParam.a_xVectorValue);"
            source=nl.join((type_write,vector_write))
            raw=collider_delivery(source)
            self.assertLess(raw.index(type_write),raw.index(b"if (ucPriority==10) oso_rhop_type("))
            self.assertEqual(raw.count(b"if (ucPriority==10)"),1)
            self.assertLess(raw.index(type_write),raw.index(b'"COLLIDER_TYPE"'))
            self.assertLess(raw.index(vector_write),raw.index(b'"COLLIDER_VECTOR"'))
            self.assertEqual(raw.count(b"if (ucPriority==255)"),2)
            self.assertNotIn(b"\n",raw.replace(nl,b""))
            for bad in (type_write,vector_write,source*2,raw):
                with self.assertRaises(ValueError):
                    collider_delivery(bad)

    def test_native_collider_priority_and_clear_are_preserved(self):
        for nl in (b"\n", b"\r\n"):
            for patch, anchor, hook in (
                (collider_reports, b"fn_vCollSetSetColliderPriority(hCollSet, ucPriority);", b"if (!oso_impact_write("),
                (collider_consumption, b"fn_vCollSetSetColliderPriority(hCollSet, 0);", b"*p_lValue = oso_impact_consume("),
            ):
                fixture = b"if (condition)" + nl + anchor
                raw = patch(fixture)
                self.assertEqual(raw.count(anchor), 1)
                self.assertLess(raw.index(hook), raw.index(anchor))
                self.assertNotIn(b"\n", raw.replace(nl, b""))
                for bad in (b"", fixture * 2, raw):
                    with self.assertRaises(ValueError):
                        patch(bad)

    def test_missing_duplicate_or_reapplied_anchors_fail_closed(self):
        for apply, raw in ((hp_functions, EXPRESSIONS), (procedures, PROCEDURES)):
            with self.assertRaises(ValueError):
                apply(raw + raw)
            with self.assertRaises(ValueError):
                apply(raw.replace(b"fn_ucSubHitPointsMax(", b"missing("))
            with self.assertRaises(ValueError):
                apply(apply(raw))

    def test_pool_observation_never_evaluates_operands(self):
        for nl in (b"\n",b"\r\n"):
            steps=[
                b"return p_fn_p_stKeyWordFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);",
                b"M_GetSetParam_p_stEngineObjValue(p_stValue) = M_p_stPersoRefInterpret(p_stTree);",
                b"(void)fn_ucGetDsgVar(ucId, 0, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), p_stValue);",
                b"return p_fn_p_stOperatorFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);",
                b"if (fn_ucGetFieldValue(M_eFieldIdInterpret(p_stTree), p_SuperObjPerso, p_stValue)",
            ]
            raw=nl.join(steps)
            out=pool_calls(raw)
            self.assertEqual(out.count(b"oso_ai_watch==-1"),len(steps))
            self.assertEqual(out.count(b"oso_ai_observe("),len(steps))
            self.assertEqual(out.count(b"= oso_grapple_link(p_SuperObjPerso,"),1)
            self.assertLess(out.index(b"M_p_stPersoRefInterpret(p_stTree);"),out.index(b"= oso_grapple_link("))
            self.assertEqual(out.count(b"= oso_barrel_target(p_SuperObjPerso,M_GetSetParam_p_stEngineObjValue(p_stValue));"),1)
            self.assertLess(out.index(b"= oso_grapple_link("),out.index(b"= oso_barrel_target("))
            self.assertLess(out.index(b"= oso_barrel_target("),out.index(steps[2]))
            for step in steps:
                self.assertEqual(out.count(step),1)
            for bad in (raw+raw, out, nl.join(steps[1:])):
                with self.assertRaises(ValueError):
                    pool_calls(bad)
            self.assertNotIn(b"\n",out.replace(nl,b""))

    def test_launch_references_require_literal_and_narrow_operands(self):
        for nl in (b"\n",b"\r\n"):
            op=nl.join([b"HIE_tdstSuperObject **hSuperObjPersoFound)",b"{",
                        b"M_EvalNextParameter(&stValue);",b"*hSuperObjPersoFound=hSuperObjPerso;"])
            fn=nl.join([b"case eFunc_CountGeneratedObjects:",b"    {",
                        b"M_EvalNextParameter(p_stValue);",
                        b"fn_ulGetNumberOfAlwaysBelongingToMe(M_GetSetParam_p_stSupObjValue(p_stValue))"])
            a,b=launch_references(op,fn)
            for raw in (a,b):
                self.assertLess(raw.index(b"==E_ti_PersoRef"),raw.index(b"M_EvalNextParameter"))
                self.assertLess(raw.index(b"M_EvalNextParameter"),raw.index(b"oso_launch_reference(p_SuperObjPerso,"))
                self.assertNotIn(b"\n",raw.replace(nl,b""))
            self.assertIn(b"==E_ti_DsgVarRef",a)
            self.assertIn(b"==9 || M_ucVarIdInterpret(p_stTree)==19",a)
            self.assertIn(b"oso_literal ? oso_launch_reference(",b)
            self.assertEqual(b.count(b"fn_ulGetNumberOfAlwaysBelongingToMe("),1)
            for bad in ((a,b),(op+op,fn),(op,fn+fn)):
                with self.assertRaises(ValueError):
                    launch_references(*bad)

    def test_projectile_direction_preserves_direct_scope(self):
        dot=b"p_stTree = fn_p_stOperatorGetPerso(p_SuperObjPerso, p_stTree, &hSuperObjPerso);"
        ultra=b"p_stTree=fn_p_stOperatorGetPerso(hCurrentSuperObjPerso,p_stTree,&hNewCurrentSuperObjPerso);"
        for nl in (b"\n",b"\r\n"):
            source=nl.join([dot,ultra,b"fn_vSetUltraOperatorPerso(hCurrentSuperObjPerso,hNewCurrentSuperObjPerso);"])
            patched=projectile_direction(source)
            self.assertEqual(patched.count(b"eKeyWord_MainActor"),2)
            self.assertEqual(patched.count(b"E_ti_PersoRef"),2)
            self.assertEqual(patched.count(b"M_GetTypeInterpret(p_stTree)==E_ti_KeyWord"),2)
            self.assertLess(patched.index(b"int oso_main ="),patched.index(dot))
            self.assertEqual(patched.count(b"=oso_aim_position("),1)
            self.assertIn(nl.join([dot,
                b"        if (oso_main && M_GetTypeInterpret(p_stTree)==E_ti_Field &&",
                b"            M_eFieldIdInterpret(p_stTree)==eField_Position)",
                b"            hSuperObjPerso=oso_aim_position(p_SuperObjPerso,hSuperObjPerso);"]),patched)
            self.assertEqual(patched.count(b"fn_p_stOperatorGetPerso("),2)
            self.assertEqual(patched.count(b"=oso_projectile_direction("),3)
            self.assertLess(patched.index(dot),patched.index(b"==eField_Position"))
            self.assertIn(b"if (oso_linked && M_GetTypeInterpret(p_stTree)==E_ti_Field)",patched)
            self.assertIn(b"hSuperObjPerso=oso_projectile_direction(p_SuperObjPerso,hSuperObjPerso,5);",patched)
            self.assertEqual(patched.count(b"=oso_jano_position("),1)
            self.assertLess(patched.index(b"if (oso_linked && M_GetTypeInterpret(p_stTree)==E_ti_Field)"),
                            patched.index(b"=oso_jano_position("))
            self.assertLess(patched.index(b"=oso_jano_position("),patched.index(b"==eField_Speed"))
            self.assertEqual(patched.count(b"==eField_Speed"),1)
            self.assertEqual(patched.count(b"M_ucVarIdInterpret(p_stTree)==99"),1)
            self.assertEqual(patched.count(b"=oso_grapple_gate("),1)
            self.assertEqual(patched.count(b"=oso_grapple_anchor("),1)
            self.assertIn(b"oso_id==59 || oso_id==9",patched)
            self.assertIn(b"oso_id==59 ? E_vt_Perso : E_vt_Integer",patched)
            self.assertIn(b"=E_vt_Boolean;",patched)
            self.assertIn(b"hSuperObjPerso=oso_projectile_direction(p_SuperObjPerso,hSuperObjPerso,6);",patched)
            self.assertNotIn(b"==eField_NormSpeed",patched)
            self.assertNotIn(b"eField_Orientation",patched)
            self.assertIn(b"eFunc_RelativeVector",patched)
            self.assertIn(b"eFunc_AbsoluteVector",patched)
            self.assertIn(b"oso_direct && !oso_main && M_eFuncIdInterpret(p_stTree)==eFunc_DistanceXToPerso",patched)
            self.assertIn(b"M_eKeyWordIdInterpret(p_stTree+1)==eKeyWord_Me",patched)
            self.assertLess(patched.index(ultra), patched.index(b"=oso_rhop_axis("))
            self.assertLess(patched.index(ultra),patched.index(b"=oso_whale_origin("))
            self.assertLess(patched.index(b"=oso_whale_origin("),patched.index(b"fn_vSetUltraOperatorPerso("))
            for site in (b"==eCond_IsCurrentStateCustomBitSet", b"==E_ti_Caps",
                         b"p_stTree[1].uParam.ulValue==8", b"==eFunc_DistanceToPerso",
                         b"M_ucVarIdInterpret(p_stTree+1)==0"):
                self.assertIn(site,patched)
            self.assertLess(patched.index(b"=oso_rhop_axis("), patched.index(b"fn_vSetUltraOperatorPerso("))
            self.assertLess(patched.index(ultra),patched.index(b"eFunc_GetPersoSighting"))
            self.assertLess(patched.index(ultra),patched.index(b"=oso_guardian_collider("))
            self.assertLess(patched.index(b"=oso_guardian_collider("),patched.index(b"fn_vSetUltraOperatorPerso("))
            self.assertIn(b"if (oso_main && M_GetTypeInterpret(p_stTree)==E_ti_Procedure",patched)
            self.assertIn(b"==eProc_SetColliderType",patched)
            self.assertIn(b"==eProc_SetColliderVector",patched)
            self.assertIn(b"M_GetTypeInterpret(p_stTree+1)==E_ti_Constant",patched)
            self.assertIn(b"M_GetTypeInterpret(p_stTree+2)==E_ti_Constant",patched)
            self.assertNotIn(b"eProc_SetColliderReal",patched)
            self.assertLess(patched.index(b"eFunc_GetPersoSighting"),patched.index(b"fn_vSetUltraOperatorPerso("))
            self.assertNotIn(b"\n",patched.replace(nl,b""))
            for bad in (dot, ultra, patched, source*2):
                with self.assertRaises(ValueError):
                    projectile_direction(bad)

    def test_clark_detector_and_three_writes_are_installed_together(self):
        for nl in (b"\n", b"\r\n"):
            condition = nl.join([
                b"if (hCharacter1)",
                b"                *p_lValue = (long)fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(",
                b"                    hCharacter1,ucChannelNumber,hCharacter2);",
                b"        return p_stTree;", b"", b"    case eCond_CollidePersoAllZDDWithPerso:"])
            operator = b"p_stTree[1].uParam.lValue,p_stTree[2].uParam.lValue);" + nl
            cond, op = clark_contact(condition, operator)
            self.assertLess(cond.index(b"hCharacter2=oso_clark_zone"), cond.index(b"fn_bIsCharacterTWO"))
            self.assertLess(cond.index(b"fn_bIsCharacterTWO"), cond.index(b"oso_clark_detected(p_"))
            self.assertEqual(cond.count(b"eCondId==eCond_CollidePersoZDDNoWithPerso"), 2)
            self.assertEqual(op.count(b"=oso_clark_collider("), 1)
            for kind in (b"Vector", b"Type", b"Real"):
                self.assertIn(b"eProc_SetCollider" + kind, op)
            self.assertNotIn(b"\n", (cond + op).replace(nl, b""))
            for args in ((b"", operator), (condition, b""), (cond, op),
                         (condition * 2, operator), (condition, operator * 2)):
                with self.assertRaises(ValueError):
                    clark_contact(*args)

    def test_installed_aim_modes(self):
        raw = (Path(__file__).resolve().parents[1] / "targeting/oso_targeting.h").read_bytes()
        out = targeting(raw)
        self.assertIn(b"return oso_enemy_aim_mode(so) != 0;", out)
        self.assertIn(b"if (!oso_enemy.spatial_only && actor", out)
        self.assertTrue(out.startswith(b"#define OSO_COMBAT_TARGETING 1"))
        self.assertIn(b"oso_enemy.spatial_only = mode == 2;", out)
        self.assertIn(b"oso_combat_roster() & bit", out)
        with self.assertRaises(ValueError):
            targeting(out)
        self.assertIn(b"d[0], d[1], d[2], d[3], reads", out)
