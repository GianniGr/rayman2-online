/* Host handoff fixture. The test runner supplies a private working directory. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#define __cdecl
#define _stricmp strcmp
#endif
#define GAM_C_MAX_NAME_LEVEL 30
typedef int ACP_tdxBool;
enum { E_EM_ModePlaying = 1 };
typedef struct {
    char szLevelName[30], szNextLevelName[30];
    int eEngineMode;
    unsigned char ucPreviousLevel, ucExitIdToQuitPrevLevel, ucLevelGlobalCounter;
    long lSubMapNumber;
} GAM_tdstEngineStructure;
static GAM_tdstEngineStructure g_stEngineStructure = {"Sample","Next$4$65535",1,1,2,3,7};
static int gs_bRequested=1, gs_iNbLevel=1, gs_lFrames=100;
static const char gs_szLevel[]="Sample";
static unsigned dead, active=10;
static unsigned long finale;
static unsigned long scene;
static unsigned long page, movie;
unsigned long oso_rescue_prompt(void) { return movie; }
unsigned long oso_tutorial_scene(void) { return page; }
static const char *entry, *last, *credits;
static long caller;
static int departures;
static const char *env(const char *key)
{
    if (!strcmp(key,"OSO_DIR")) return ".";
    if (!strcmp(key,"OSO_ENTRY")) return entry;
    if (!strcmp(key,"OSO_CREDITS_ENTRY")) return credits;
    if (!strcmp(key,"OSO_TICK_BASE")) return "11";
    if (!strcmp(key,"OSO_TEST_LEVEL_NEXT")) return NULL;
    if (!strcmp(key,"OSO_TEST_LEVEL_AT")) return "970";
    return "1";
}
#define getenv env
static int oso_seat(void) { return 0; }
static int REGRESS_fn_bActive(void) { return 1; }
static FILE *oso_open(const char *name,const char *mode) { return fopen(name+1,mode); }
unsigned oso_active_roster(void) { return active; }
unsigned oso_campaign_deaths(void) { return dead; }
unsigned long oso_scene_id(void) { return scene; }
static unsigned long owners[4]={100,101,102,103};
unsigned long oso_owner_id(unsigned i) { return owners[i]; }
unsigned long oso_campaign_final_group(void) { return finale; }
unsigned long oso_reviewed_exit(const char *target) { (void)target; return 0; }
static unsigned long paired;
void oso_razor_pair(unsigned long tick,unsigned long skipped) { paired=tick; (void)skipped; }
void oso_ri_pair(unsigned long tick,unsigned long skipped) { assert(paired==tick); (void)skipped; }
void oso_temple_fight_flush(unsigned long tick,unsigned long skipped) { assert(paired==tick); (void)skipped; }
int oso_razor_exit(unsigned long tick,const char *target,int forced,unsigned long group,unsigned long skipped)
{
    FILE *f=fopen("transition.txt","rt");
    assert(f && paired==tick && tick==11 && !strcmp(target,"Next") && !forced && !group);
    fclose(f);
    (void)skipped;
    return 0; /* A missing observer receipt must never veto a normal transfer. */
}
int oso_credits_movie(const char *from, unsigned long group)
{ return group==4 && !strcmp(from,"Prior"); }
long oso_credits_controller(void) { return caller; }
void oso_cancel_finale(void) { finale = 0; }
void oso_campaign_boundary(const char *event,unsigned long tick,const char *map,unsigned long group)
{
    assert(tick && *map && (group == finale || (caller && group==4 && !strcmp(event,"FINALE"))));
    last=event;
}
void __cdecl GAM_fn_vAskToChangeLevel(char *name, ACP_tdxBool save) { assert(0); }
int oso_cp_departure(const char *map,unsigned long tick)
{
    assert(!strcmp(map,"Next") && tick==11);
    ++departures;
    return 1;
}
#include "oso_campaign.h"

static int try_skip(const char *text)
{
    FILE *f=fopen("skip.txt","wb");
    assert(f && fputs(text,f)>=0);
    fclose(f);
    return oso_campaign_skip();
}

int main(void)
{
    unsigned map, slot;
    char next[30]="Next", line[64];
    FILE *f;
    const char *names[] = {"transition-entry.txt","transition.tmp","transition.txt",
                           "wipe.txt","campaign-complete.txt","campaign-complete.tmp",
                           "skip.txt","skip-applied.txt","exit-proof.txt","credits-dismissed.txt"};
    unsigned i;
    for (i=0;i<sizeof names/sizeof names[0];++i)
        if ((f=fopen(names[i],"rb")) != NULL) { fclose(f); return 1; }
    assert(!oso_campaign_publish()); /* menu startup */
    assert(!oso_campaign_suffix("Next",&map,&slot));
    assert(oso_campaign_suffix("Next$3",&map,&slot)==1 && map==3 && !slot);
    assert(oso_campaign_suffix("Next$1$65536",&map,&slot)<0);
    assert(oso_campaign_suffix("Next$1$2$3",&map,&slot)<0);
    g_stEngineStructure.lSubMapNumber=0;
    assert(oso_campaign_suffix("Next$7$8",&map,&slot)==1 && !map && slot==8);
    entry="1 2 3";
    oso_campaign_entry(next);
    assert(!strcmp(next,"Next"));
    entry="1 2 3 4 65535";
    oso_campaign_entry(next);
    assert(!strcmp(next,"Next$4$65535") && g_stEngineStructure.lSubMapNumber);
    oso_campaign_entry(NULL);
    dead=2;
    scene=0xa1000002ul;
    oso_campaign_step(1);
    page=scene;
    assert(!oso_campaign_page_vote(2));
    assert(try_skip("1 2701131778 Sample 10 100 101 0 103\n")); /* inactive reserved ID */
    assert(oso_campaign_page_vote(scene));
    page=0;
    assert(!oso_campaign_page_vote(scene));
    owners[0]=110;
    assert(oso_campaign_skip()); /* no change to voting seats */
    owners[3]=203;
    assert(!oso_campaign_skip()); /* replacement between sampling and input */
    oso_campaign_step(2);
    assert(!oso_skip_pressed && !oso_campaign_skip());
    owners[3]=103;
    oso_campaign_step(3);
    assert(!oso_campaign_skip()); /* original audience, old decision */
    assert(try_skip("2 2701131778 Sample 10 0 101 0 103\n"));
    active=8;
    oso_campaign_step(4);
    assert(!oso_skip_pressed && !oso_campaign_skip());
    assert(try_skip("4 2701131778 Sample 8 0 101 0 103\n"));
    active=10;
    scene=4;
    oso_campaign_step(5);
    assert(!try_skip("5 4 Wrong 10 0 101 0 103\n"));
    assert(!try_skip("4 4 Sample 10 0 101 0 103\n"));
    assert(!try_skip("6 4 Sample 10 0 101 0 103\n"));
    assert(!try_skip("5 3 Sample 10 0 101 0 103\n"));
    assert(!try_skip("5 4 Sample 8 0 0 0 103\n"));
    assert(!try_skip("5 4 Sample 10 0 101 0 102\n"));
    assert(!try_skip("5 4 Sample 10 0 101 0 103\n1\n"));
    assert(try_skip("5 4 Sample 10 0 101 0 103\n"));
    oso_campaign_step(9);
    assert(oso_campaign_skip());
    oso_campaign_step(10);
    assert(!oso_campaign_skip());
    page=scene;
    assert(!oso_campaign_page_vote(scene));
    movie=scene;
    assert(oso_campaign_page_vote(scene) && !oso_campaign_skip());
    owners[3]++;
    assert(!oso_campaign_page_vote(scene));
    owners[3]--;
    assert(!try_skip("5 4 Wrong 10 0 101 0 103\n") && !oso_campaign_page_vote(scene));
    movie=page=0;
    scene=0;
    assert(!oso_campaign_skip());
    remove("skip.txt");
    remove("skip-applied.txt");
    oso_campaign_step(11);
    assert(oso_campaign_publish() && departures==1 && !strcmp(last,"EXIT"));
    f=fopen("transition-entry.txt","rt");
    assert(f && fgets(line,sizeof line,f) && !strcmp(line,"11 1 2 3 4 65535\n"));
    fclose(f);
    remove("transition.txt");
    remove("transition-entry.txt");
    f=fopen("exit-proof.txt","rt");
    assert(f && fgets(line,sizeof line,f) && !strcmp(line,"11 Sample Next 0\n"));
    fclose(f);
    remove("exit-proof.txt");
    strcpy(g_stEngineStructure.szNextLevelName,"Menu");
    scene=12;
    credits="10 Prior Sample 4 1";
    oso_campaign_step(12);
    assert(!oso_credits_group && !oso_campaign_publish());
    credits="11 Wrong Sample 4 1";
    oso_campaign_credits();
    assert(!oso_credits_group);
    credits="11 Prior Sample 4 0";
    oso_campaign_credits();
    caller=15;
    assert(oso_credits_group==4 && !oso_credits_earned && !oso_campaign_publish());
    assert(try_skip("12 12 Sample 10 0 101 0 103\n"));
    owners[3]=203;
    assert(!oso_campaign_publish()); /* old vote cannot dismiss for a new owner */
    assert(!fopen("credits-dismissed.txt","rt"));
    owners[3]=103;
    caller=0;
    assert(!oso_campaign_publish());
    caller=15;
    assert(oso_campaign_publish() && !strcmp(last,"DISMISS"));
    assert(!fopen("campaign-complete.txt","rt"));
    f=fopen("credits-dismissed.txt","rt");
    assert(f && fgets(line,sizeof line,f) && !strcmp(line,"12 Sample 4\n"));
    fclose(f);
    remove("credits-dismissed.txt");
    credits="11 Prior Sample 4 1";
    oso_campaign_credits();
    assert(oso_credits_earned && oso_campaign_publish() && !strcmp(last,"FINALE"));
    assert(!remove("credits-dismissed.txt") && !remove("campaign-complete.txt"));
    remove("skip.txt");
    remove("skip-applied.txt");
    scene=0;
    caller=0;
    strcpy(g_stEngineStructure.szNextLevelName,"Next");
    dead=10;
    finale=42;
    g_stEngineStructure.eEngineMode=2;
    oso_campaign_step(12);
    assert(!finale && oso_campaign_publish() && oso_wipe_sent && !gs_lFrames);
    assert(departures==1 && !strcmp(last,"WIPE") && !oso_finale_sent);
    f=fopen("wipe.txt","rt");
    assert(f && fgets(line,sizeof line,f) && !strcmp(line,"12\n"));
    fclose(f);
    remove("wipe.txt");
    oso_wipe_sent=0;
    gs_lFrames=100;
    active=0;
    assert(oso_campaign_publish() && !oso_wipe_sent && departures==1);
    active=10;
    dead=0;
    finale=42;
    oso_campaign_step(13);
    assert(oso_finale_sent && !strcmp(last,"FINALE") && !gs_lFrames);
    assert(oso_campaign_publish() && departures==1);
    remove("campaign-complete.txt");
    return 0;
}
