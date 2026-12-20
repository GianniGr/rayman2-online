/* Included in regress.c via oso.h. The dedicated host publishes the final
   world tick, then hands a committed map change back to its supervisor. */
#ifndef OSO_CAMPAIGN_H
#define OSO_CAMPAIGN_H

extern void __cdecl GAM_fn_vAskToChangeLevel(char *name, ACP_tdxBool autosave);
extern unsigned oso_active_roster(void);
extern unsigned oso_campaign_deaths(void);
extern unsigned long oso_scene_id(void);
extern unsigned long oso_tutorial_scene(void);
extern unsigned long oso_rescue_prompt(void);
extern unsigned long oso_owner_id(unsigned);
extern void oso_campaign_boundary(const char *, unsigned long, const char *, unsigned long);
extern unsigned long oso_campaign_final_group(void);
extern void oso_cancel_finale(void);
extern unsigned long oso_reviewed_exit(const char *);
extern void oso_razor_pair(unsigned long,unsigned long);
extern void oso_ri_pair(unsigned long,unsigned long);
extern void oso_temple_fight_flush(unsigned long,unsigned long);
extern void oso_temple_fight_sample(unsigned long,unsigned,unsigned long,unsigned long);
extern int oso_razor_exit(unsigned long,const char *,int,unsigned long,unsigned long);
extern int oso_credits_movie(const char *, unsigned long);
extern long oso_credits_controller(void);
extern int oso_cp_departure(const char *, unsigned long);
static unsigned long oso_last_campaign_tick;
static int oso_finale_sent, oso_wipe_sent, oso_forced_exit;
static unsigned long oso_skip_scene, oso_skip_first, oso_skip_pressed;
static unsigned long oso_skip_decision, oso_skip_floor, oso_skip_owners[4];
static unsigned long oso_skip_sockets[4];
static int oso_controller_eligible;
static unsigned oso_skip_audience;
static unsigned long oso_credits_group;
static int oso_credits_earned;

/* During ModeChangeLevel the life adapter's playing-mode test no longer
   applies. Check the last committed roster too, including sparse parties. */
static int oso_campaign_no_survivor(void)
{
    unsigned active = oso_active_roster() & 15u;
    return !active || !(active & ~oso_campaign_deaths());
}

static void oso_campaign_wipe(unsigned long tick)
{
    FILE *signal;
    int ok;
    if (oso_wipe_sent) return;
    oso_cancel_finale();
#ifdef RAYMAN2_REGRESS
    { extern void oso_wipe_publish(unsigned long); oso_wipe_publish(tick); }
#endif
    signal = oso_open("/wipe.txt","wt");
    if (!signal) exit(EXIT_FAILURE);
    ok = fprintf(signal,"%lu\n",tick) > 0;
    if (fclose(signal) || !ok) exit(EXIT_FAILURE);
    oso_wipe_sent = 1;
    oso_campaign_boundary("WIPE",tick,g_stEngineStructure.szLevelName,0);
    gs_lFrames = 0;
}

static int oso_campaign_enabled(void)
{
    const char *enabled = getenv("OSO_CAMPAIGN"), *dir = getenv("OSO_DIR");
    return enabled && !strcmp(enabled, "1") && dir && *dir && REGRESS_fn_bActive()
           && !oso_seat() && gs_iNbLevel == 1;
}

/* A reconnect may replace a voter without changing the mask. Only the
   active audience votes. The relay can retain IDs for reserved seats. */
static int oso_same_audience(void)
{
    unsigned i;
    if (oso_skip_audience!=(oso_active_roster()&15u)) return 0;
    for (i=0;i<4;i++) if ((oso_skip_audience & (1u<<i)) &&
        oso_skip_owners[i]!=oso_owner_id(i)) return 0;
    return 1;
}

static void oso_track_audience(int new_scene)
{
    unsigned i;
    if (!new_scene && oso_same_audience()) return;
    /* A prior Enter/Escape burst must not resume when its original owners
       reappear. Require a later relay decision, without assuming the two
       processes observed this roster change on the same frame. */
    if (new_scene) oso_skip_floor=0;
    else if (oso_skip_decision>oso_skip_floor) oso_skip_floor=oso_skip_decision;
    oso_skip_decision=oso_skip_pressed=0;
    oso_controller_eligible=0;
    oso_skip_audience=oso_active_roster()&15u;
    for (i=0;i<4;i++) oso_skip_owners[i]=oso_owner_id(i);
}

#ifdef RAYMAN2_REGRESS
#include "oso_driver_binding.h"
static int oso_ending_vote(void)
{
    return !_stricmp(g_stEngineStructure.szLevelName,"End_10") ||
           !_stricmp(g_stEngineStructure.szLevelName,"Staff_10");
}

/* Only for native movie page polls. Learn's #51 has its own stricter cast
   binding; #57/#67 are the first rescue, not the guide or revisit. */
static int oso_dialogue_vote(void)
{
    const char *map=g_stEngineStructure.szLevelName;
    return !_stricmp(map,"Learn_10") || !_stricmp(map,"Bast_22") ||
           !_stricmp(map,"GLob_10") || !_stricmp(map,"Mine_10");
}

/* A short reservation can rotate a socket between two presence polls.
   At the ending and these dialogue polls only the active voters count:
   a held P1 can expire between drivers.txt and presence.txt. */
static int oso_movie_voters(unsigned long *sockets)
{
    extern FILE *oso_open_driver_snapshot(void);
    FILE *f=oso_open_driver_snapshot();
    unsigned long owners[4];
    int ok;
    if (!f) return 0;
    for (unsigned i=0;i<4;i++) owners[i]=oso_owner_id(i);
    ok=oso_driver_sample(f,oso_active_roster(),owners,sockets,
                         !oso_ending_vote() && !oso_dialogue_vote());
    return !fclose(f) && ok;
}
#endif

/* The relay publishes a skip request only after every live lease voted. A seat
   number alone is insufficient after a disconnect or a map restart. */
enum { OSO_KEY_VOTE, OSO_PAGE_VOTE, OSO_CONTROLLER_VOTE };
static int oso_check_skip_vote(int kind,int (*binding)(unsigned long *))
{
    unsigned long decision, token, owners[4];
    unsigned mask, i;
    char level[16], row[128], canonical[128];
    FILE *f;
    int ok;
    int expired=kind==OSO_KEY_VOTE && oso_skip_pressed && oso_last_campaign_tick-oso_skip_pressed>=5;
    if (!oso_skip_scene || !oso_skip_first || oso_scene_id()!=oso_skip_scene ||
        !oso_campaign_enabled() || oso_campaign_no_survivor() || !oso_same_audience() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
#ifdef RAYMAN2_REGRESS
    if (!binding && (oso_ending_vote() || (kind==OSO_PAGE_VOTE && oso_dialogue_vote()) ||
                     !_stricmp(g_stEngineStructure.szLevelName,"Poloc_10") ||
                     !_stricmp(g_stEngineStructure.szLevelName,"Poloc_20") ||
                     !_stricmp(g_stEngineStructure.szLevelName,"Poloc_30") ||
                     !_stricmp(g_stEngineStructure.szLevelName,"Poloc_40")))
        binding=oso_movie_voters;
#endif
    if (expired && !binding) return 0;
    f=oso_open("/skip.txt","rb");
    if (!f) return 0;
    ok=fgets(row,sizeof row,f)!=NULL && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    if (!ok || sscanf(row,"%10lu %10lu %15[A-Za-z0-9_] %2u %10lu %10lu %10lu %10lu",
                     &decision,&token,level,&mask,&owners[0],&owners[1],&owners[2],&owners[3])!=8 ||
        decision<oso_skip_first || decision>oso_last_campaign_tick || decision<=oso_skip_floor ||
        decision<oso_skip_decision || token!=oso_skip_scene ||
        _stricmp(level,g_stEngineStructure.szLevelName) || !mask ||
        mask!=(oso_active_roster()&15u)) return 0;
    sprintf(canonical,"%lu %lu %s %u %lu %lu %lu %lu\n",decision,token,level,mask,
            owners[0],owners[1],owners[2],owners[3]);
    if (strcmp(canonical,row)) return 0;
    for (i=0;i<4;i++)
        if ((mask&(1u<<i)) && (!owners[i] || owners[i]!=oso_owner_id(i))) return 0;
    if (binding) {
        /* The normal marker contains stable owner IDs, not socket leases.
           Read the decision and proof first, then sample the actual sockets
           before recording a press. Never join two different decisions. */
        unsigned long sockets[4];
        char proof[180], expected[180];
        size_t n;
        f=oso_open("/ski-vote.txt","rb");
        if (!f) return 0;
        n=fread(proof,1,sizeof proof,f);
        ok=feof(f) && !ferror(f);
        if (fclose(f) || !ok || !binding(sockets)) return 0;
        canonical[strlen(canonical)-1]=0;
        sprintf(expected,"%s %lu %lu %lu %lu\n",canonical,sockets[0],sockets[1],sockets[2],sockets[3]);
        if (n!=strlen(expected) || memcmp(proof,expected,n)) return 0;
        /* A socket-only rotation is invisible to oso_same_audience(). */
        if (oso_skip_decision && memcmp(oso_skip_sockets,sockets,sizeof oso_skip_sockets)) {
            if (decision<=oso_skip_decision) return 0;
            oso_skip_floor=oso_skip_decision;
            oso_skip_pressed=0;
            oso_controller_eligible=0;
        } else if (expired) {
            return 0; /* A fresh socket decision alone can reopen the key burst. */
        }
        memcpy(oso_skip_sockets,sockets,sizeof oso_skip_sockets);
    }
    oso_skip_decision=decision;
    if (!oso_skip_pressed) {
        oso_skip_pressed=oso_last_campaign_tick;
        f=oso_open("/skip-applied.txt","at");
        if (f) {
            fprintf(f,"%lu %lu %s %u\n",oso_skip_pressed,token,level,mask);
            fclose(f);
        }
    }
    return 1;
}

static int oso_campaign_skip(void) { return oso_check_skip_vote(OSO_KEY_VOTE,NULL); }

/* The ordinary OLD_THX branch asks for Enter before checking replay
 * progress. Preserve its one real input even on a mandatory first visit.
 * If the gate later opens, recheck this occurrence and audience before
 * supplying one more edge to that controller only. Never repeat a key. */
int oso_campaign_controller_vote(unsigned long token,int eligible)
{
    if (!token || token!=oso_skip_scene || oso_tutorial_scene() || oso_credits_group ||
        (oso_skip_pressed && (!eligible || oso_controller_eligible)) ||
        !oso_check_skip_vote(OSO_CONTROLLER_VOTE,NULL)) return 0;
    oso_controller_eligible=eligible;
    return 1;
}

/* Read an approval only at the guide's native input check. Never spend
   the five-frame keyboard burst before the script evaluates its prompt. */
int oso_campaign_page_vote(unsigned long token)
{
    /* One skip vote covers a whole movie, even when its native script
       waits on several dialogue boxes. Recheck the relay decision, roster
       and all leases at every new prompt. No repeated keyboard bursts. */
    return token && token==oso_skip_scene && token==oso_tutorial_scene() &&
           oso_check_skip_vote(token==oso_rescue_prompt() ? OSO_PAGE_VOTE : OSO_KEY_VOTE,NULL);
}

int oso_campaign_bound_vote(unsigned long token,int (*binding)(unsigned long *))
{
    return binding && token && token==oso_skip_scene && token==oso_tutorial_scene() &&
           token==oso_rescue_prompt() && oso_check_skip_vote(OSO_PAGE_VOTE,binding);
}

/* Submap suffixes are interpreted in GAM/Basic.c. A change to a submap
   inside the current map remains the engine's responsibility. */
static int oso_campaign_target(const char *requested, char *map)
{
    size_t i;
    const char *here = g_stEngineStructure.szLevelName;
    if (!requested || !*here || !_stricmp(here,"Menu")) return 0;
    for (i = 0; requested[i] && requested[i] != '$'; ++i) {
        char c = requested[i];
        if (i >= GAM_C_MAX_NAME_LEVEL-1 ||
            !((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_')) return 0;
        map[i] = c;
    }
    map[i] = 0;
    return i && _stricmp(map,here) && _stricmp(map,"Menu");
}

/* Basic.c consumes two 16-bit indices. Only export the effective submap:
   when leaving an unnumbered map, fn_vSetLevelName forces the first to 0. */
static int oso_campaign_suffix(const char *requested, unsigned *submap, unsigned *entry)
{
    const char *suffix = strchr(requested,'$');
    char extra;
    if (!suffix) return 0;
    *entry = 0;
    if (strchr(suffix+1,'$')) {
        if (sscanf(suffix,"$%5u$%5u%c",submap,entry,&extra) != 2) return -1;
    } else if (sscanf(suffix,"$%5u%c",submap,&extra) != 1) return -1;
    if (*submap > 65535 || *entry > 65535) return -1;
    if (!g_stEngineStructure.lSubMapNumber) *submap = 0;
    return 1;
}

static void oso_campaign_entry(char *next)
{
    unsigned previous, exit_id, counter, submap, entry;
    int extended;
    char extra;
    const char *value = getenv("OSO_ENTRY");
    if (!value || !oso_campaign_enabled()) return;
    extended = sscanf(value,"%3u %3u %3u %5u %5u %c",&previous,&exit_id,&counter,&submap,&entry,&extra) == 5;
    if ((extended || sscanf(value,"%3u %3u %3u %c",&previous,&exit_id,&counter,&extra) == 3) &&
        previous <= 255 && exit_id <= 255 && counter <= 255) {
        if (extended && next) {
            size_t n = strlen(next);
            if (n > 15 || n + 12 >= GAM_C_MAX_NAME_LEVEL || submap > 65535 || entry > 65535)
                exit(EXIT_FAILURE);
            if (submap) g_stEngineStructure.lSubMapNumber = 1;
            sprintf(next+n,"$%u$%u",submap,entry);
        }
        g_stEngineStructure.ucPreviousLevel = (unsigned char)previous;
        g_stEngineStructure.ucExitIdToQuitPrevLevel = (unsigned char)exit_id;
        g_stEngineStructure.ucLevelGlobalCounter = (unsigned char)counter;
    }
}

/* The supervisor forwards proof only for the engine immediately following
   an approved, natural cinematic exit. Direct credits loads have no proof. */
static void oso_campaign_credits(void)
{
    const char *entry=getenv("OSO_CREDITS_ENTRY"), *base=getenv("OSO_TICK_BASE");
    char source[16],target[16],prior[11],group[10],earned[2],extra;
    unsigned long id;
    oso_credits_group=0;
    oso_credits_earned=0;
    if (!oso_skip_scene || !entry || !base ||
        sscanf(entry,"%10[0-9] %15[A-Za-z0-9_] %15[A-Za-z0-9_] %9[0-9] %1[01]%c",
               prior,source,target,group,earned,&extra)!=5 || strcmp(prior,base) ||
        !strtoul(prior,NULL,10) || _stricmp(target,g_stEngineStructure.szLevelName)) return;
    id=strtoul(group,NULL,10);
    if (id && oso_credits_movie(source,id)) {
        oso_credits_group=id;
        oso_credits_earned=earned[0]=='1';
    }
}

static int oso_campaign_marker(const char *name, unsigned long tick, unsigned long group)
{
    const char *dir = getenv("OSO_DIR");
    const char *level = getenv("OSO_EXPECT_MAP");
    char tmp[4096], dst[4096], leaf[64];
    FILE *f;
    int ok;
    if (!level || _stricmp(level,g_stEngineStructure.szLevelName)) level=g_stEngineStructure.szLevelName;
    if (!dir || strlen(dir)+strlen(name)+6>sizeof(dst) ||
        !tick || !group || !*level || strlen(level) > 15 || !_stricmp(level,"Menu"))
        return 0;
    sprintf(leaf,"/%s.tmp",name);
    sprintf(tmp,"%s%s",dir,leaf);
    sprintf(dst,"%s/%s.txt",dir,name);
    f = oso_open(leaf,"wt");
    if (!f) return 0;
    ok = fprintf(f,"%lu %s %lu\n",tick,level,group) > 0;
    if (fclose(f) || !ok) return 0;
#ifdef WIN32
    return MoveFileExA(tmp,dst,MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(tmp,dst) == 0;
#endif
}

static void oso_campaign_step(unsigned long tick)
{
    static unsigned long steps, force_at;
    unsigned long group;
    char target[GAM_C_MAX_NAME_LEVEL];
    const char *forced;
    if (!oso_campaign_enabled() || !gs_bRequested ||
        _stricmp(gs_szLevel,g_stEngineStructure.szLevelName)) return;
    oso_last_campaign_tick = tick;
#ifdef RAYMAN2_REGRESS
    { extern void oso_rf_pair(unsigned long); oso_rf_pair(tick); }
#endif
    oso_razor_pair(tick,oso_skip_pressed);
    oso_ri_pair(tick,oso_skip_pressed);
    oso_temple_fight_flush(tick,oso_skip_pressed);
    if (oso_skip_scene!=oso_scene_id()) {
        oso_skip_scene=oso_scene_id();
        oso_skip_first=tick;
        oso_track_audience(1);
        oso_campaign_credits();
    } else if (oso_skip_scene) oso_track_audience(0);
    if (oso_campaign_no_survivor()) {
        oso_cancel_finale();
        return;
    }
    group = oso_campaign_final_group();
    if (group) {
        if (!oso_finale_sent) {
            if (!oso_campaign_marker("campaign-complete",tick,group)) exit(EXIT_FAILURE);
            oso_finale_sent = 1;
            oso_campaign_boundary("FINALE",tick,g_stEngineStructure.szLevelName,group);
            gs_lFrames = 0; /* The same bounded exit path as a party wipe. */
        }
        return;
    }
    if (!steps) {
        const char *at = getenv("OSO_TEST_LEVEL_AT");
        force_at = 120;
        if (at && *at) {
            if (strlen(at)>9 || at[strspn(at,"0123456789")]) exit(EXIT_FAILURE);
            force_at = strtoul(at,NULL,10);
            if (!force_at) exit(EXIT_FAILURE);
        }
    }
    if (++steps != force_at || g_stEngineStructure.eEngineMode != E_EM_ModePlaying ||
        oso_campaign_no_survivor()) return;
    forced = getenv("OSO_TEST_LEVEL_NEXT");
    if (forced && !strchr(forced,'$') && oso_campaign_target(forced,target)) {
        char path[128];
        FILE *installed;
        /* Never hand an arbitrary test string to the native level loader. */
        sprintf(path,"Data/World/Levels/%s/%s.sna",target,target);
        installed = fopen(path,"rb");
        if (!installed) return;
        fclose(installed);
        oso_forced_exit = 1;
        GAM_fn_vAskToChangeLevel(target,0);
    }
}

/* Called only from the actual level-change branch of the engine, after
   simulation, rendering and the final world snapshot. Ignore menu startup,
   same-map reloads, team wipes and non-campaign runs. */
static int oso_campaign_publish(void)
{
    GAM_tdstEngineStructure *e = &g_stEngineStructure;
    char target[GAM_C_MAX_NAME_LEVEL], temp[4096], final[4096];
    const char *dir;
    FILE *f;
    int success, extended;
    unsigned submap, entry;
    if (oso_wipe_sent) return 1;
    if (!oso_last_campaign_tick || !oso_campaign_enabled()) return 0;
    /* Returning 0 here would let the engine load the destination locally,
       bypassing the checkpoint supervisor and the ordinary wipe delay. */
    if (oso_campaign_no_survivor()) {
        if ((oso_active_roster() & 15u) && getenv("OSO_RESTART"))
            oso_campaign_wipe(oso_last_campaign_tick);
        return 1;
    }
    if (oso_finale_sent) return 1;
    if (oso_credits_group && oso_skip_scene && oso_skip_scene==oso_scene_id() &&
        oso_credits_controller() && !_stricmp(e->szNextLevelName,"Menu")) {
        int approved=oso_skip_pressed && oso_same_audience() && oso_last_campaign_tick-oso_skip_pressed<=5;
#ifdef RAYMAN2_REGRESS
        if (!_stricmp(e->szLevelName,"Staff_10")) {
            unsigned long sockets[4];
            /* Compare with the actual Escape, never a later relay decision.
               Menu is already queued. Stop cleanly without markers on churn:
               a fresh listener can replay the committed credits visit. */
            if (!approved || !oso_movie_voters(sockets) ||
                memcmp(sockets,oso_skip_sockets,sizeof sockets)) return 1;
        }
#endif
        if (!approved) return 0;
        if (!oso_campaign_marker("credits-dismissed",oso_last_campaign_tick,oso_credits_group) ||
            (oso_credits_earned && !oso_campaign_marker("campaign-complete",oso_last_campaign_tick,
                                                       oso_credits_group))) exit(EXIT_FAILURE);
        oso_campaign_boundary(oso_credits_earned ? "FINALE" : "DISMISS",oso_last_campaign_tick,
                              e->szLevelName,oso_credits_earned ? oso_credits_group : 0);
        return 1;
    }
#ifdef RAYMAN2_REGRESS
    { extern int oso_opening_departure(const char *,int);
      if (!oso_opening_departure(e->szNextLevelName,oso_forced_exit)) exit(EXIT_FAILURE); }
    { extern int oso_tm_departure(const char *,int);
      if (!oso_tm_departure(e->szNextLevelName,oso_forced_exit)) exit(EXIT_FAILURE); }
    { extern int oso_rodeo_departure(const char *,int);
      if (!oso_rodeo_departure(e->szNextLevelName,oso_forced_exit)) exit(EXIT_FAILURE); }
#endif
    if (!oso_campaign_target(e->szNextLevelName,target)) return 0;
    extended = oso_campaign_suffix(e->szNextLevelName,&submap,&entry);
    if (extended < 0) exit(EXIT_FAILURE);
    dir = getenv("OSO_DIR");
    if (strlen(dir) + sizeof("/transition-entry.txt") > sizeof(temp)) exit(EXIT_FAILURE);
    sprintf(temp,"%s/transition.tmp",dir);
    sprintf(final,"%s/transition.txt",dir);
    f = oso_open("/transition-entry.txt","wt");
    if (!f) exit(EXIT_FAILURE);
    success = fprintf(f,"%lu %u %u %u",oso_last_campaign_tick,
                      (unsigned)e->ucPreviousLevel,(unsigned)e->ucExitIdToQuitPrevLevel,
                      (unsigned)e->ucLevelGlobalCounter) > 0;
    if (extended && fprintf(f," %u %u",submap,entry) < 0) success = 0;
    if (fputc('\n',f) == EOF) success = 0;
    if (fclose(f) || !success) exit(EXIT_FAILURE);
    f = oso_open("/transition.tmp","wt");
    if (!f) exit(EXIT_FAILURE);
    success = fprintf(f,"%lu %s\n",oso_last_campaign_tick,target) > 0;
    if (fclose(f) || !success) exit(EXIT_FAILURE);
    /* A negative result means this visit advertised registered World
     * progress but could not export it. Keep the existing campaign map. */
    if (oso_cp_departure(target,oso_last_campaign_tick)<0) exit(EXIT_FAILURE);
    if (!oso_forced_exit) {
        f=oso_open("/exit-proof.txt","wt");
        if (!f) exit(EXIT_FAILURE);
        success=fprintf(f,"%lu %s %s %lu\n",oso_last_campaign_tick,e->szLevelName,target,
                        oso_reviewed_exit(target))>0;
        if (fclose(f) || !success) exit(EXIT_FAILURE);
    }
#ifdef WIN32
    if (!MoveFileExA(temp,final,MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) exit(EXIT_FAILURE);
#else
    if (rename(temp,final)) exit(EXIT_FAILURE);
#endif
    (void)oso_razor_exit(oso_last_campaign_tick,target,oso_forced_exit,oso_reviewed_exit(target),oso_skip_pressed);
    oso_campaign_boundary(oso_forced_exit ? "TEST_EXIT" : "EXIT",oso_last_campaign_tick,target,0);
#ifdef RAYMAN2_REGRESS
    { extern void oso_rf_exit(unsigned long,const char *,int);
      oso_rf_exit(oso_last_campaign_tick,target,oso_forced_exit); }
#endif
    return 1;
}
#endif
