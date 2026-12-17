/* Offline x86 parser transcript. Same include directories as test_guest.c. */
#define main guest_transcript_main
#include "test_guest.c"
#undef main

static void check_text(const char *expected)
{
    char text[24];
    int n=oso_air_hud(text);
    if (expected) assert(n==(int)strlen(expected) && !strcmp(text,expected));
    else assert(!n);
}

static void begin(unsigned n,unsigned mask,unsigned deaths,unsigned scene,unsigned gate)
{
    row("LIFE %u %u 0",n,deaths);
    row("MAXHP %u 10 10",n);
    row("SCENE %u %u",n,scene);
    row("EGATE %u %u",n,gate);
    row("ACTIVE %u %u",n,mask);
}

static void finish(unsigned n,int playable,int hp2)
{
    row("STATE %u 1 2 3 %d 4 5 6",n,playable);
    row("WORLD %u 3 %d 0 0",n,hp2);
}

int main(void)
{
    synthetic_clock=loaded=1;
    simulated_ms=3000;
    labels=0;
    strcpy(pref,"FifteenLettersX");
    subscribe(0);
    assert(!strstr(tx,"AIRHUD") && !read_line("AIRHUD 1 2 2"));
    frame(1,3,0,0);
    check_text(NULL);
    oso_leave();
    fixture_air="1";
    subscribe(0);
    assert(strstr(tx,"AIRHUD 1\n") && strstr(tx,"NAME FifteenLettersX\nBASELINE\n"));
    row("LEVEL 1 Whale_05");
    begin(1,3,0,0,0);
    finish(1,1,3); /* Old relay ignores the request. */
    check_text(NULL);
    assert(!read_line("AIR 2 2 2 2 12 300"));
    assert(!read_line("AIRHUD 1 1 3"));
    row("AIRHUD 1 2 2");
    assert(!read_line("AIRHUD 1 1 2"));
    begin(2,3,0,0,0);
    const char *bad[]={"AIR 2 1 2 2 1 300","AIR 2 2 1 2 1 300","AIR 2 2 2 3 1 300",
        "AIR 4294967298 2 2 2 0 300","AIR 2 2 2 4294967298 0 300","AIR 2 2 2 2 -1 300",
        "AIR 2 2 2 2 300 300","AIR 2 2 2 2 0 301","AIR 2 2 2 2 0 0","AIR 2 2 2 2 1 300 ",
        "AIR 2 2 2 2 1","AIR 2 2 2 2 1e4 300","AIR 2 2 2 2 nan 300"};
    for (unsigned i=0;i<sizeof bad/sizeof *bad;i++) assert(!read_line((char *)bad[i]));
    row("AIR 2 2 2 2 50 300");
    row("AIR 2 2 2 2 49 300"); /* cannot replace first companion */
    row("STATE 2 1 2 3 1 4 5 6");
    check_text(NULL);
    row("WORLD 2 3 3 0 0");
    check_text("AIR 50 OF 300");
    begin(3,3,0,0,0);
    row("AIR 3 2 2 2 0 300");
    row("STATE 3 1 2 3 1 4 5 6");
    check_text("AIR 50 OF 300");
    row("WREF 3 2 3 3 0 0");
    check_text("LOW AIR 0 OF 300");
    simulated_ms+=601;
    check_text(NULL);
    begin(4,3,0,0,0);
    row("STATE 4 1 2 3 1 4 5 6");
    row("AIR 4 2 2 2 22 300");
    row("WORLD 4 3 3 0 0");
    check_text(NULL);
    for (unsigned n=5;n<=10;n++) {
        begin(n,n==5 ? 1 : 3,n==6 ? 2 : 0,n==7 ? 7 : 0,n==8);
        row("AIR %u 2 2 2 49 300",n);
        finish(n,n!=9,n!=10);
        check_text(NULL);
    }
    begin(11,3,0,0,0);
    row("AIR 11 2 2 2 49 300");
    finish(11,1,1);
    check_text("LOW AIR 49 OF 300");
    row("PAUSE 1");
    row("PAUSE 0");
    check_text(NULL);
    begin(12,3,0,0,0);
    row("AIR 12 2 2 2 5 300");
    row("LEVEL 12 Whale_10");
    frame(12,3,0,0);
    assert(oso_level_changed());
    check_text(NULL);
    begin(13,3,0,0,0);
    row("AIR 13 2 2 2 88 300");
    finish(13,1,1);
    check_text("AIR 88 OF 300");
    begin(14,3,0,0,0);
    row("AIR 14 2 2 2 77 300");
    drop();
    check_text(NULL);
    subscribe(1);
    assert(strstr(tx,"AIRHUD 1\n") && !read_line("AIRHUD 1 2 2"));
    row("AIRHUD 1 2 3");
    row("LEVEL 12 Whale_10");
    begin(14,3,0,0,0);
    assert(!read_line("AIR 14 2 2 2 77 300"));
    finish(14,1,3);
    assert(oso_restarted());
    check_text(NULL);
    begin(15,3,0,0,0);
    row("AIR 15 2 2 3 66 300");
    finish(15,1,3);
    check_text("AIR 66 OF 300");
    begin(16,3,0,0,0);
    finish(16,1,3);
    check_text(NULL);
    oso_leave();
    row("ID 4");
    row("TOKEN %064x",3);
    row("ROSTER 8");
    row("GENERATIONS 0 0 0 4294967295");
    row("TIMED 1");
    row("AIRHUD 1 5 4294967295");
    row("LEVEL 1 Whale_05");
    begin(1,8,0,0,0);
    row("EXTRA 1 8 0 0 0 0 0 10 11 12 3 5");
    row("AIR 1 4 5 4294967295 299 300");
    finish(1,1,-1);
    check_text("AIR 299 OF 300");
    oso_leave();
    puts("PASS opt-in, pairing, WREF, bounds, death, gate, scene, pause, stall, transfer, resume, P4");
    return 0;
}
