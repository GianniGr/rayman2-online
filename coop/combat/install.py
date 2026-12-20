"""Install after targeting/install.py in a fresh checkout."""
from pathlib import Path
import sys


def patch(engine):
    include = b'#include "../oso_targeting.h"'
    reaction = b"oso_react_enemy(hCharacter);"
    if engine.count(include) != 1 or engine.count(reaction) != 1:
        raise ValueError("Install the targeting hooks first on a clean checkout")
    newline = b"\r\n" if b"\r\n" in engine else b"\n"
    engine = engine.replace(include, include + newline + b'#include "../oso_combat.h"')
    return engine.replace(reaction, b"oso_combat_react(hCharacter);")


def inject(raw, anchor, updated):
    if raw.count(anchor) != 1:
        raise ValueError("Expected one native combat anchor: %r" % anchor)
    return raw.replace(anchor, updated)


def procedures(raw):
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    if b"oso_combat_begin(" in raw:
        raise ValueError("Already installed combat authority")
    for call, subtract, value in (
        (b"fn_vSetHitPoints(p_stObject,ucValue);", 0, "ucValue"),
        (b"fn_vAddHitPoints(p_stObject,ucValue);", 0, "255u"),
        (b"(void) fn_ucSubHitPoints(p_stObject,ucValue);", 1, "ucValue"),
        # The maximum subtraction clamps current HP as a side effect.
        (b"(void) fn_ucSubHitPointsMax(p_stObject,ucValue);", 1, "ucValue"),
        (b"fn_vSetHitPointsToInitValue(M_GetSetParam_p_stEngineObjValue(&stParam));", 0,
         "oso_hp_actor ? oso_hp_object->h_StandardGame->ucSaveHitPoints : 0u"),
    ):
        obj = "p_stObject" if b"p_stObject" in call else "M_GetSetParam_p_stEngineObjValue(&stParam)"
        native = call.decode("ascii").replace(obj, "oso_hp_object")
        before = ""
        if call == b"fn_vSetHitPoints(p_stObject,ucValue);":
            before = """
#ifdef RAYMAN2_REGRESS
        unsigned oso_before_hp = oso_hp_token >= 0 && oso_hp_actor ? oso_hp_object->h_StandardGame->ucHitPoints : 0u;
#endif"""
            native += "\n            oso_razor_set(p_SuperObjPerso,oso_hp_actor,0,ucValue);"
            native += """
#ifdef RAYMAN2_REGRESS
            { extern void oso_poloc_refill(void *,void *,void *,unsigned,unsigned);
              oso_poloc_refill(p_SuperObjPerso,oso_hp_actor,p_stTree,oso_before_hp,ucValue); }
#endif"""
        code = f"""do {{
        struct tdstEngineObject_ *oso_hp_object = {obj};
        void *oso_hp_actor = oso_hp_object && oso_hp_object->h_StandardGame
            ? M_GetSuperObject(oso_hp_object) : NULL;
        int oso_hp_token = oso_combat_begin(p_SuperObjPerso, oso_hp_actor, {subtract}, {value});{before}
        if (oso_hp_token >= 0) {{
            {native}
            if (oso_hp_token) oso_combat_end(oso_hp_actor, oso_hp_token);
        }}
    }} while (0);"""
        raw = inject(raw, call, code.encode("ascii").replace(b"\n", nl))
    # Both KillPerso forms must return before clearing a live script variable.
    kill = b"fn_vKillEngineObjectOrAlwaysByPointer(hKilledObject);"
    if raw.count(kill) != 2:
        raise ValueError("Expected both native KillPerso calls")
    guard = b"if (!OSO_SCRIPT_ALLOWED(hKilledObject,0,0u)) return p_stTree;"
    raw = raw.replace(kill, guard + nl + b"            " + kill)
    init = b"fn_vSetHitPointsInit ( hPerso, ( unsigned char ) M_GetSetParam_lValue(&stParam)) ;"
    raw = inject(raw, init, b"if (OSO_SCRIPT_ALLOWED(hPerso,3,0u)) " + init)
    for call, obj, op, value in (
        ("fn_vSetHitPointsMax(p_stObject,ucValue);", "p_stObject", 1, "ucValue"),
        ("fn_vAddHitPointsMax(p_stObject,ucValue);", "p_stObject", 1, "255u"),
        ("fn_vSetHitPointsMaxToInitValue(M_GetSetParam_p_stEngineObjValue(&stParam));",
         "M_GetSetParam_p_stEngineObjValue(&stParam)", 1,
         "oso_object && oso_object->h_StandardGame ? oso_object->h_StandardGame->ucSaveHitPointsMax : 0u"),
        ("fn_vSetHitPointsMaxToMaxValue(M_GetSetParam_p_stEngineObjValue(&stParam));",
         "M_GetSetParam_p_stEngineObjValue(&stParam)", 1, "255u"),
        ("fn_vSetHitPointsToMaxValue(recipient);", "recipient", 2, "255u"),
    ):
        native = call.replace(obj, "oso_object")
        if call == "fn_vSetHitPointsMax(p_stObject,ucValue);":
            native = ("{\n            " + native +
                      "\n            oso_razor_set(p_SuperObjPerso,oso_object && oso_object->h_StandardGame"
                      " ? M_GetSuperObject(oso_object) : NULL,1,ucValue);\n        }")
        code = f"""do {{
        struct tdstEngineObject_ *oso_object = {obj};
        if (OSO_SCRIPT_ALLOWED(oso_object,{op},{value})) {native}
    }} while (0);"""
        raw = inject(raw, call.encode("ascii"), code.encode("ascii").replace(b"\n", nl))
    return nl.join([b"extern void oso_razor_set(void *, void *, int, unsigned);",
                    b"extern int oso_combat_script(void *, void *, int, unsigned);",
                    b"#define OSO_SCRIPT_ALLOWED(o,k,v) oso_combat_script(p_SuperObjPerso, ((o) && (o)->h_StandardGame ? M_GetSuperObject(o) : NULL), k, v)",
                    b"extern int oso_combat_begin(void *, void *, int, unsigned);",
                    b"extern void oso_combat_end(void *, int);", raw])


def hp_functions(raw):
    """Guard expression forms too. A veto returns the unchanged native value.

    The interpreter already evaluated the object and amount, including any
    nested calls. Keep the two original Get calls following AddAndGet.
    """
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    amount = "(unsigned char)M_ReturnParam_lValue(p_stValue)"
    for maximum in (False, True):
        suffix = "Max" if maximum else ""
        for subtract in (False, True):
            op = "lValue = (long)fn_ucSub" if subtract else "fn_vAdd"
            call = f"{op}HitPoints{suffix}(p_stObject, {amount});"
            native = call.replace(amount, "oso_amount")
            veto = f" else lValue = (long)fn_ucGetHitPoints{suffix}(p_stObject);" if subtract else ""
            if maximum and not subtract:
                body = f"if (oso_combat_script(p_SuperObjPerso, oso_target, 1, 255u)) {native}"
            else:
                body = f"""int oso_token = oso_combat_begin(p_SuperObjPerso, oso_target, {int(subtract)}, {'oso_amount' if subtract else '255u'});
            if (oso_token >= 0) {{
                {native}
                if (oso_token) oso_combat_end(oso_target, oso_token);
            }}{veto}"""
            block = f"""do {{
            struct tdstEngineObject_ *oso_object = p_stObject;
            void *oso_target = oso_object && oso_object->h_StandardGame
                ? fn_h_StandardGameGetSuperObject(oso_object->h_StandardGame) : NULL;
            unsigned char oso_amount = {amount};
            {body}
        }} while (0);"""
            if not subtract and not maximum:
                # Match the procedure form. Return the actual recipient's HP
                # even if a Lum script held the original MainActor reference.
                block = "p_stObject = oso_lum_recipient(p_SuperObjPerso,p_stObject);\n        " + block
            raw = inject(raw, call.encode("ascii"), block.encode("ascii").replace(b"\n", nl))
    include = b'#include "GAM/HitPts.h"'
    return inject(raw, include, nl.join([include, b'#include "GAM/Actions/StdGame.h"',
                  b"extern void *oso_lum_recipient(void *, void *);",
                  b"extern int oso_combat_script(void *, void *, int, unsigned);",
                  b"extern int oso_combat_begin(void *, void *, int, unsigned);",
                  b"extern void oso_combat_end(void *, int);"]))


def special_lum_hooks(hp, expressions):
    """Scope the literal max operand and witness only the accepted native setter."""
    if b"oso_special_lum_" in hp or b"oso_special_lum_" in expressions:
        raise ValueError("Repeated or partial special Lum hooks")
    nl = b"\r\n" if b"\r\n" in expressions else b"\n"
    case = b"case eFunc_GetHitPointsMax:"
    read = b"        lValue = (long)fn_ucGetHitPointsMax(p_stObject);"
    redirect = b"        p_stObject = oso_special_lum_max(p_SuperObjPerso,p_stObject);"
    expressions = inject(expressions, case + nl + read, nl.join((case, redirect, read)))
    expressions = b"extern void *oso_special_lum_max(void *,void *);" + nl + expressions
    nl = b"\r\n" if b"\r\n" in hp else b"\n"
    begin = b"int oso_hp_token = oso_combat_begin(p_SuperObjPerso, oso_hp_actor, 0, ucValue);"
    guard = b"if (!oso_special_lum_allow(p_SuperObjPerso,oso_hp_object,ucValue)) return p_stTree;"
    hp = inject(hp, begin, guard + nl + b"        " + begin)
    call = b"            fn_vSetHitPoints(oso_hp_object,ucValue);"
    witness = b"            oso_special_lum_set(p_SuperObjPerso,oso_hp_actor,ucValue);"
    accepted = b"if (oso_hp_token >= 0) {" + nl + call
    hp = inject(hp, accepted, accepted + nl + witness)
    return nl.join((b"extern int oso_special_lum_allow(void *,void *,unsigned);",
                    b"extern void oso_special_lum_set(void *,void *,unsigned);", hp)), expressions


def collider_operand(procedures,functions,queries):
    """Observe exactly one nested real operand without evaluating any argument twice."""
    nl=b"\r\n" if b"\r\n" in functions else b"\n"
    setter=b"fn_vCollSetSetColliderReal(hCollSet, wIndex, M_ReturnParam_xValue(&stParam));"
    procedures=inject(procedures,setter,setter+nl+
        b"            oso_impact_field(hNewSuperObjPerso,hCollSet,ucPriority,wIndex,"+
        b"(double)fn_xCollSetGetColliderReal(hCollSet,wIndex));")
    procedures=b"extern void oso_impact_field(void *,void *,unsigned,int,double);"+nl+procedures
    getter=b"M_Full_GetSetParam_Float(p_stValue, _hCollSet ? fn_xCollSetGetColliderReal(_hCollSet, wIndex) : MTH_C_ZERO );"
    queries=inject(queries,getter,getter+nl+
        b"            oso_operand_read(p_SuperObjPerso,_hCollSet,wIndex,(double)M_GetSetParam_xValue(p_stValue));")
    queries=b"extern void oso_operand_read(void *,void *,int,double);"+nl+queries
    begin=b"case eFunc_SubAndGetHitPoints:"
    functions=inject(functions,begin,begin+nl+b"        oso_operand_begin(p_SuperObjPerso);")
    sub=b"lValue = (long)fn_ucSubHitPoints(p_stObject, oso_amount);"
    branch=b"if (oso_token >= 0) {"+nl+b"                "+sub
    functions=inject(functions,branch,
        b"oso_token=oso_operand_end(p_SuperObjPerso,oso_target,oso_amount,oso_token);"+nl+b"            "+branch)
    functions=nl.join([b"extern void oso_operand_begin(void *);",
                       b"extern int oso_operand_end(void *,void *,unsigned,int);",functions])
    start=b"return(fn_p_stSubHitPoints(p_SuperObjPerso, p_stTree, M_GetSetParam_p_stEngineObjValue(&stParam)));"
    procedures=inject(procedures,start,b"oso_operand_begin(p_SuperObjPerso);"+nl+b"        "+start)
    guard=b"if (oso_hp_token >= 0) {"+nl+b"            (void) fn_ucSubHitPoints(oso_hp_object,ucValue);"
    procedures=inject(procedures,guard,
        b"oso_hp_token=oso_operand_end(p_SuperObjPerso,oso_hp_actor,ucValue,oso_hp_token);"+nl+b"        "+guard)
    procedures=nl.join([b"extern void oso_operand_begin(void *);",
                        b"extern int oso_operand_end(void *,void *,unsigned,int);",procedures])
    return procedures,functions,queries


def projectile_bits(raw):
    """Observe script classification even when impact clears it in the same frame."""
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    setter = b"fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);"
    if b"oso_note_projectile(" in raw or raw.count(setter) != 2:
        raise ValueError("Expected both native custom bit updates")
    prefix = (b"if ((ulCurrentBits | fn_ulStandardGameGetCustomBits(hStdGame)) & GAM_C_CustBitProjectile)" +
              nl + b"          oso_note_projectile(hNewSuperObjPerso,hStdGame->otObjectPersonalType);" + nl)
    return (b"extern void oso_note_projectile(void *,long);" + nl +
            raw.replace(setter, prefix + b"      " + setter))


def guardian_contact(raw):
    """Observe bit 29 after the real setter without replacing the campaign's bit 17 hook."""
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    setter = b"fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);"
    anchor = setter + nl + b"      if (ulMask==(1ul<<16) && !(oso_bits_before & ulMask) &&"
    hook = nl.join([
        b"      if (ulMask==(1ul<<28)) {",
        b"          extern void oso_guardian_drop_bit(void *,void *,unsigned long,unsigned long);",
        b"          oso_guardian_drop_bit(p_SuperObjPerso,hNewSuperObjPerso,oso_bits_before,",
        b"                                fn_ulStandardGameGetCustomBits(hStdGame));",
        b"      }"])
    return inject(raw, anchor, setter + nl + hook + anchor[len(setter):])


def collider_reports(raw):
    """Filter the whole report after argument evaluation and native priority selection."""
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    priority = b"fn_vCollSetSetColliderPriority(hCollSet, ucPriority);"
    code = (b"if (!oso_impact_write(p_SuperObjPerso,hNewSuperObjPerso,hCollSet,"
            b"fn_ucCollSetGetColliderPriority(hCollSet),ucPriority)) return p_stTree;")
    if b"oso_impact_write(" in raw:
        raise ValueError("Already installed collider reports")
    return (b"extern int oso_impact_write(void *,void *,void *,unsigned,unsigned);" + nl +
            inject(raw, priority, code + nl + b"        " + priority))


def collider_delivery(raw):
    """Observe actual priority-255 writes after the engine accepts them."""
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    if b'"COLLIDER_TYPE"' in raw or b'"COLLIDER_VECTOR"' in raw:
        raise ValueError("Already installed collider delivery trace")
    for anchor, kind, value in (
        (b"fn_vCollSetSetColliderType(hCollSet, (unsigned char)stParam.uParam.cValue);",
         b"TYPE", b"(int)(unsigned char)stParam.uParam.cValue"),
        (b"(MTH3D_tdstVector *)stParam.uParam.a_xVectorValue);",
         b"VECTOR", b"(int)wIndex"),
    ):
        shell=(b"            if (ucPriority==10) oso_rhop_type(hNewSuperObjPerso,hCollSet,"+
               value+b");"+nl) if kind==b"TYPE" else b""
        raw=inject(raw,anchor,anchor+nl+shell+
            b'            if (ucPriority==255) oso_ai_observe(p_SuperObjPerso,0,"COLLIDER_'+kind+b'",'+value+b');')
    return (b"extern void oso_rhop_type(void *,void *,unsigned);"+nl+
            b"extern void oso_ai_observe(void *,unsigned,const char *,int);"+nl+raw)


def collider_consumption(raw):
    """Always consume the original priority, even for an expired seat."""
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    clear = b"fn_vCollSetSetColliderPriority(hCollSet, 0);"
    code = (b"{" + nl + b"                *p_lValue = oso_impact_consume(p_SuperObjPerso,hCollSet,"
            b"fn_ucCollSetGetColliderPriority(hCollSet));" + nl + b"                " +
            clear + nl + b"            }")
    if b"oso_impact_consume(" in raw:
        raise ValueError("Already installed collider consumption")
    return (b"extern int oso_impact_consume(void *,void *,unsigned);" + nl + inject(raw, clear, code))


def projectile_direction(raw):
    """Follow a direct linked actor or literal MainActor at launch.

    Never substitute a runtime variable, model cast or stored target.
    Keep the interpreter's original evaluation and ultra-operator stack.
    """
    if b"oso_projectile_direction(" in raw:
        raise ValueError("Already installed projectile direction")
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    ultra = b"p_stTree=fn_p_stOperatorGetPerso(hCurrentSuperObjPerso,p_stTree,&hNewCurrentSuperObjPerso);"
    code = f"""do {{
        int oso_main = M_GetTypeInterpret(p_stTree)==E_ti_KeyWord &&
            M_eKeyWordIdInterpret(p_stTree)==eKeyWord_MainActor;
        int oso_direct = M_GetTypeInterpret(p_stTree)==E_ti_PersoRef || oso_main;
        {ultra.decode("ascii")}
        if (oso_direct && !oso_main &&
            ((M_GetTypeInterpret(p_stTree)==E_ti_Condition &&
              M_eCondIdInterpret(p_stTree)==eCond_IsCurrentStateCustomBitSet &&
              M_GetTypeInterpret(p_stTree+1)==E_ti_Caps && p_stTree[1].uParam.ulValue==8) ||
             (M_GetTypeInterpret(p_stTree)==E_ti_Function &&
              M_eFuncIdInterpret(p_stTree)==eFunc_DistanceToPerso &&
              M_GetTypeInterpret(p_stTree+1)==E_ti_DsgVarRef && M_ucVarIdInterpret(p_stTree+1)==0)))
            hNewCurrentSuperObjPerso=oso_whale_origin(hCurrentSuperObjPerso,hNewCurrentSuperObjPerso);
        if (oso_main && M_GetTypeInterpret(p_stTree)==E_ti_Procedure &&
            (M_eProcedureIdInterpret(p_stTree)==eProc_SetColliderType ||
             M_eProcedureIdInterpret(p_stTree)==eProc_SetColliderVector) &&
            M_GetTypeInterpret(p_stTree+1)==E_ti_Constant &&
            M_GetTypeInterpret(p_stTree+2)==E_ti_Constant)
            hNewCurrentSuperObjPerso=oso_guardian_collider(hCurrentSuperObjPerso,
                hNewCurrentSuperObjPerso,M_eProcedureIdInterpret(p_stTree)==eProc_SetColliderVector,
                p_stTree[1].uParam.lValue,p_stTree[2].uParam.lValue);
        if (M_GetTypeInterpret(p_stTree)==E_ti_Function) {{
            int oso_read=0;
            if (oso_direct && !oso_main && M_eFuncIdInterpret(p_stTree)==eFunc_DistanceXToPerso &&
                M_GetTypeInterpret(p_stTree+1)==E_ti_KeyWord &&
                M_eKeyWordIdInterpret(p_stTree+1)==eKeyWord_Me)
                hNewCurrentSuperObjPerso=oso_rhop_axis(hCurrentSuperObjPerso,hNewCurrentSuperObjPerso);
            switch (M_eFuncIdInterpret(p_stTree)) {{
                case eFunc_GetPersoSighting: oso_read=2; break;
                case eFunc_RelativeVector: oso_read=3; break;
                case eFunc_AbsoluteVector: oso_read=4; break;
                default: break;
            }}
            if (oso_read)
                hNewCurrentSuperObjPerso=oso_projectile_direction(hCurrentSuperObjPerso,
                    hNewCurrentSuperObjPerso,oso_direct ? oso_read : -oso_read);
        }}
    }} while (0);"""
    raw=inject(raw,ultra,code.encode("ascii").replace(b"\n",nl))
    # The initial collision segment projects (shot.Position - hero.Position)
    # onto the shooter's sight axis. Keep the two operands on the same seat.
    # RelativeVector also inherits the linked hero's velocity at launch.
    # Other linked fields and target-selection variables are diagnostic only.
    dot=b"p_stTree = fn_p_stOperatorGetPerso(p_SuperObjPerso, p_stTree, &hSuperObjPerso);"
    trace=b"""do {
        int oso_linked = M_GetTypeInterpret(p_stTree)==E_ti_PersoRef;
        int oso_main = M_GetTypeInterpret(p_stTree)==E_ti_KeyWord &&
            M_eKeyWordIdInterpret(p_stTree)==eKeyWord_MainActor;
        p_stTree = fn_p_stOperatorGetPerso(p_SuperObjPerso, p_stTree, &hSuperObjPerso);
        if (oso_main && M_GetTypeInterpret(p_stTree)==E_ti_Field &&
            M_eFieldIdInterpret(p_stTree)==eField_Position)
            hSuperObjPerso=oso_aim_position(p_SuperObjPerso,hSuperObjPerso);
        if (oso_linked && M_GetTypeInterpret(p_stTree)==E_ti_DsgVarRef) {
            int oso_id=(int)M_ucVarIdInterpret(p_stTree);
            if (hSuperObjPerso && (oso_id==59 || oso_id==9)) {
                hSuperObjPerso=oso_grapple_anchor(p_SuperObjPerso,hSuperObjPerso,oso_id);
                if (!hSuperObjPerso) {
                    M_GetSetParam_lValue((AI_tdstGetSetParam *)p_lValue)=0;
                    M_GetSetParam_Type((AI_tdstGetSetParam *)p_lValue)=oso_id==59 ? E_vt_Perso : E_vt_Integer;
                    return p_stTree+1;
                }
            }
            if (hSuperObjPerso && M_ucVarIdInterpret(p_stTree)==99) {
                hSuperObjPerso=oso_grapple_gate(p_SuperObjPerso,hSuperObjPerso);
                if (!hSuperObjPerso) {
                    M_GetSetParam_lValue((AI_tdstGetSetParam *)p_lValue)=0;
                    M_GetSetParam_Type((AI_tdstGetSetParam *)p_lValue)=E_vt_Boolean;
                    return p_stTree+1;
                }
            }
            (void)oso_projectile_direction(p_SuperObjPerso,hSuperObjPerso,-1000-(int)M_ucVarIdInterpret(p_stTree));
        }
        if (oso_linked && M_GetTypeInterpret(p_stTree)==E_ti_Field) {
            if (M_eFieldIdInterpret(p_stTree)==eField_Position) {
                hSuperObjPerso=oso_jano_position(p_SuperObjPerso,hSuperObjPerso);
                hSuperObjPerso=oso_projectile_direction(p_SuperObjPerso,hSuperObjPerso,5);
            }
            else if (M_eFieldIdInterpret(p_stTree)==eField_Speed)
                hSuperObjPerso=oso_projectile_direction(p_SuperObjPerso,hSuperObjPerso,6);
            else
                (void)oso_projectile_direction(p_SuperObjPerso,hSuperObjPerso,-2000-(int)M_eFieldIdInterpret(p_stTree));
        }
    } while (0);"""
    raw=inject(raw,dot,trace.replace(b"\n",nl))
    return nl.join([b'#include "AI/EnumKey.h"',b'#include "AI/EnumFunc.h"',b'#include "AI/EnumProc.h"',
                    b'#include "AI/EnumCond.h"',
                    b"extern void *oso_whale_origin(void *, void *);",
                    b"extern void *oso_jano_position(void *, void *);",
                    b"extern void *oso_aim_position(void *, void *);",
                    b"extern void *oso_rhop_axis(void *, void *);",
                    b"extern void *oso_guardian_collider(void *, void *, int, long, long);",
                    b"extern void *oso_grapple_anchor(void *, void *, int);",
                    b"extern void *oso_grapple_gate(void *, void *);",
                    b"extern void *oso_projectile_direction(void *, void *, int);",raw])


def clark_contact(condition, operator):
    """Keep Clark's native zone test and the three direct hit writes together."""
    if b"oso_clark_zone(" in condition or b"oso_clark_collider(" in operator:
        raise ValueError("Already installed Clark contact")
    nl=b"\r\n" if b"\r\n" in condition else b"\n"
    check=b"if (hCharacter1)"+nl+b"                *p_lValue = (long)fn_bIsCharacterTWODetectedByThisZddOfCharacterOne("
    hook=b"if (eCondId==eCond_CollidePersoZDDNoWithPerso)"+nl+(
        b"                hCharacter2=oso_clark_zone(p_SuperObjPerso,hCharacter1,hCharacter2,ucChannelNumber);")
    condition=inject(condition,check,hook+nl+b"            "+check)
    end=b"        return p_stTree;"+nl+nl+b"    case eCond_CollidePersoAllZDDWithPerso:"
    condition=inject(condition,end,b"        if (eCondId==eCond_CollidePersoZDDNoWithPerso)"+nl+
        b"            oso_clark_detected(p_SuperObjPerso,hCharacter2,*p_lValue!=0);"+nl+end)
    condition=nl.join([b"extern void *oso_clark_zone(void *,void *,void *,unsigned);",
                       b"extern void oso_clark_detected(void *,void *,int);",condition])
    nl=b"\r\n" if b"\r\n" in operator else b"\n"
    anchor=b"p_stTree[1].uParam.lValue,p_stTree[2].uParam.lValue);"
    scoped=b"""
        if (oso_main && M_GetTypeInterpret(p_stTree)==E_ti_Procedure &&
            (M_eProcedureIdInterpret(p_stTree)==eProc_SetColliderVector ||
             M_eProcedureIdInterpret(p_stTree)==eProc_SetColliderType ||
             M_eProcedureIdInterpret(p_stTree)==eProc_SetColliderReal) &&
            M_GetTypeInterpret(p_stTree+1)==E_ti_Constant &&
            M_GetTypeInterpret(p_stTree+2)==E_ti_Constant)
            hNewCurrentSuperObjPerso=oso_clark_collider(hCurrentSuperObjPerso,hNewCurrentSuperObjPerso,
                M_eProcedureIdInterpret(p_stTree)==eProc_SetColliderVector ? 2 :
                M_eProcedureIdInterpret(p_stTree)==eProc_SetColliderType ? 3 : 4,
                p_stTree[1].uParam.lValue,p_stTree[2].uParam.lValue);"""
    operator=inject(operator,anchor,anchor+scoped.replace(b"\n",nl))
    return condition,b"extern void *oso_clark_collider(void *,void *,int,long,long);"+nl+operator


def launch_references(operator, function):
    """Keep Dot reads and assignment targets paired, including the charge reset."""
    decl=b"extern void *oso_launch_reference(void *,void *,int);"
    if decl in operator or decl in function:
        raise ValueError("Already installed launch references")
    nl=b"\r\n" if b"\r\n" in operator else b"\n"
    entry=b"HIE_tdstSuperObject **hSuperObjPersoFound)"+nl+b"{"
    operator=inject(operator,entry,entry+nl+
                    b"  int oso_literal=M_GetTypeInterpret(p_stTree)==E_ti_PersoRef;")
    assign=b"*hSuperObjPersoFound=hSuperObjPerso;"
    operator=inject(operator,assign,nl.join([
        b"if (oso_literal && M_GetTypeInterpret(p_stTree)==E_ti_DsgVarRef &&",
        b"        (M_ucVarIdInterpret(p_stTree)==9 || M_ucVarIdInterpret(p_stTree)==19))",
        b"        hSuperObjPerso=oso_launch_reference(p_SuperObjPerso,hSuperObjPerso,(int)M_ucVarIdInterpret(p_stTree));",
        b"    "+assign]))
    operator=decl+nl+operator
    nl=b"\r\n" if b"\r\n" in function else b"\n"
    case=b"case eFunc_CountGeneratedObjects:"+nl+b"    {"
    function=inject(function,case,case+nl+b"      int oso_literal=M_GetTypeInterpret(p_stTree)==E_ti_PersoRef;")
    arg=b"M_GetSetParam_p_stSupObjValue(p_stValue)"
    count=b"fn_ulGetNumberOfAlwaysBelongingToMe("+arg+b")"
    function=inject(function,count,b"fn_ulGetNumberOfAlwaysBelongingToMe(oso_literal ? oso_launch_reference(p_SuperObjPerso,"+arg+b",0) : "+arg+b")")
    return operator,decl+nl+function


def pool_calls(raw):
    """Distinguish literal MainActor, linked actor and runtime variable reads."""
    nl=b"\r\n" if b"\r\n" in raw else b"\n"
    if b"oso_ai_watch==-1" in raw:
        raise ValueError("Already installed pool observations")
    for anchor, node in (
        (b"return p_fn_p_stKeyWordFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);",
         'if (eKeyWordId==eKeyWord_MainActor) oso_ai_observe(p_SuperObjPerso,g_ucNRule,"eKeyWord_MainActor",-1);'),
        (b"M_GetSetParam_p_stEngineObjValue(p_stValue) = M_p_stPersoRefInterpret(p_stTree);",
         'oso_ai_observe(p_SuperObjPerso,g_ucNRule,"E_ti_PersoRef",-1);'),
        (b"(void)fn_ucGetDsgVar(ucId, 0, AI_M_stGetMindOfSuperObj(p_SuperObjPerso), p_stValue);",
         'oso_ai_observe(p_SuperObjPerso,g_ucNRule,"E_ti_DsgVarRef",ucId);'),
        (b"return p_fn_p_stOperatorFunctionPtr(p_SuperObjPerso, p_stTree, p_stValue);",
         'oso_ai_observe(p_SuperObjPerso,g_ucNRule,"E_ti_Operator",eOperatorId);'),
        (b"if (fn_ucGetFieldValue(M_eFieldIdInterpret(p_stTree), p_SuperObjPerso, p_stValue)",
         'oso_ai_observe(p_SuperObjPerso,g_ucNRule,"E_ti_Field",M_eFieldIdInterpret(p_stTree));'),
    ):
        raw=inject(raw,anchor,b"if (oso_ai_watch==-1) { "+node.encode("ascii")+b" }"+nl+b"    "+anchor)
    ref=b"M_GetSetParam_p_stEngineObjValue(p_stValue) = M_p_stPersoRefInterpret(p_stTree);"
    # Literal links also feed Dot assignments and Ultra operations. Preserve
    # the native object type and evaluate the tree exactly once for both hooks.
    raw=inject(raw,ref,nl.join([ref,
        b"    M_GetSetParam_p_stEngineObjValue(p_stValue) = oso_grapple_link(p_SuperObjPerso,M_GetSetParam_p_stEngineObjValue(p_stValue));",
        b"    M_GetSetParam_p_stEngineObjValue(p_stValue) = oso_barrel_target(p_SuperObjPerso,M_GetSetParam_p_stEngineObjValue(p_stValue));"]))
    return nl.join([b"extern void *oso_grapple_link(void *, void *);",
                    b"extern void *oso_barrel_target(void *, void *);",raw])


def pool(raw):
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    inc = b'#include "../oso_actors.h"'
    raw = inject(raw, inc, nl.join([inc, b'#include "../oso_combat_pool.h"',
                                   b"extern void oso_combat_reset(void);"]))
    spawn = b"fn_vSectInfoSetCurrentSector(p_stEngineObject->h_SectInfo, h_SOSector);"
    raw = inject(raw, spawn, spawn + nl +
                 b"            oso_record_generator(i, h_stSuperObject, _hGenerator);")
    free = b"oso_actor_freed(h_SuperObject);"
    raw = inject(raw, free, b"oso_forget_generator(ulRank);" + nl + b"    " + free)
    for index in (b"i", b"ulRank"):
        comparison = b"g_stAlways.d_hAlwaysGenerator[" + index + b"] == "
        comparison += b"(void *)_hGenerator" if index == b"ulRank" else b"_hGenerator"
        raw = inject(raw, comparison, comparison + b" && oso_generator_matches(" + index + b",_hGenerator)")
    close = b"oso_actor_teardown();"
    return inject(raw, close, nl.join([b"memset(oso_shots, 0, sizeof oso_shots);",
                                      b"    oso_combat_reset();", b"    " + close]))


def grapple_reaction(raw):
    """Keep the original visibility decision for mechanics and all other actors."""
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    react = b"void __cdecl fn_vMakeCharacterReact(HIE_tdstSuperObject *p_stSuperObj)"
    raw = inject(raw, react, b"extern int oso_grapple_due(void *);" + nl +
                 b"extern int oso_sector_controller_due(void *);" + nl + react)
    bits = b"(GAM_C_CustBitUnseenFrozen | GAM_C_CustBitOutOfVisibility)"
    visible = b"(ulCurrentBits & " + bits + b")" + nl + b"        != " + bits
    raw = inject(raw, b"if (" + visible + b")",
                 b"int oso_visible = " + visible + b";" + nl +
                 b"    if (oso_visible || oso_grapple_due(p_stSuperObj) || oso_sector_controller_due(p_stSuperObj))")
    mechanics = nl + b"            && !((ulCurrentBits & GAM_C_CustBitNoMechanic)"
    return inject(raw, b"if (hStdGame" + mechanics, b"if (oso_visible && hStdGame" + mechanics)


def targeting(raw):
    """Select the same integrated targeting code as the four-player fixture."""
    define = b"#define OSO_COMBAT_TARGETING 1"
    if define in raw or raw.count(b"#ifdef OSO_COMBAT_TARGETING") != 4:
        raise ValueError("Expected the standalone targeting hooks")
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    return define + nl + raw


def install(root):
    if __package__:
        from .rebound_install import instrument
    else:
        from rebound_install import instrument
    src = Path(root) / "Rayman2.exe/src"
    engine = src / "GAM/GameEng.c"
    data = patch(engine.read_bytes())
    tick = b"oso_actor_tick(hMainChar);"
    nl = b"\r\n" if b"\r\n" in data else b"\n"
    data = inject(data, tick, tick + nl + b"        oso_expire_generators();")
    ai = src / "AI/Procedur.c"
    function = src / "AI/Function.c"
    always = src / "GAM/Always.c"
    target = src / "oso_targeting.h"
    aim = targeting(target.read_bytes())
    condition = src / "AI/Cond.c"
    hp = guardian_contact(projectile_bits(collider_delivery(collider_reports(procedures(ai.read_bytes())))))
    consume = collider_consumption(condition.read_bytes())
    expressions = hp_functions(function.read_bytes())
    hp, expressions = special_lum_hooks(hp, expressions)
    queries = src / "AI/Functio1.c"
    hp,expressions,reads=collider_operand(hp,expressions,queries.read_bytes())
    hp,consume,reads=instrument(hp,consume,reads)
    operator = src / "AI/Operator.c"
    direction = projectile_direction(operator.read_bytes())
    consume,direction = clark_contact(consume,direction)
    direction,expressions = launch_references(direction,expressions)
    interpreter = src / "AI/Intell.c"
    observer = pool_calls(interpreter.read_bytes())
    owners = pool(always.read_bytes())
    inc = b'#include "../oso_combat_pool.h"'
    owners = inject(owners, inc, inc + nl + b'#include "../oso_razor_rebound.h"')
    react = src / "GAM/ia_dnm.c"
    reaction = grapple_reaction(react.read_bytes())
    for name in ("combat_policy.h", "oso_combat.h", "oso_combat_pool.h", "oso_impact.h",
                 "oso_razor_rebound.h"):
        (src / name).write_bytes(Path(__file__).with_name(name).read_bytes())
    target.write_bytes(aim)
    ai.write_bytes(hp)
    condition.write_bytes(consume)
    function.write_bytes(expressions)
    queries.write_bytes(reads)
    operator.write_bytes(direction)
    interpreter.write_bytes(observer)
    always.write_bytes(owners)
    react.write_bytes(reaction)
    engine.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])
