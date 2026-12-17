/* ship_fixture.py links the guest VEHICLE fixture to the installed script
 * guard and native deactivation body. No interpreter or level is run. */
#define main existing_shell_tests
#include "test_shell_proxy.c"
#undef main

#define RAYMAN2_REGRESS 1
#define oso_carmen_id(s) 0
#define oso_local_puzzle(so) 0
/* oso_world_actor excludes shells owned by the proxy. */
#define oso_script_target(obj) NULL
#define fn_h_StandardGameGetSuperObject(s) ((s)==&shell.st ? &shell : NULL)
#define PLA_fn_vDesInitAllChildOfCharacter(so,obj) ((void)0)
#define SND_fn_vKillObjectSound2(so,type) ((void)0)
#define fn_bf1StandardGameGetIsDesactivateAtAll(s) ((s)->ucMiscFlags&GAM_C_DesactivateAtAll)
#define M_ObjectIsActivable(obj) ((obj)->h_StandardGame->ucMiscFlags&GAM_C_Activable)
#define fn_vStandardGameSetIsActivable(s,value) ((s)->ucMiscFlags&=~GAM_C_Activable)
#define fn_vStandardGameSetIsDesactivateAtAll(s,value) ((s)->ucMiscFlags&=~GAM_C_DesactivateAtAll)
#define M_UnactivateObject(obj) ((obj)->h_StandardGame->ucMiscFlags&=~GAM_C_Active)
#define oso_ri_event(...) ((void)ri_before)
#include "ship_actions.inc"

int main(int argc,char **argv)
{
    OsoVehicleFrame f;
    uint32_t binding;
    int ok;
    if (argc==2 && !strcmp(argv[1],"regression")) return existing_shell_tests();
    g_stEngineStructure.szLevelName=level="Astro_00";
    personal="MIC_ObusViolent";
    root.hGlobalMatrix=&world_matrix;
    root.hFirstElementDyn=&shell;
    shell.hFatherDyn=&root;
    shell.hLocalMatrix=&relative;
    shell.hGlobalMatrix=&absolute;
    shell.st=(Standard){13,11,13,GAM_C_Active|GAM_C_Activable,0};
    shell.obj=&object;
    object.h_StandardGame=&shell.st;
    local=0;
    assert(!oso_world_guard_action(&object)); /* native host I1 and I8 */
    local=2;
    g_stEngineStructure.szLevelName="Astro_10";
    assert(!oso_world_guard_action(&object)); /* identical raw tuple */
    g_stEngineStructure.szLevelName=level;
    ++shell.st.otObjectModelType;
    assert(!oso_world_guard_action(&object));
    --shell.st.otObjectModelType;
    shell.st.ucMiscFlags|=GAM_C_Always;
    assert(!oso_world_guard_action(&object));
    shell.st.ucMiscFlags&=~GAM_C_Always;
    assert(!tick && oso_shell_proxy_hide(&shell));
    /* I1 before the first packet. The guest need never run I8 locally. */
    if (!oso_world_guard_action(&object)) fn_vDesactiveAnObject(&object);
    assert(!!(shell.st.ucMiscFlags&GAM_C_Activable)==PATCHED);
    assert(oso_shell_proxy_hide(&shell));
    /* Normal move to the inactive list when the local sector is culled. */
    shell.st.ucMiscFlags&=~GAM_C_Active;
    shell.hFatherDyn=&dormant;
    dormant.hFirstElementDyn=&shell;
    root.hFirstElementDyn=NULL;
    assert(oso_vehicle_decode(&f,"VEHICLE 20 14 11 13 1 0 0 0 7 11 5 "
                               "32767 0 0 0 32767 0 0 0 0"));
    tick=f.tick;
    assert(!oso_shell_proxy_apply(&f,epoch-1,0) && !wakes);
    shell.st.ucMiscFlags|=GAM_C_DesactivateAtAll;
    assert(!oso_shell_proxy_apply(&f,epoch,0) && !wakes);
    shell.st.ucMiscFlags&=~GAM_C_DesactivateAtAll;
    ok=oso_shell_proxy_apply(&f,epoch,0);
    printf("Astro_00 #14 guest I1 then paired phase 1: placed=%d wakes=%u\n",ok,wakes);
    assert(ok==PATCHED && wakes==PATCHED && !oso_shell_proxy_subject(2));
    f.tick=++tick;
    f.phase=2; f.pilot=2; f.owner=77; f.hp=f.maxhp=1;
    assert(!oso_shell_proxy_apply(&f,epoch,76));
    assert(oso_shell_proxy_apply(&f,epoch,77)==PATCHED);
    assert(oso_shell_proxy_axis(&binding)==PATCHED && binding==(PATCHED ? 77 : 0));
    ++lease[1];
    assert(!oso_shell_proxy_axis(&binding) && !binding && !oso_shell_proxy_apply(&f,epoch,77));
    f.tick=++tick; f.owner=78;
    assert(oso_shell_proxy_apply(&f,++epoch,78)==PATCHED);
    assert(oso_shell_proxy_axis(&binding)==PATCHED && binding==(PATCHED ? 78 : 0));
    printf("P2 axis after lease change: stale=0 fresh=%u\n",(unsigned)binding);
    return 0;
}
