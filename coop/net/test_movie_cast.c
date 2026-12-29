/* Standalone x86 transcript, built with the same includes as test_guest.c. */
#define main guest_transcript_main
#include "test_guest.c"
#undef main

static void check_writer(void)
{
    FILE *f=fopen("movie-cast.tmp","w+bx");
    char text[256];
    OsoMoviePose cast[]={{50,21495809},{65536,UINT32_MAX}};
    assert(f && !oso_write_movie(f,10,9,65,10,cast,2));
    assert(!oso_write_movie(f,10,9,51,8,cast,2));
    assert(oso_write_movie(f,10,9,51,10,cast,2));
    assert(oso_write_movie(f,11,9,51,10,NULL,0));
    assert(oso_write_movie(f,12,9,51,10,cast,9));
    cast[1].actor=50;
    assert(oso_write_movie(f,13,9,51,10,cast,2));
    cast[1].actor=53; cast[1].pose=65536;
    assert(oso_write_movie(f,14,9,51,10,cast,2));
    rewind(f);
    assert(fgets(text,sizeof text,f) && !strcmp(text,"MOVIE 10 9 51 10 CAST 2 50,21495809 65536,4294967295\n"));
    for (unsigned n=11;n<=14;++n) {
        char expected[64];
        snprintf(expected,sizeof expected,"MOVIE %u 9 51 10\n",n);
        assert(fgets(text,sizeof text,f) && !strcmp(text,expected));
    }
    assert(fgetc(f)==EOF && !fclose(f) && !remove("movie-cast.tmp"));
}

static void pose(unsigned n)
{
    row("SCENE %u 9",n);
    row("MOVIE %u 9 51 10 CAST 1 50,21495809",n);
}

int main(void)
{
    unsigned members,votes,driver;
    const char *bad[]={"0","01 50,1","1","1 0,1","1 65537,1","1 050,1","1 50,01",
        "1 50,0","1 50,65536","1 50,4294967296","1 50,-1","1 50,+1","1 50,1.0",
        "1 50,1,","1 50,1 ","1 50,1 51,2","2 50,1","2 50,1 50,2",
        "9 1,1 2,1 3,1 4,1 5,1 6,1 7,1 8,1 9,1"};
    check_writer();
    loaded=synthetic_clock=1;
    simulated_ms=3000;
    fixture_air="1";
    strcpy(pref,"FifteenLettersX");
    subscribe(0);
    static const char expected[]=
        "CLAIM\nROSTER\nGENERATIONS\nCREDITS\nFLAGS\nCELLS\nPLATFORMS\nRIDERS\nHEALTH\n"
        "SCENES\nMOVIES\nCAST1\nPOSE1\nJANO1\nVOTES\nGATES\nEXTRA\nVEHICLE\nKEYS\n"
        "PAUSE\nCOMPLETE\nSAVED\nACTIVE\nDETAILS\nWREF\nTIMED\nHEADING\nJUMPEDGES\n"
        "AIRHUD 1\nSAMPLES\nNAME FifteenLettersX\nBASELINE\n";
    assert(sizeof expected<=sizeof tx && !strcmp(tx,expected));
    row("LEVEL 9 Learn_10");
    row("SCENE 10 9");
    for (unsigned i=0;i<sizeof bad/sizeof *bad;++i) {
        char text[160];
        snprintf(text,sizeof text,"MOVIE 10 9 51 10 CAST %s",bad[i]);
        assert(!read_line(text) && !pending_movie.tick);
    }
    row("MOVIE 10 9 102 10 CAST 1 50,1"); /* wrong map */
    row("MOVIE 10 8 51 10 CAST 1 50,1");  /* old token */
    assert(!pending_movie.tick);
    row("MOVIE 10 9 51 10 CAST 8 1,1 2,65535 3,65537 50,21495809 5,2 6,3 7,4 65536,4294967295");
    assert(!read_line("MOVIE 10 9 51 10 CAST 1 50,1"));
    row("LIFE 10 0 0");
    row("ACTIVE 10 3");
    row("STATE 10 1 2 3 1 4 5 6");
    assert(!oso_movie_pose(10,51,50));
    row("WORLD 10 3 3 0 0");
    assert(oso_movie_pose(10,51,50)==21495809 && oso_movie_pose(10,51,65536)==UINT32_MAX);
    assert(!oso_movie_pose(9,51,50) && !oso_movie_pose(10,57,50) && !oso_movie_pose(10,51,53));
    row("VOTE 10 9 3 1");
    oso_vote_scene_skip();
    assert(vote_tick==10 && vote_token==9 && oso_scene_votes(&members,&votes) && members==3 && votes==1);
    row("SCENE 11 9");
    row("MOVIE 11 9 51 10 CAST 1 53,1");
    assert(oso_movie_pose(10,51,50)==21495809 && !oso_movie_pose(11,51,53));
    frame(11,3,0,0);
    assert(!oso_movie_pose(11,51,50) && oso_movie_pose(11,51,53)==1);
    row("SCENE 12 9");
    row("MOVIE 12 9 51 10");
    frame(12,3,0,0);
    assert(oso_movie_snapshot(51,NULL) && !oso_movie_pose(12,51,53));
    pose(13); frame(13,3,0,0);
    simulated_ms+=151;
    assert(!oso_movie_pose(13,51,50));
    pose(14); frame(14,3,0,0);
    row("PAUSE 1"); row("PAUSE 0");
    assert(!oso_movie_pose(14,51,50));
    pose(15); oso_motion_reset(); frame(15,3,0,0);
    assert(!oso_movie_pose(15,51,50));
    pose(16); frame(16,3,0,0);
    assert(oso_movie_pose(16,51,50));
    row("SCENE 17 9"); frame(17,3,0,0);
    assert(!oso_movie_snapshot(51,NULL) && !oso_movie_pose(17,51,50));
    pose(18); frame(18,1,0,0);
    assert(!oso_movie_pose(18,51,50));
    pose(19); frame(19,3,0,0);
    pose(20); drop();
    assert(!oso_movie_pose(19,51,50) && !pending_movie.count);
    subscribe(1);
    assert(!strcmp(tx,expected+strlen("CLAIM\n")));
    row("LEVEL 9 Learn_10");
    row("SCENE 20 9"); frame(20,3,0,0);
    assert(oso_restarted() && !oso_movie_pose(20,51,50));
    pose(21); frame(21,3,0,0);
    assert(oso_movie_pose(21,51,50));
    frame(22,3,0,0);
    assert(!oso_scene_id() && !oso_movie_pose(21,51,50) && !oso_movie_pose(22,51,50));
    row("LEVEL 23 Vulca_20");
    row("SCENE 23 23");
    assert(!read_line("MOVIE 23 23 65 23 CAST 1 50,1"));
    assert(!read_line("MOVIE 23 23 65 23 2 14 CAST 1 50,1"));
    row("MOVIE 23 23 65 23 2 14");
    frame(23,3,0,0);
    assert(oso_level_changed() && oso_jano_status(&driver)==14 && driver==2);
    assert(!oso_movie_pose(23,65,50));
    oso_leave();
    puts("PASS MOVIE CAST writer, parser, pairing, votes, freshness, epoch, resume, handback and Jano");
    return 0;
}
