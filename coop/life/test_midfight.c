#include <assert.h>
#include "../world/oso_respawn.h"

int main(void)
{
    OsoLife s = {0};
    OsoLifeFrame f = {0};
    OsoCheckpoint cp = {3, OSO_CP_ALL};
    OsoDecision d;
    oso_life_roster(&s, 5);
    assert(oso_life_begin(&s, OSO_BOSS_FIGHT, 2));
    oso_life_roster(&s, 13);
    assert(s.dead == 8 && !s.ticks[3]);
    f.present = f.grounded = f.safe_neighbor = 13;
    f.gates_known=1;
    assert(oso_life_step(&s,f,cp).action == OSO_SPECTATE);
    f.deaths=4;
    assert(oso_life_step(&s,f,cp).follow == 1);
    f.deaths=1;
    d=oso_life_step(&s,f,cp);
    assert(d.action == OSO_RESTORE_CHECKPOINT && d.dead == 13);
    assert(oso_life_commit(&s,d,1,OSO_FREE_PLAY,0));
    assert(!s.dead);
    {
        OsoLife state={0};
        OsoReturn seats[4]={{0}};
        unsigned long ids[4]={8,9,10,11};
        assert(oso_life_presence(&state,seats,ids,15)==15);
        seats[1].hp=4;
        state.dead=8;
        state.ticks[3]=153;
        assert(oso_life_presence(&state,seats,ids,5)==10);
        assert(!state.dead && !state.ticks[3]);
        assert(oso_life_presence(&state,seats,ids,15)==10);
        assert(state.dead==8 && state.ticks[3]==153 && state.remaining==153);
        assert(seats[1].hp==4 && seats[1].returning && !seats[3].returning);
        ids[3]=12;
        assert(oso_life_presence(&state,seats,ids,15)==8);
        assert(!state.dead && !state.ticks[3] && !seats[3].hp);
        assert(oso_life_begin(&state,OSO_BOSS_FIGHT,20));
        oso_life_presence(&state,seats,ids,13);
        oso_life_presence(&state,seats,ids,15);
        /* An original participant resumes only on the reserved generation. */
        assert(!state.dead && seats[1].returning && seats[1].hp==4);
        state.dead=2;
        oso_life_presence(&state,seats,ids,13);
        oso_life_presence(&state,seats,ids,15);
        assert(state.dead==2 && !seats[1].returning && !state.ticks[1]);
        ids[1]=0;
        oso_life_presence(&state,seats,ids,13);
        assert(!seats[1].hp && !seats[1].dead);
        assert(oso_life_finish(&state,OSO_BOSS_FIGHT,20));
        ids[1]=13;
        oso_life_presence(&state,seats,ids,15);
        assert(!state.dead && !seats[1].hp && seats[1].returning);
    }
    {
        OsoLife state={0};
        OsoReturn seats[4]={{0}};
        unsigned long ids[4]={8,9,0,0};
        OsoLifeFrame live={15,0,15,15,1};
        unsigned i;
        oso_life_presence(&state,seats,ids,3);
        seats[0].hp=7;
        assert(oso_life_begin(&state,OSO_BOSS_FIGHT,42));
        ids[2]=10;
        ids[3]=11;
        oso_life_presence(&state,seats,ids,15);
        assert(oso_life_begin(&state,OSO_BOSS_FIGHT,42));
        assert(oso_life_participants(&state,15)==3 && state.dead==12);
        live.deaths=2;
        assert(oso_life_step(&state,live,cp).follow==1);
        live.deaths=0;
        /* A dead original and both spectators cannot hold the fight open. */
        oso_life_presence(&state,seats,ids,1);
        assert(!state.reserved_alive);
        oso_life_presence(&state,seats,ids,15);
        assert(state.dead==14 && !seats[1].returning && !seats[2].returning);
        /* The sole survivor disconnects. Real lease expiry comes from the
           relay's wall clock, never a simulation countdown. */
        oso_life_presence(&state,seats,ids,14);
        assert(oso_life_waiting(&state) && state.reserved_alive==1);
        for (i=0;i<600;i++) {
            assert(oso_life_step(&state,live,cp).action==OSO_WAIT_FOR_ROSTER);
            assert(!state.pending && !state.recovery.id);
        }
        oso_life_presence(&state,seats,ids,15);
        assert(!oso_life_waiting(&state) && state.dead==14);
        assert(seats[0].returning && seats[0].hp==7);
        oso_life_presence(&state,seats,ids,14);
        ids[0]=0;
        oso_life_presence(&state,seats,ids,14);
        assert(!oso_life_waiting(&state) && !state.reserved_alive);
        ids[0]=12;
        oso_life_presence(&state,seats,ids,15);
        assert(state.dead==15 && !seats[0].returning && !seats[0].hp);
        assert(oso_life_participants(&state,15)==2);
        live.present=2; /* a missing spectator clone cannot block recovery */
        d=oso_life_step(&state,live,cp);
        assert(d.action==OSO_RESTORE_CHECKPOINT && d.dead==15);
        assert(oso_life_commit(&state,d,1,OSO_FREE_PLAY,0));
        assert(!state.dead && oso_life_participants(&state,15)==15);
        state.dead=4;
        assert(oso_life_begin(&state,OSO_SCRIPTED_PART,43));
        assert(oso_life_participants(&state,15)==11);
        ids[1]=13; /* replacement without an intervening presence update */
        oso_life_presence(&state,seats,ids,15);
        assert(oso_life_participants(&state,15)==9 && state.dead==6);
        assert(oso_life_finish(&state,OSO_SCRIPTED_PART,43));
        assert(!state.participants && !state.reserved_alive);
    }
    {
        OsoLife state={0};
        OsoReturn seats[4]={{0}};
        unsigned long ids[4]={8,9,10,0};
        OsoLifeFrame live={7,1,7,7,1};
        oso_life_presence(&state,seats,ids,3);
        assert(oso_life_begin(&state,OSO_BOSS_FIGHT,80));
        /* P2 disconnects while P1 is living. P3 is a late spectator.
           The subsequent death of P1 must hold, not issue a restore. */
        oso_life_presence(&state,seats,ids,5);
        assert(!oso_life_waiting(&state) && state.reserved_alive==2);
        d=oso_life_step(&state,live,cp);
        assert(d.action==OSO_WAIT_FOR_ROSTER && d.dead==5);
        assert(oso_life_waiting(&state) && !state.pending && !state.recovery.id);
        oso_life_presence(&state,seats,ids,6);
        assert(!oso_life_waiting(&state) && state.dead==4);
        assert(seats[0].dead && !seats[0].ticks);
        assert(oso_life_finish(&state,OSO_BOSS_FIGHT,80));
        oso_life_presence(&state,seats,ids,7);
        assert(state.dead==5 && !state.ticks[0]);
        live.deaths=0;
        d=oso_life_step(&state,live,cp);
        assert(d.action==OSO_RESPAWN_NEXT_TO_SURVIVOR && d.dead==1 && d.follow==2);
    }
    assert(oso_life_begin(&s, OSO_SCRIPTED_PART, 7));
    oso_life_roster(&s, 5);
    oso_life_roster(&s, 7);
    assert(s.dead == 2);
    f.deaths=0;
    f.present=f.grounded=f.safe_neighbor=7;
    assert(!oso_life_finish(&s,OSO_SCRIPTED_PART,6));
    assert(oso_life_finish(&s,OSO_SCRIPTED_PART,7));
    s.clock_paused=1;
    assert(oso_life_step(&s,f,cp).action==OSO_SPECTATE);
    s.clock_paused=0;
    d=oso_life_step(&s,f,cp);
    assert(d.action==OSO_RESPAWN_NEXT_TO_SURVIVOR && d.dead==2);
    assert(oso_life_commit(&s,d,1,OSO_FREE_PLAY,0));
    assert(!s.dead);
    return 0;
}
