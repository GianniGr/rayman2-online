#define main director_main
#include "test_director.c"
#undef main
static HIE_tdstSuperObject intro,decoy;
static void edge(HIE_tdstSuperObject *so,int from,int to)
{
    static AI_tdstComport states[9];
    AI_tdstScriptAI table={states,9},*ptr=&table;
    AI_tdstIntelligence ai={&ptr,states+to-1};
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_director_change(so,0,&ai,states+from-1);
}
int main(void)
{
    FILE *f=fopen("reviewed.rules","r");
    assert(f && sizeof(void *)==4);
    oso_count=oso_read_rules(f);
    assert(oso_count>=8);
    fclose(f);
    oso_ready=1;
    strcpy(g_stEngineStructure.szLevelName,"Bast_09");
    controller=(Std){18,14,17};
    edge(&intro,1,6);
    edge(&intro,6,4);
    assert(oso_shared_prompt() && oso_shared.phase==4);
    edge(&intro,4,8);
    edge(&intro,8,2);
    assert(scene && oso_scene_destination && oso_reviewed_exit("Bast_10")==5);
    oso_director_reset();
    assert(!scene && !oso_shared_prompt());
    strcpy(g_stEngineStructure.szLevelName,"Jail_20");
    controller=(Std){14,8,14}; /* fixture's Gen_Cinematique family label */
    hero_locked=1;
    edge(&intro,6,4);
    assert(oso_shared_prompt() && oso_movie_actor==15);
    edge(&decoy,4,8);
    assert(oso_shared.phase==4 && scene);
    edge(&intro,4,8);
    assert(oso_shared_prompt() && scene && oso_shared.phase==8);
    edge(&intro,8,2);
    assert(!oso_shared_prompt() && !scene && !oso_movie_actor);
    hero_locked=0;
    for (int i=0;i<oso_count;++i) {
        OsoRule *r=oso_rules+i;
        if (strcmp(r->event,"SCENE") || !oso_reviewed_intro(r)) continue;
        strcpy(g_stEngineStructure.szLevelName,r->level);
        controller=(Std){r->actor-1,r->family,r->model};
        for (int via=0;via<4;via++) {
            oso_director_reset();
            edge(&intro,1,6);
            unsigned long t=scene;
            assert(t && oso_cut_group==r->group && oso_shared_prompt()==t);
            edge(&intro,6,4);
            assert(oso_shared.phase==4);
            edge(&decoy,4,2);
            assert(scene==t && oso_shared.phase==4);
            if (via==0) edge(&intro,4,2);
            if (via==1) {
                edge(&intro,4,8);
                assert(scene==t && oso_shared.phase==8);
                edge(&decoy,8,2);
                assert(scene==t);
                edge(&intro,8,2);
            }
            if (via==2) edge(&intro,8,2);
            if (via==3) edge(&decoy,4,8);
            if (via<2) assert(!scene && !oso_cut && !oso_shared_prompt() && !oso_control_sequence());
            else assert(scene==t);
            oso_director_reset();
            assert(!scene && !oso_shared_prompt());
        }
        printf("PASS %s #%ld normal and skip handback, mismatched actor, missing edge and teardown\n",r->level,r->actor);
    }
    return 0;
}
