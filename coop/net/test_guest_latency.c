/* Public guest state and UI signals under paced one-way packet loss. */
#define main transcript_main
#include "test_guest.c"
#undef main

int main(int argc,char **argv)
{
    DWORD started_at=GetTickCount();
    int alive=0, delayed=0, clear=0;
    char last[32]="";
    if (argc!=3) return 2;
    fixture_code=argv[2];
    loaded=1;
    if (!oso_join("127.0.0.1",(unsigned short)atoi(argv[1]))) return 3;
    while (GetTickCount()-started_at<30000u) {
        oso_poll();
        if (!oso_seat() && !oso_pending()) {
            puts(oso_status());
            return clear && !ticket[0] && !control && !oso_snapshot_tick() && !oso_reconnecting() &&
                   !strcmp(oso_status(),"Link lost - select Connect") ? 0 : 4;
        }
        const char *notice=oso_recovery_notice();
        if (strcmp(last,notice)) {
            if (strlen(notice)>=sizeof last) return 5;
            strcpy(last,notice);
            if (*last) puts(last);
        }
        if (oso_reconnecting() && (control || oso_snapshot_tick() || !*notice)) return 6;
        if (oso_restarted()) puts("RESTORED");
        if (oso_controls_delayed()) {
            if (!oso_snapshot_tick() || !alive || control || oso_link_stalled() || clear) return 7;
            if (!delayed) puts("INPUT DELAY");
            delayed=1;
        }
        oso_send(delayed ? 20u : 4u,1);
        if (control & 16u) return 8;
        if (oso_controls_delayed() && control) return 9;
        if (oso_sampled_input() && !alive) {
            puts("ACK");
            alive=1;
        }
        if (delayed && !clear && !oso_controls_delayed() && control==4u) {
            puts("CLEAR");
            clear=1;
        }
        fflush(stdout);
        Sleep(5);
    }
    return 10;
}
