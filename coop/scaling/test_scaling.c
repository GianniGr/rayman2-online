#include "oso_scale_types.h"
#include "oso_scale_policy.h"
#include <stdio.h>
#define CHECK(x) do { ++tests; if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1; } } while (0)
int main(void)
{
    unsigned tests=0,base,hp,party,i;
    OsoScaleState s={0};
    CHECK(oso_scale_party(0)==1 && oso_scale_party(8)==1);
    CHECK(oso_scale_party(9)==2 && oso_scale_party(14)==3 && oso_scale_party(15)==4);
    CHECK(!oso_scale_party(16));
    CHECK(oso_scaled_limit(3,1,3)==3);
    CHECK(oso_scaled_limit(3,2,3)==5);
    CHECK(oso_scaled_limit(3,3,3)==6);
    CHECK(oso_scaled_limit(3,4,3)==8);
    CHECK(oso_scaled_limit(155,4,255)==255);
    CHECK(oso_scaled_limit(0,4,0)==0);
    CHECK(oso_scaled_limit(200,0,0)==0);
    CHECK(oso_scaled_limit(3,5,0)==0);
    CHECK(oso_scaled_ceiling(3,8)==8);
    CHECK(oso_scaled_ceiling(3,3)==3);
    CHECK(oso_scaled_ceiling(0,8)==0);
    CHECK(oso_scaled_ceiling(255,8)==255);
    CHECK(oso_scaled_ceiling(20,8)==20);
    CHECK(!oso_scale_step(&s,2,0,3,3));
    CHECK(!oso_scale_step(&s,2,5,3,3));
    CHECK(!oso_scale_step(&s,2,3,0,3));
    CHECK(oso_scale_step(&s,2,3,3,3) && s.previous_hp==5);
    CHECK(!oso_scale_step(&s,2,2,5,3));
    for (i=0;i<1000;++i) {
        CHECK(oso_scale_step(&s,1,2,5,3) && s.previous_hp==1 && s.previous_max==3);
        CHECK(oso_scale_step(&s,2,1,3,3) && s.previous_hp==2 && s.previous_max==5);
    }
    CHECK(oso_scale_step(&s,2,6,6,6) && s.base==6 && s.previous_max==9);
    CHECK(!oso_scale_step(&s,4,0,9,6));
    CHECK(!oso_scale_valid_replica(3,3,1,7));
    CHECK(!oso_scale_valid_replica(3,3,-1,5));
    CHECK(!oso_scale_valid_replica(3,3,6,5));
    CHECK(!oso_scale_valid_replica(3,3,4,256));
    CHECK(oso_scale_type("Water_10",85,"crab","MIC_Krab")==1);
    CHECK(oso_scale_type("Morb_00",43,"piranha","MIC_PiranhaSaut")==1);
    CHECK(oso_scale_type("Water_20",22,"garde_tfeu","STN_ouodeugwod")==2);
    CHECK(oso_scale_type("Water_20",23,"garde_tfeu","STN_ouodeugwod")==0);
    CHECK(oso_scale_type("Water_10",22,"garde_tfeu","STN_ouodeugwod")==0);
    CHECK(oso_scale_type("Vulca_20",40,"jano","OLD_jano_boss")==2);
    CHECK(oso_scale_type("Plum_20",72,"araignee","ARG_Araignee")==2);
    CHECK(oso_scale_type("Plum_20",29,"araignee","ARG_Araignee")==1);
    CHECK(oso_scale_type("Mapmonde",1,"pirate_sbire","YAM_SbireMM")==0);
    CHECK(oso_scale_type("Morb_20",15,"Clark","SUN_Clarky")==2);
    CHECK(oso_scale_type("Morb_00",15,"Clark","SUN_Clarky")==0);
    CHECK(oso_scale_type("Water_10",43,"Lums","Alw_Lums_Model")==0);
    CHECK(oso_scale_type("Water_10",73,"Cage","ARG_CageLums")==0);
    CHECK(oso_scale_type("Boat01",65537,"projectiles","Alw_Projectile_")==0);
    CHECK(oso_scale_type("Whale_05",1,"piranha","MIC_PiranhaGobe")==1);
    CHECK(oso_scale_type("Whale_10",2,"piranha","MIC_PiranhaGobe")==1);
    CHECK(!oso_scale_type("Mapmonde",2,"piranha","MIC_PiranhaGobe"));
    CHECK(oso_scale_type("Ski_10",8,"piranhapeti","MIC_PtiPiranhaS")==1);
    CHECK(!oso_scale_type("Ski_10",8,"piranhapeti","MIC_BancDePiran"));
    CHECK(oso_enemy_permissions("Ski_10",9,"piranha","MIC_PiranhaHain")==
          (OSO_POSE|OSO_AIM));
    CHECK(oso_enemy_permissions("Helic_30",13,"garde_tfeu","STN_fayagwod")==
          (OSO_POSE|OSO_AIM|OSO_SPATIAL_ONLY|OSO_BOSS_ACTOR));
    CHECK(oso_enemy_permissions("Water_20",22,"garde_tfeu","STN_ouodeugwod")==
          (OSO_POSE|OSO_AIM|OSO_SPATIAL_ONLY|OSO_BOSS_ACTOR));
    CHECK(!oso_enemy_permissions("Water_20",13,"garde_tfeu","STN_fayagwod"));
    CHECK(!oso_enemy_permissions("Helic_30",14,"garde_tfeu","STN_fayagwod"));
    CHECK(oso_enemy_permissions("Vulca_20",40,"jano","OLD_jano_boss")==(OSO_POSE|OSO_BOSS_ACTOR));
    CHECK(oso_enemy_permissions("Plum_20",72,"araignee","ARG_Araignee")==(OSO_POSE|OSO_BOSS_ACTOR));
    CHECK(!oso_enemy_permissions("Vulca_20",41,"jano","OLD_jano_boss"));
    CHECK(oso_enemy_permissions("Morb_20",15,"Clark","SUN_Clarky")==
          (OSO_POSE|OSO_AIM|OSO_SPATIAL_ONLY|OSO_BOSS_ACTOR));
    CHECK(!oso_enemy_permissions("Morb_00",15,"Clark","SUN_Clarky"));
    CHECK(oso_script_max("Water_10",23,"pirate_sbire","FRH_sbire_gnak")==6);
    CHECK(!oso_script_max("Water_10",24,"pirate_sbire","FRH_sbire_gnak"));
    CHECK(!oso_script_max("Water_10",23,"pirate_sbire","MIC_SbireNinja"));
    CHECK(oso_script_max("Helic_30",13,"garde_tfeu","STN_fayagwod")==30);
    CHECK(oso_script_max("Morb_20",15,"Clark","SUN_Clarky")==30);
    CHECK(!oso_script_max("Water_20",22,"garde_tfeu","STN_ouodeugwod"));
    CHECK(oso_script_max("Earth_10",71,"pirate_sbire","OLD_SBIRE_alarm")==6);
    CHECK(!oso_script_max("Earth_10",18,"pirate_sbire","OLD_SBIRE_alarm"));
    CHECK(oso_enemy_permissions("Rhop_10",19,"Rhop","SUN_Rhop_MK1")==(OSO_POSE|OSO_BOSS_ACTOR));
    CHECK(!oso_enemy_permissions("Rhop_10",20,"Rhop","SUN_Rhop_MK1"));
    CHECK(oso_scale_type("Rhop_10",19,"Rhop","SUN_Rhop_MK1")==2);
    CHECK(oso_script_max("Rhop_10",19,"Rhop","SUN_Rhop_MK1")==24);
    CHECK(!oso_script_max("Rhop_10",20,"Rhop","SUN_Rhop_MK1"));
    CHECK(!oso_script_max("Rhop_10",19,"Rhop_Cine","SUN_Rhop_MK1"));
    CHECK(!oso_enemy_permissions("Bast_10",12,"pirate_sbire","OLD_SBIRE_alarm"));
    CHECK(oso_enemy_permissions("Water_10",1,"crab","MIC_Krab") & OSO_PROXY_AI);
    CHECK(!oso_scaled_limit(256,4,255));
    CHECK(!oso_scale_valid_replica(256,255,1,255));
    CHECK(!oso_scale_step(&s,4,1,256,255));
    /* Identical byte ceilings across three tiers must not erase damage. */
    memset(&s,0,sizeof s);
    CHECK(oso_scale_step(&s,4,180,180,180) && s.previous_max==255);
    CHECK(!oso_scale_step(&s,3,121,255,180));
    CHECK(!oso_scale_step(&s,2,121,255,180));
    CHECK(oso_scale_step(&s,1,121,255,180) && s.previous_hp==85);
    CHECK(oso_scale_step(&s,4,85,180,180) && s.previous_hp==121);
    CHECK(!oso_scale_step(&s,4,1,255,180));
    CHECK(oso_scale_step(&s,1,1,255,180) && s.previous_hp==1);
    CHECK(!oso_scale_step(&s,4,0,180,180) && !s.previous_hp);
    for(base=1;base<=255;++base) for(hp=1;hp<=base;++hp) {
        memset(&s,0,sizeof s);
        CHECK(!oso_scale_step(&s,1,hp,base,base));
        for(party=2;party<=4;++party) {
            unsigned cap=oso_scaled_limit(base,party,base);
            unsigned expected=(hp*cap+base/2u)/base;
            oso_scale_step(&s,party,s.previous_hp,s.previous_max,base);
            CHECK(s.base==base && s.previous_hp==expected && s.previous_max==cap);
            CHECK(oso_scale_valid_replica(base,base,(int)expected,(int)cap));
            CHECK(!oso_scale_step(&s,party,s.previous_hp,s.previous_max,base));
        }
        oso_scale_step(&s,1,s.previous_hp,s.previous_max,base);
        CHECK(s.previous_hp==hp && s.previous_max==base);
    }
    printf("%u assertions passed over all living byte HP fractions.\n",tests);
    return 0;
}
