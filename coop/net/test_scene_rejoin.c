/* Offline parser transcript using test_guest.c's local synthetic clock. */
#define main guest_transcript_main
#include "test_guest.c"
#undef main

static void movie_row(unsigned n,unsigned token,unsigned start)
{
    row("SCENE %u %u",n,token);
    row("MOVIE %u %u 102 %u",n,token,start);
}

int main(void)
{
    unsigned long first=0;
    synthetic_clock=1;
    simulated_ms=3000;
    subscribe(0);
    row("LEVEL 3887 Bast_20");
    frame(4128,3,2,0);
    assert(oso_dead()==2 && !oso_scene_active());
    movie_row(4129,3887,4129);
    frame(4129,3,-1,0); /* missing LIFE cannot acquire the scene */
    assert(!oso_snapshot_tick() && !oso_scene_active() && !oso_movie_opening(102,NULL));
    movie_row(4130,3887,4129);
    frame(4130,3,2,0);
    assert(oso_dead()==2 && oso_scene_id()==3887 && oso_movie_opening(102,&first) && first==4129);
    oso_vote_scene_skip();
    assert(vote_token==3887 && vote_tick==4130);
    movie_row(4131,3887,4129);
    assert(oso_movie_opening(102,NULL)); /* pending continuation, last complete pair */
    frame(4131,3,2,0);
    row("SCENE 4132 0");
    assert(oso_scene_active() && oso_movie_snapshot(102,NULL) && !oso_movie_opening(102,NULL));
    frame(4132,3,-1,0);
    assert(!oso_snapshot_tick() && oso_scene_id()==3887 && !vote_token);
    frame(4133,3,2,0);
    assert(oso_dead()==2 && !oso_scene_active() && !oso_movie_snapshot(102,NULL));
    frame(4134,3,0,0);
    movie_row(4131,3887,4129); /* delayed old lines after respawn */
    assert(!oso_dead() && !oso_scene_active() && !oso_movie_opening(102,NULL));

    movie_row(4200,3888,4200);
    frame(4200,3,2,0);
    movie_row(4219,3888,4200);
    frame(4219,3,2,0);
    assert(oso_movie_opening(102,NULL));
    movie_row(4220,3888,4200);
    assert(oso_movie_snapshot(102,NULL) && !oso_movie_opening(102,NULL));
    frame(4220,3,2,0);
    assert(oso_movie_snapshot(102,NULL) && !oso_movie_opening(102,NULL));
    movie_row(4300,3889,4300);
    frame(4300,3,2,0);
    assert(oso_movie_opening(102,NULL));
    row("SCENE 4301 3890");
    assert(!oso_movie_opening(102,NULL) && oso_scene_id()==3889);
    row("LEVEL 4302 Bast_20");
    assert(!oso_movie_opening(102,NULL) && !oso_scene_active());
    oso_leave();
    puts("PASS paired scene ownership, spectator admission, split release and respawn");
    return 0;
}
