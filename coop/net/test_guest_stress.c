/* Share the real WinSock transport and offline engine stubs only. */
#define main transcript_main
#include "test_guest.c"
#undef main

int main(int argc,char **argv)
{
    unsigned long delivered=0;
    DWORD started_at=GetTickCount();
    int player, rounds, waiting=0, stalled=0;
    if (argc!=5) return 2;
    fixture_code=argv[2];
    player=atoi(argv[3]);
    fixture_heading=(unsigned)player*16384u;
    rounds=atoi(argv[4]);
    loaded=1;
    if (player<1 || player>4 || rounds<1 || rounds>100 ||
        !oso_join("127.0.0.1",(unsigned short)atoi(argv[1]))) return 3;
    while (GetTickCount()-started_at<15000u*(unsigned)(rounds+1)) {
        unsigned long n;
        unsigned mask=player==2 ? 4u : 8u;
        oso_poll();
        n=oso_snapshot_tick();
        if (!oso_seat() && !oso_pending()) break;
        if (oso_seat() && oso_seat()!=player) return 4;
        if (oso_reconnecting()) {
            if (n || control) return 5;
            if (!waiting) { puts("RETRY"); fflush(stdout); waiting=1; }
        }
        if (n && n<delivered) return 6;
        if (n && n!=delivered) {
            const char *packet=oso_world_line();
            unsigned long tick_id;
            if (oso_reconnecting() || !ticket[0] || !guest_leases[player-1] ||
                !packet || strlen(packet)<7300 || sscanf(packet,"WORLD %lu",&tick_id)!=1 ||
                n!=tick_id || !strstr(packet,"1,Ray,Shell,0,2,3,4,5,6,")) return 7;
            int transfer=oso_level_changed(), restart=oso_restarted();
            printf("FRAME %lu %s %u %d %d\n",n,oso_level_request(),
                   guest_leases[player-1],transfer,restart);
            fflush(stdout);
            delivered=n;
            waiting=stalled=0;
        }
        if (player==2) {
            /* A jump held through a blackout must never become a new press
             * when input reacquires. Phase 75 is a genuinely new press. */
            if (oso_reconnecting() || oso_link_stalled() ||
                (n && n%120>=60 && n%120<=66) || (n && n%120==75)) mask |= 16u;
        }
        oso_send(mask,1);
        if (oso_link_stalled() && !stalled) {
            if (control || !n) return 8;
            printf("STALL %lu\n",n);
            fflush(stdout);
            stalled=1;
        }
        if (n==5184000ul+120ul*(unsigned)rounds) {
            oso_leave();
            puts("LEFT");
            fflush(stdout);
            return 0;
        }
        Sleep(3);
    }
    fprintf(stderr,"P%d stopped after %lu (%s)\n",player,delivered,oso_status());
    oso_leave();
    return 9;
}
