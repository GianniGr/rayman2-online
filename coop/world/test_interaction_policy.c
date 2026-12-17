/* cc -std=c99 -Wall -Wextra -Werror test_interaction_policy.c -o test_interaction_policy */
#include <assert.h>
#include "oso_interaction_policy.h"
#include "oso_credit_ledger.h"

static void test_dispenser_reset(void)
{
    OsoBarrelCycle cycle={0};
    OsoBarrelContact contact={644,2,UINT64_C(0x100000005),23};
    /* sparse-carry-ikz6f839. The opening and ordinary throw are not
     * dispenser resets. The interrupted take goes directly from 4 to 7. */
    assert(!oso_barrel_reset_edge(&cycle,23,1,1,1,5));
    assert(!oso_barrel_reset_edge(&cycle,23,1,0,1,5));
    assert(!oso_barrel_reset_edge(&cycle,23,231,0,6,4));
    assert(!oso_barrel_reset_edge(&cycle,23,231,1,6,2));
    assert(!oso_barrel_reset_edge(&cycle,23,241,1,2,5));
    assert(oso_barrel_reset_edge(&cycle,23,241,0,4,7));
    assert(!oso_barrel_reset_edge(&cycle,23,241,0,4,7));
    assert(!oso_barrel_retake(&cycle,&contact,23,664,2,5,0));
    assert(!oso_barrel_retake(&cycle,&contact,23,664,2,contact.lease,2));
    assert(!oso_barrel_retake(&cycle,&contact,23,664,1,contact.lease,0));
    assert(!oso_barrel_retake(&cycle,&contact,23,705,2,contact.lease,0));
    assert(oso_barrel_retake(&cycle,&contact,23,664,2,contact.lease,0));
    assert(!oso_barrel_reset_edge(&cycle,23,782,0,4,2));
    assert(!oso_barrel_reset_edge(&cycle,23,782,1,2,1));
    assert(!oso_barrel_reset_edge(&cycle,23,901,1,1,5));
    assert(oso_barrel_reset_edge(&cycle,23,901,0,2,7));
    contact.tick=890; /* Previous use, even inside the 60-tick pin. */
    assert(!oso_barrel_retake(&cycle,&contact,23,915,2,contact.lease,0));
    contact.tick=947;
    assert(oso_barrel_retake(&cycle,&contact,23,967,2,contact.lease,0));
    /* Different actors, different ticks, mixed phases and pooled objects. */
    cycle=(OsoBarrelCycle){0};
    assert(!oso_barrel_reset_edge(&cycle,21,2642,1,1,5));
    assert(!oso_barrel_reset_edge(&cycle,23,2642,0,2,7));
    assert(!oso_barrel_reset_edge(&cycle,21,2642,1,1,5));
    assert(!oso_barrel_reset_edge(&cycle,21,2643,0,2,7));
    assert(!oso_barrel_reset_edge(&cycle,21,2642,1,2,5));
    assert(!oso_barrel_reset_edge(&cycle,21,2642,0,2,7));
    assert(!oso_barrel_reset_edge(&cycle,65557,2642,1,1,5));
    assert(!oso_barrel_reset_edge(&cycle,65557,2642,0,2,7));
    assert(!oso_barrel_reset_edge(&cycle,21,2642,1,1,5));
    assert(oso_barrel_reset_edge(&cycle,21,2642,0,2,7));
    contact=(OsoBarrelContact){3041,2,5,21};
    assert(oso_barrel_retake(&cycle,&contact,21,3061,2,5,0));
}

static void test_first_and_continuing_copy(void)
{
    const uint64_t lease=UINT64_C(0x100000005);
    OsoBarrelCycle cycle={0};
    OsoBarrelContact empty={0},opening={211,1,lease,23},bast={1573,2,lease,21};
    /* The literal Cask_30 template survives seat replacement between
     * the opening collision and copy. A matching low word is not enough. */
    assert(oso_barrel_copy_valid(&cycle,&opening,&empty,23,231,1,lease,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&opening,&empty,23,231,1,5,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&empty,&empty,23,231,1,lease,0,0));
    opening.seat=2;
    assert(!oso_barrel_copy_valid(&cycle,&opening,&empty,23,231,2,lease,0,0));
    assert(oso_barrel_copy_valid(&cycle,&opening,&empty,23,231,2,lease,0,1));
    /* Bast_22 has no scripted P1 exception. Neither the vacant template
     * nor a replacement in the same slot can complete P2's first take. */
    assert(oso_barrel_copy_valid(&cycle,&bast,&empty,21,1591,2,lease,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&bast,&empty,21,1591,1,lease,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&bast,&empty,21,1591,2,5,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&bast,&empty,21,1591,2,lease,2,0));
    assert(!oso_barrel_copy_valid(&cycle,&bast,&empty,21,1634,2,lease,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&empty,&empty,21,1591,2,lease,0,0));
    assert(oso_barrel_copy_valid(&cycle,&empty,&bast,21,1703,2,lease,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&empty,&bast,21,1703,2,5,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&empty,&bast,21,1703,1,lease,0,0));
    assert(!oso_barrel_reset_edge(&cycle,21,1722,1,1,5));
    assert(oso_barrel_reset_edge(&cycle,21,1722,0,2,7));
    bast.tick=1722;
    assert(!oso_barrel_copy_valid(&cycle,&bast,&bast,21,1750,2,lease,0,0));
    bast.tick=1740;
    assert(oso_barrel_copy_valid(&cycle,&bast,&empty,21,1750,2,lease,0,0));
    cycle.waiting=0;
    assert(oso_barrel_copy_valid(&cycle,&empty,&bast,21,1751,2,lease,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&bast,&empty,21,1751,2,lease,0,0));
}

static void test_interrupted_module_copy(void)
{
    const uint64_t lease=UINT64_C(0x100000005);
    int barrel=oso_puzzle_kind("Cask_30",23,"tonneau_boum","BNT_TonneauFuse");
    /* A real copy from the vacant P1 template can only schedule a return
     * when another player is present. No unowned copy grants a hold. */
    for (unsigned roster=0;roster<16;roster++) for (unsigned dead=0;dead<16;dead++) {
        int abandon=!(roster & 1u) && (roster & ~dead & 14u);
        assert(oso_module_copy_action(barrel,0,1,roster,dead,0)==
               (abandon ? OSO_COPY_ABANDON : OSO_COPY_IGNORE));
        assert(oso_module_copy_action(barrel,0,0,roster,dead,0)==OSO_COPY_IGNORE);
        assert(oso_module_copy_action(OSO_PUZZLE_NONE,0,1,roster,dead,0)==OSO_COPY_IGNORE);
        for (unsigned seat=1;seat<=4;seat++) {
            unsigned bit=1u<<(seat-1);
            int expected=!(roster & bit) ? OSO_COPY_IGNORE :
                         (dead & bit) ? OSO_COPY_ABANDON : OSO_COPY_HOLD;
            assert(oso_module_copy_action(barrel,seat,seat==1,roster,dead,lease)==expected);
            assert(oso_module_copy_action(barrel,seat,seat==1,roster,dead,0)==OSO_COPY_IGNORE);
            assert(oso_module_copy_action(OSO_PUZZLE_NONE,seat,seat==1,roster,dead,lease)==
                   (expected==OSO_COPY_HOLD ? OSO_COPY_HOLD : OSO_COPY_IGNORE));
        }
    }
    assert(oso_module_copy_action(barrel,5,0,15,0,lease)==OSO_COPY_IGNORE);
    {
        OsoBarrelContact pending={231,1,0,23};
        OsoCarried history={{0}};
        /* A join before publication does not adopt an orphan. Native throw
         * and dispenser transitions retain precedence over cleanup. */
        assert(oso_barrel_needs_cleanup(&pending,lease,0));
        assert(oso_barrel_abandoned(&pending,23,4,0,lease,1));
        assert(!oso_barrel_abandoned(&pending,23,4,1,lease,1));
        assert(!oso_barrel_abandoned(&pending,23,6,0,lease,1));
        assert(!oso_carry_status(&history,23,0));
        assert(!oso_carry_status(&history,23,1));
        assert(oso_puzzle_action(barrel,8,oso_carry_status(&history,23,0),14)==OSO_PUZZLE_STORE);
        assert(oso_puzzle_action(barrel,14,oso_carry_status(&history,23,0),8)==OSO_PUZZLE_REUSE);
        assert(!oso_carry_status(&history,24,0));
    }
}

static void test_water_dispenser(void)
{
    const uint64_t lease=UINT64_C(0x100000005);
    OsoBarrelCycle cycle={0};
    OsoBarrelContact empty={0},take={100,4,lease,33};
    int item=oso_puzzle_kind("Water_10",33,"tonneau_boum","BNT_TonneauFuse");
    assert(item==OSO_PUZZLE_BARREL && oso_water_piece(33,11,30)==item);
    assert(oso_fixed_barrel("Water_10:33:tonneau_boum:BNT_TonneauFuse",0));
    assert(!oso_fixed_barrel("Water_20:33:tonneau_boum:BNT_TonneauFuse",1));
    assert(!oso_fixed_barrel("Water_10:32:tonneau_boum:BNT_TonneauFuse",1));
    assert(!oso_water_piece(33,11,29) && !oso_water_piece(32,23,29));
    assert(!oso_water_piece(65569,11,30) && !oso_water_piece(34,16,31));
    assert(!oso_puzzle_kind("Water_10",33,"tonneau_boum","alw_tonneau_mod"));
    assert(!oso_puzzle_kind("Water_10",32,"Cage","SUN_Tono_Genera"));
    /* A real contact precedes the first and each subsequent module-14 copy. */
    assert(!oso_barrel_copy_valid(&cycle,&empty,&empty,33,110,4,lease,0,0));
    assert(oso_barrel_copy_valid(&cycle,&take,&empty,33,120,4,lease,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&take,&empty,33,120,1,lease,0,0));
    assert(oso_barrel_copy_valid(&cycle,&empty,&take,33,500,4,lease,0,0));
    assert(!oso_barrel_copy_valid(&cycle,&empty,&take,33,500,4,5,0,0));
    assert(!oso_barrel_abandoned(&take,33,4,1,0,0));
    assert(!oso_barrel_reset_edge(&cycle,33,501,0,4,2));
    assert(!oso_barrel_reset_edge(&cycle,33,550,1,1,5));
    assert(oso_barrel_reset_edge(&cycle,33,550,0,2,7));
    take.tick=550;
    assert(!oso_barrel_copy_valid(&cycle,&take,&empty,33,551,4,lease,0,0));
    take.tick=551;
    assert(oso_barrel_copy_valid(&cycle,&take,&empty,33,570,4,lease,0,0));
    cycle.waiting=0;
    assert(oso_barrel_abandoned(&take,33,4,0,5,1));
    assert(!oso_barrel_reset_edge(&cycle,33,600,1,2,5));
    assert(oso_barrel_reset_edge(&cycle,33,600,0,4,7));
    take=(OsoBarrelContact){620,2,5,33};
    assert(!oso_barrel_copy_valid(&cycle,&take,&empty,33,640,2,5,2,0));
    assert(oso_barrel_copy_valid(&cycle,&take,&empty,33,640,2,5,0,0));
    assert(oso_water_action(item,8,128,10)==OSO_PUZZLE_STORE);
    assert(oso_water_action(item,14,32,8)==OSO_PUZZLE_REUSE);
    assert(!oso_water_action(item,10,128,14));
    assert(!oso_water_action(item,11,32,14));
    assert(oso_water_action(item,11,128,8)==OSO_PUZZLE_REMOVE);
    assert(oso_water_action(item,11,0,14)==OSO_PUZZLE_REMOVE);
    assert(!oso_water_action(item,14,64,11));
    for (long id=30;id<=36;id++) {
        int metal=id==30 || id==36,wood=id==31 || id==35;
        int panel=oso_puzzle_kind("Water_10",id,"sparadrap_metal","STN_sparadrap_m");
        int door=oso_puzzle_kind("Water_10",id,"porte_bois","CEB_porte_bois");
        assert((panel==OSO_PUZZLE_PANEL)==metal && panel==oso_water_piece(id,21,27));
        assert((door==OSO_PUZZLE_PANEL)==wood && door==oso_water_piece(id,22,28));
        assert(!oso_machine_panel(id));
        assert(!oso_water_action(panel|door,10,0,14));
        assert(!oso_water_action(panel|door,11,128,10));
        assert((oso_water_action(panel|door,11,0,10)==OSO_PUZZLE_REMOVE)==(metal || wood));
    }
}

int main(void)
{
    unsigned a, b;
    OsoCredit credit;
    int button, dialogue;
    int pool[2] = {0,0};
    test_dispenser_reset();
    test_first_and_continuing_copy();
    test_interrupted_module_copy();
    test_water_dispenser();
    {
        uint32_t cells[45]={0};
        assert(oso_rescue_key("Learn_10",78,27,36)==840);
        assert(oso_rescue_key("Learn_10",64,27,36)==841);
        assert(!oso_rescue_key("Learn_10",77,27,40));
        assert(!oso_rescue_key("Learn_10",78,27,40));
        assert(!oso_rescue_key("Learn_20",78,27,36));
        assert(!oso_rescue_key(NULL,78,27,36));
        for (int seat=1;seat<=4;++seat) {
            assert(oso_ownership_frame(seat,100,100,2,0));
            assert(!oso_ownership_frame(seat,100,100,2,1));
            assert(!oso_ownership_frame(seat,100,101,2,0));
            assert(!oso_ownership_frame(seat,100,100,0,0));
            assert(!oso_ownership_frame(seat,0,0,2,0));
        }
        assert(!oso_ownership_frame(0,100,100,2,0));
        assert(!oso_ownership_frame(5,100,100,2,0));
        cells[26]=128;
        assert(oso_owned_key(cells,840,1));
        assert(!oso_owned_key(cells,841,1));
        cells[26]=256;
        assert(!oso_owned_key(cells,840,1));
        assert(oso_owned_key(cells,841,1));
        assert(!oso_owned_key(NULL,841,1));
        assert(!oso_owned_key(cells,0,1));
        assert(!oso_owned_key(cells,1441,1));
        assert(!oso_owned_key(cells,1440,5));
        cells[44]=0x80000000u;
        assert(oso_owned_key(cells,1440,1));
        cells[0]=0xc0000000u;
        cells[1]=3;
        assert(!oso_owned_key(cells,31,5));
        cells[1]=7;
        assert(oso_owned_key(cells,31,5));
    }
    {
        OsoLumBits before={0x21u,0}, after={0xa1u,0};
        assert(oso_learn_cage("Learn_10:78:Cage:ARG_CageLums"));
        assert(oso_learn_cage("Learn_10:64:Cage:ARG_CageLums"));
        assert(!oso_learn_cage("Learn_10:78:Cage:OLP_Grille"));
        assert(!oso_learn_cage("Learn_20:78:Cage:ARG_CageLums"));
        assert(!oso_learn_cage(NULL));
        for (int rule=1;rule<=8;rule++) {
            int awake=(rule==2 || rule==6);
            assert(!oso_cage_interest(rule,0,0));
            assert(!oso_cage_interest(rule,1,0));
            assert(!oso_cage_interest(rule,16,5));
            for (int seat=1;seat<=4;seat++) {
                assert(oso_cage_interest(rule,0,seat)==awake);
                assert(oso_cage_interest(rule,1u<<(seat-1),0)==(seat>1 && awake));
            }
        }
        assert(oso_cage_grant(78,840,before,after,0,1));
        assert(!oso_cage_grant(64,840,before,after,0,1));
        assert(!oso_cage_grant(78,841,after,(OsoLumBits){0x1a1u,0},1,2));
        assert(oso_cage_grant(64,841,after,(OsoLumBits){0x1a1u,0},1,2));
        assert(oso_cage_grant(78,840,before,after,255,0));
        assert(!oso_cage_grant(78,840,before,after,0,0));
        assert(!oso_cage_grant(78,840,before,after,0,2));
        assert(!oso_cage_grant(78,840,before,before,0,1));
        assert(!oso_cage_grant(78,840,after,after,0,1));
        assert(!oso_cage_grant(78,808,before,after,0,1));
        after.word |= 0x40u;
        assert(!oso_cage_grant(78,840,before,after,0,1));
    }
    /* A synthetic pool starts at 100. Even a matching local address and
     * generator do not establish remote identity after the slot is reused. */
    assert(oso_fixed_world_id(99,100,0));
    assert(!oso_fixed_world_id(-1,100,0));
    assert(!oso_fixed_world_id(99,100,1));
    assert(!oso_fixed_world_id(100,100,0));
    assert(!oso_fixed_world_id(1000000,2000000,0));
    {
        assert(oso_collectible_contact(1,"Lums","Alw_Lums_Model"));
        assert(oso_collectible_contact(1,"Lums","CHR_lums_basic"));
        assert(oso_collectible_contact(1,"Lums","ARG_SerieRouge"));
        assert(oso_collectible_contact(2,"Cage","ARG_CageLums"));
        assert(!oso_collectible_contact(2,"Cage","OLP_Grille"));
        assert(!oso_collectible_contact(2,"Cage","SUN_Grille_Cage"));
        assert(!oso_collectible_contact(2,"Cage","SUN_Tono_Genera"));
        assert(!oso_collectible_contact(1,"Lums","BNT_grappinable"));
        assert(!oso_collectible_contact(1,"Cage","ARG_CageLums"));
        assert(!oso_collectible_contact(2,"Lums","ARG_CageLums"));
        assert(!oso_collectible_contact(2,"Cage",NULL));
        assert(!oso_collectible_model("Lums","ARG_SerieRouge"));
        for (a=0;a<8;++a) for (b=0;b<8;++b) {
            assert(oso_collectible_retired(a,0,b,1,0)==(a==1 && b==2));
            assert(oso_collectible_retired(a,0,b,0,1)==(a==3 && b==2));
            assert(!oso_collectible_retired(a,0,b,0,0));
            assert(!oso_collectible_retired(a,OSO_SCRIPT_ACTION,b,1,0));
        }
        assert(oso_collectible_retired(43,0,10,0,1));
        assert(!oso_collectible_retired(43,0,11,0,1)); /* repeated frame */
    }
    {
        const char *machine="Bast_22:48:Gen_SDZ:SDZ_FX_Bast20";
        const char *ly="Bast_22:45:Gen_Cinematique:OLD_THX";
        const char *door="Morb_20:19:porte:OLD_porte";
        const char *activator="Morb_20:20:Gen_MIC:MIC_ActivateurM";
        const char *fan="Morb_20:15:helice:OLD_helice";
        OsoGuestSwitch signal={930,9,3};
        unsigned panels=0;
        int rule;
        for (rule=0;rule<9;rule++) {
            assert((oso_puzzle_poll(machine,rule,0)==OSO_POLL_MACHINE)==(rule==1 || rule==2));
            assert((oso_puzzle_poll(ly,rule,0)==OSO_POLL_LY)==(rule==6));
            assert((oso_puzzle_poll(door,rule,0)==OSO_POLL_DOOR)==(rule==3));
            assert((oso_puzzle_poll(door,rule,1)==OSO_POLL_DOOR)==(rule==1 || rule==3));
            assert((oso_puzzle_poll(activator,rule,0)==OSO_POLL_ACTIVATOR)==(rule==4));
            assert((oso_puzzle_poll(activator,rule,3)==OSO_POLL_ACTIVATOR)==(rule==1 || rule==4));
            assert(!oso_puzzle_poll("Morb_20:21:Gen_MIC:MIC_ActivateurM",rule,3));
            assert(!oso_puzzle_poll("Morb_20:20:Gen_MIC:Other",rule,3));
            assert(!oso_puzzle_poll("Morb_10:20:Gen_MIC:MIC_ActivateurM",rule,3));
            assert((oso_puzzle_poll(fan,rule,0)==OSO_POLL_FAN)==(rule==1));
            assert((oso_puzzle_poll(fan,rule,1)==OSO_POLL_FAN)==(rule==1));
            assert(!oso_puzzle_poll("Morb_20:14:helice:OLD_helice",rule,1));
            assert(!oso_puzzle_poll("Morb_10:15:helice:OLD_helice",rule,1));
            assert(!oso_puzzle_poll(machine,rule,1) && !oso_puzzle_poll(ly,rule,1));
            assert(!oso_puzzle_poll("Bast_10:48:Gen_SDZ:SDZ_FX_Bast20",rule,0));
            assert(!oso_puzzle_poll("Morb_20:19:porte:Other",rule,0));
            assert(!oso_puzzle_poll(NULL,rule,0));
        }
        /* Retirements in the order from rescue-85gh_pr1. No progress from
         * culling, a duplicate ID, a nearby barrel or a missing panel. */
        assert(!oso_panel_retired(23,10) && !oso_panel_retired(19,14));
        assert(!oso_panel_retired(21,11) && !oso_panel_retired(22,8));
        /* rescue-85gh_pr1. The native controller must observe the
           live panels before the three delayed retirements. No carrier
           seat or camera position is part of the controller's state. */
        for (int step=0;step<7;++step) {
            unsigned live=0;
            live|=oso_panel_observable(23,step>=2 ? 11 : 14,step<2,step==1 ? 3 : 2);
            live|=oso_panel_observable(22,step>=4 ? 11 : 14,step<4,step==3 ? 3 : 2);
            live|=oso_panel_observable(19,step>=6 ? 11 : 14,step<6,step==5 ? 3 : 2);
            assert(oso_poll_confirmed(OSO_POLL_MACHINE,live,0,0,-1,0));
        }
        assert(!oso_panel_observable(19,14,1,1));
        assert(!oso_panel_observable(19,14,1,4));
        assert(!oso_panel_observable(19,14,0,2));
        assert(!oso_panel_observable(19,10,1,3));
        assert(!oso_panel_observable(21,14,1,2));
        assert(!oso_panel_retired(19,14));
        panels|=oso_panel_retired(23,11);
        panels|=oso_panel_retired(22,11);
        panels|=oso_panel_retired(22,11);
        assert(!oso_poll_confirmed(OSO_POLL_MACHINE,panels,0,0,-1,0));
        panels|=oso_panel_retired(19,11);
        assert(oso_poll_confirmed(OSO_POLL_MACHINE,panels,0,0,-1,0));
        assert(!oso_poll_confirmed(OSO_POLL_LY,panels,2,1,-1,0));
        assert(!oso_poll_confirmed(OSO_POLL_LY,panels,3,0,-1,0));
        assert(oso_poll_confirmed(OSO_POLL_LY,0,3,1,-1,0));
        assert(!oso_guest_poll_frame((OsoGuestSwitch){0},0,0,0,"Morb_20"));
        assert(!oso_guest_poll_frame(signal,931,9,3,"Morb_20"));
        assert(!oso_guest_poll_frame(signal,930,10,3,"Morb_20"));
        assert(!oso_guest_poll_frame(signal,930,9,4,"Morb_20"));
        assert(!oso_guest_poll_frame(signal,930,9,3,"Bast_22"));
        assert(!oso_guest_poll_frame(signal,930,9,3,NULL));
        assert(oso_guest_poll_frame(signal,930,9,3,"Morb_20"));
        for (int poll=OSO_POLL_NONE;poll<=OSO_POLL_ACTIVATOR;poll++) {
            int linked=poll==OSO_POLL_DOOR || poll==OSO_POLL_ACTIVATOR;
            assert(!oso_guest_switch_blocked(poll,1,1,6));
            assert(oso_guest_switch_blocked(poll,0,1,6)==linked);
            assert(oso_guest_switch_blocked(poll,1,0,6)==linked);
            assert(oso_guest_switch_blocked(poll,1,-1,6)==linked);
            assert(oso_guest_switch_blocked(poll,1,1,5)==linked);
            assert(oso_guest_switch_blocked(poll,oso_guest_poll_frame(signal,930,10,3,"Morb_20"),1,6)==linked);
        }
        for (a=0;a<256;a++) {
            int live=(a&7u)==2 || (a&7u)==6;
            assert(oso_dormant_switch("Morb_20",28,"interrupteur","OLD_interrupteu",a,1)==live);
            assert(oso_dormant_switch("Morb_20",28,"interrupteur","OLD_interrupteu",a,3)==live);
            assert(oso_dormant_switch("Morb_20",28,"interrupteur","OLD_interrupteu",10,a)==(a==1 || a==3));
            assert(!oso_dormant_switch("Morb_20",27,"interrupteur","OLD_interrupteu",a,3));
            assert(!oso_dormant_switch("Cask_30",28,"interrupteur","OLD_interrupteu",a,3));
            assert(oso_poll_confirmed(OSO_POLL_DOOR,0,0,1,1,a)==(a==6));
            assert(oso_poll_confirmed(OSO_POLL_FAN,0,0,1,1,a)==(a==6));
            assert(oso_poll_confirmed(OSO_POLL_ACTIVATOR,0,0,1,1,a)==(a==6));
        }
        assert(!oso_poll_confirmed(OSO_POLL_DOOR,0,0,1,0,6));
        assert(!oso_poll_confirmed(OSO_POLL_DOOR,0,0,0,1,6));
        assert(!oso_poll_confirmed(OSO_POLL_DOOR,0,0,1,-1,6));
        assert(!oso_poll_confirmed(OSO_POLL_FAN,0,0,0,1,6));
        assert(!oso_poll_confirmed(OSO_POLL_FAN,0,0,1,0,6));
    }
    {
        int barrel=oso_puzzle_kind("Bast_22",21,"tonneau_boum","BNT_TonneauFuse");
        int panel=oso_puzzle_kind("Bast_22",23,"sparadrap_metal","STN_sparadrap_m");
        OsoBarrelContact owner={100,2,UINT64_C(0x100000005),21};
        for (a=1;a<=4;a++) {
            owner.seat=a;
            assert(!oso_barrel_needs_cleanup(&owner,owner.lease,0));
            assert(oso_barrel_needs_cleanup(&owner,0,0));
            assert(oso_barrel_needs_cleanup(&owner,5,0));
            for (b=0;b<16;b++)
                assert(oso_barrel_needs_cleanup(&owner,owner.lease,b)==!!(b&(1u<<(a-1))));
        }
        owner.seat=2;
        assert(!oso_barrel_needs_cleanup(NULL,0,15));
        assert(!oso_barrel_needs_cleanup(&(OsoBarrelContact){0},0,15));
        assert(barrel==OSO_PUZZLE_BARREL && panel==OSO_PUZZLE_PANEL);
        assert(oso_puzzle_kind("Cask_30",23,"tonneau_boum","BNT_TonneauFuse")==barrel);
        assert(oso_puzzle_kind("Bast_22",19,"sparadrap_metal","STN_sparadrap_m")==panel);
        assert(oso_puzzle_kind("Bast_22",22,"sparadrap_metal","STN_sparadrap_m")==panel);
        assert(!oso_puzzle_kind("Cask_10",21,"tonneau_boum","BNT_TonneauFuse"));
        assert(!oso_puzzle_kind("Bast_22",23,"tonneau_boum","BNT_TonneauFuse"));
        assert(!oso_puzzle_kind("Bast_22",65557,"tonneau_boum","BNT_TonneauFuse"));
        assert(!oso_puzzle_kind("Bast_22",23,"sparadrap_metal","Other"));
        assert(!oso_puzzle_kind("Bast_22",23,"Other","STN_sparadrap_m"));
        assert(!oso_barrel_abandoned(&owner,21,4,0,owner.lease,1));
        assert(oso_barrel_abandoned(&owner,21,4,0,0,0)); /* disconnect */
        assert(oso_barrel_abandoned(&owner,21,4,0,owner.lease,0)); /* death */
        assert(oso_barrel_abandoned(&owner,21,4,0,5,1)); /* same seat, new lease */
        assert(!oso_barrel_abandoned(&owner,21,4,1,0,0)); /* throw in progress */
        assert(!oso_barrel_abandoned(&owner,21,6,0,0,0)); /* generator reuse */
        assert(!oso_barrel_abandoned(&owner,23,4,0,0,0));
        owner.lease=0;
        assert(oso_barrel_abandoned(&owner,21,4,0,5,1)); /* owner callback already fired */
        owner.seat=0;
        assert(!oso_barrel_abandoned(&owner,21,4,0,0,0));
        for (a=0;a<256;a++) {
            unsigned state=a&7u;
            assert((oso_puzzle_action(panel,a,0,14)==OSO_PUZZLE_REMOVE)==(state==3));
            assert((oso_puzzle_action(barrel,a,128,14)==OSO_PUZZLE_STORE)==(!state));
            assert((oso_puzzle_action(barrel,a,128,8)==OSO_PUZZLE_REUSE)==(state==6));
            assert(!oso_puzzle_action(barrel,a,128,11)); /* killed locally */
            /* A guest may already be outside the sector at release. */
            assert((oso_puzzle_action(barrel,a,128,10)==OSO_PUZZLE_STORE)==(!state));
            for (b=0;b<256;b++) {
                int expected = !state && b==OSO_RELEASED_FIXED ? OSO_PUZZLE_STORE : OSO_PUZZLE_IGNORE;
                assert(oso_puzzle_action(barrel,a,b,42)==expected);
            }
            assert(!oso_puzzle_action(panel,a,128,14));
            assert(!oso_puzzle_action(OSO_PUZZLE_NONE,a,128,14));
        }
        /* Local cull, confirmed storage, repeated frame, host cull,
         * dispenser reuse and then a new hold from another seat. */
        assert(!oso_puzzle_action(barrel,42,128,42));
        assert(oso_puzzle_action(barrel,40,128,42)==OSO_PUZZLE_STORE);
        assert(!oso_puzzle_action(barrel,40,128,40));
        assert(!oso_puzzle_action(barrel,42,128,40));
        assert(oso_puzzle_action(barrel,46,128,40)==OSO_PUZZLE_REUSE);
        assert(!oso_puzzle_action(barrel,46,64,46));
        for (a=1;a<=4;++a) {
            assert(oso_puzzle_action(barrel,46,a<<4,40)==OSO_PUZZLE_REUSE);
            assert(!oso_puzzle_action(barrel,40,a<<4,46));
        }
        assert(!oso_puzzle_action(barrel,14,0,8));
        assert(!oso_puzzle_action(barrel,8,0,14));
        assert(!oso_puzzle_action(barrel,14,96,8));
        assert(!oso_puzzle_action(barrel,14,17,8));
        assert(oso_puzzle_action(panel,11,0,10)==OSO_PUZZLE_REMOVE);
    }
    for (a=0;a<2;++a) {
        assert(oso_live_pool_child(1,2,&pool[1],&pool[1],&pool[0]));
        assert(!oso_fixed_world_id(101,100,(int)a));
    }
    assert(oso_live_pool_child(1,2,&pool[1],&pool[1],&pool[0]));
    assert(!oso_live_pool_child(1,2,&pool[1],&pool[0],&pool[0]));
    assert(!oso_live_pool_child(1,2,&pool[1],&pool[1],NULL));
    assert(!oso_live_pool_child(2,2,&pool[1],&pool[1],&pool[0]));
    for (a=0;a<=4;++a) for (button=-1;button<=1;++button)
        for (dialogue=-1;dialogue<=1;++dialogue) {
            int bits = oso_interaction_bits(button,dialogue,a);
            assert((unsigned)(bits >> 4) == a);
            assert(oso_interaction_valid((unsigned)bits) == (bits != 0));
            assert(((bits & 1) ? ((bits >> 1)&1) : -1) == button);
            assert(((bits & 4) ? ((bits >> 3)&1) : -1) == dialogue);
        }
    {
        OsoModuleHold hold = {231,23,17};
        OsoBarrelContact contact = {211,2,17,23};
        OsoCarried carried = {{0}};
        assert(oso_fixed_barrel("Bast_22:21:tonneau_boum:BNT_TonneauFuse",0));
        assert(oso_fixed_barrel("Cask_30:23:tonneau_boum:BNT_TonneauFuse",1));
        assert(!oso_fixed_barrel("Cask_30:23:tonneau_boum:BNT_TonneauFuse",0));
        assert(!oso_fixed_barrel("Cask_10:42:tonneau_boum:BNT_TonneauFuse",1));
        assert(!oso_fixed_barrel("Bast_21:21:tonneau_boum:BNT_TonneauFuse",1));
        assert(!oso_fixed_barrel("Bast_22:20:tonneau_boum:BNT_TonneauFuse",1));
        assert(!oso_fixed_barrel("Bast_22:21:other:BNT_TonneauFuse",1));
        assert(!oso_fixed_barrel("Bast_22:21:tonneau_boum:BNT_TonneauFuseX",1));
        assert(!oso_fixed_barrel(NULL,1));
        for (a=0;a<9;++a) for (b=0;b<9;++b) {
            int phase = oso_barrel_pose((int)a,(int)b);
            assert((phase==4) == (a==4 && b==2));
            assert((phase==6) == (a==6 && (b==5 || b==6)));
            assert(!phase || phase==4 || phase==6);
        }
        assert(oso_barrel_held(&hold,23,232,17));
        assert(!oso_barrel_held(&hold,21,232,17));
        assert(!oso_barrel_held(&hold,23,232,18));
        assert(!oso_barrel_held(&hold,23,233,17));
        assert(!oso_barrel_held(&hold,0,233,0));
        assert(oso_barrel_pin(&contact,231,17,0,23)==2);
        assert(oso_barrel_pin(&contact,231,17,1,23)==2);
        assert(!oso_barrel_pin(&contact,231,17,0,21));
        assert(!oso_barrel_pin(&contact,231,18,0,23));
        assert(!oso_barrel_pin(&contact,231,0,0,23));
        assert(!oso_barrel_pin(&contact,231,17,2,23));
        assert(!oso_barrel_pin(&contact,210,17,0,23));
        assert(!oso_barrel_pin(&contact,272,17,0,23));
        contact.id=21;
        assert(oso_barrel_pin(&contact,231,17,0,21)==2);
        contact.seat=5;
        assert(!oso_barrel_pin(&contact,231,17,0,21));
        assert(oso_module_item("tonneau_boum","BNT_TonneauFuse"));
        assert(!oso_module_item("tonneau","BNT_TonneauFuse"));
        assert(!oso_module_item("tonneau_boum","BNT_Tonneau"));
        assert(oso_module_item_at(&hold,231,17,0)==23);
        assert(!oso_module_item_at(&hold,231,18,0));
        assert(!oso_module_item_at(&hold,231,0,0));
        assert(!oso_module_item_at(&hold,230,17,1));
        assert(oso_module_item_at(&hold,232,17,1)==23);
        assert(!oso_module_item_at(&hold,232,17,0));
        assert(!oso_module_item_at(&hold,233,17,1));
        assert(!oso_carry_status(&carried,1,0));
        assert(!oso_carry_status(&carried,1,3));
        assert(oso_carry_status(&carried,1,0) == OSO_RELEASED_FIXED);
        assert(!oso_carry_status(&carried,2,0));
        assert(!oso_carry_status(&carried,1,4));
        assert(!oso_carry_status(&carried,65536,2));
        assert(oso_carry_status(&carried,65536,0) == OSO_RELEASED_FIXED);
        assert(!oso_carry_status(&carried,65537,1));
        assert(!oso_carry_status(&carried,65537,0));
        assert(oso_interaction_valid(OSO_RELEASED_FIXED | 15));
        assert(!oso_interaction_valid(OSO_RELEASED_FIXED | 16));
        assert(!oso_interaction_valid(OSO_RELEASED_FIXED | 2));
        memset(&carried,0,sizeof carried);
        assert(!oso_carry_status(&carried,1,0));
    }
    assert(!oso_interaction_valid(2));
    assert(!oso_interaction_valid(8));
    assert(!oso_interaction_valid(80));
    assert(oso_interaction_valid(OSO_SCRIPT_ACTION | 15));
    assert(oso_script_action_tag(1,8));
    assert(oso_script_action_tag(2,14));
    assert(!oso_script_action_tag(0,6));
    assert(!oso_script_action_tag(1,2));
    assert(!oso_script_action_tag(2,2));
    assert(!oso_script_action_tag(1,1));
    assert(!oso_script_action_tag(2,7));
    assert(!oso_script_action_tag(2,0));
    assert(oso_interaction_bits(1,1,5) == -1);
    for (a=1; a<=4; ++a) {
        unsigned after_death = 15u ^ (1u << (a-1));
        assert(oso_link_allowed(15, a, 0, a, 0));
        assert(oso_link_allowed(15, a, a, 0, 0));
        assert(!oso_link_allowed(after_death, a, 0, a, 0));
        assert(oso_link_allowed(after_death, a, a, 0, 0));
        assert(oso_link_allowed(15, 0, 0, 0, a));
        for (b=1; b<=4; ++b) {
            if (a == b) continue;
            assert(!oso_link_allowed(15, b, a, b, 0));
            assert(!oso_link_allowed(15, 0, a, b, 0));
            assert(!oso_link_allowed(15, b, a, 0, 0));
            assert(!oso_link_allowed(15, a, 0, b, 0));
            assert(oso_link_allowed(after_death, b, a, b, 0));
            assert(oso_link_allowed(15, b, 0, 0, b));
        }
    }
    assert(!oso_link_allowed(15, 5, 0, 1, 0));
    {
        const char *label="Morb_20:28:interrupteur:OLD_interrupteu";
        unsigned long mask=0x08000000ul, initial=34881ul, activated=134252609ul;
        assert(oso_switch_linked(label,6) && !oso_switch_linked(label,5));
        assert(!oso_switch_linked("Morb_20:27:interrupteur:OLD_interrupteu",6));
        assert(oso_switch_report(0,initial,mask)==0);
        assert(oso_switch_report(1,initial,mask)==-1 && oso_switch_report(0,activated,mask)==-1);
        assert(oso_switch_report(1,activated,mask)==1);
        assert(oso_switch_signal(1,initial,mask)==activated);
        assert(oso_switch_signal(1,activated,mask)==activated);
        assert(oso_switch_signal(0,activated,mask)==initial);
        assert(oso_switch_signal(-1,activated,mask)==activated);
        assert(oso_switch_signal(0,oso_switch_signal(1,32,mask),mask)==32);
        assert(oso_switch_index(NULL,label)==6);
        assert(oso_switch_index("Other:4:A:B:2",label)==6);
        assert(oso_switch_index("Morb_20:28:interrupteur:OLD_interrupteu:6",label)==6);
        assert(oso_switch_index("Morb_20:28:interrupteur:OLD_interrupteu:5",label)==-1);
        assert(oso_switch_index("Morb_20:28:interrupteur:OLD_interrupteu:bad",label)==-1);
        assert(oso_switch_index(NULL,"Morb_20:27:interrupteur:OLD_interrupteu")==-1);
        assert(oso_switch_index(NULL,"Morb_20:28:interrupteur:Other")==-1);
        assert(oso_switch_index(NULL,"Other:28:interrupteur:OLD_interrupteu")==-1);
        assert(oso_switch_index("Other:4:A:B:2","Other:4:A:B")==2);
    }
    assert(oso_binding_matches("M:1:A:B,M:2:C:D,M:3:E:F", "M:2:C:D"));
    assert(!oso_binding_matches("M:1:A:B", "M:1:A"));
    assert(!oso_binding_matches("M:1:A:B", "M:11:A:B"));
    assert(!oso_binding_matches(NULL, "M:1:A:B"));
    assert(oso_binding_index("M:1:A:B:0,M:2:C:D:255","M:1:A:B") == 0);
    assert(oso_binding_index("M:1:A:B:0,M:2:C:D:255","M:2:C:D") == 255);
    assert(oso_binding_index("M:1:A:B:0,M:1:A:B:1","M:1:A:B") == -1);
    assert(oso_binding_index("M:2:256","M:2") == -1);
    assert(oso_binding_index("M:2:-1","M:2") == -1);
    assert(oso_binding_index("M:2:5x","M:2") == -1);
    assert(oso_binding_index("M:2:5","M:22") == -1);
    assert(oso_credit_load(&credit,0,0,-1,NULL,0));
    assert(oso_credit_add(&credit,9,1));
    assert(!oso_credit_add(&credit,9,1));
    assert(!oso_credit_delta_for(&credit,1,1,1,1,9,8,10));
    assert(!oso_credit_delta_for(&credit,1,1,1,1,10,8,10));
    assert(!oso_credit_delta_for(&credit,1,1,0,1,10,9,10));
    assert(oso_credit_delta_for(&credit,1,1,1,1,10,9,10));
    assert(!oso_credit_delta_for(&credit,1,1,1,1,10,9,10));
    assert(credit.yellow == 1);
    assert(oso_credit_delta_for(&credit,1,1,1,1,9,8,10));
    assert(credit.yellow == 2);
    return 0;
}
