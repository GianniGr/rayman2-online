#ifndef OSO_MOVIE_AUDIENCE_H
#define OSO_MOVIE_AUDIENCE_H

/* Preserve the fixed hero. A guest may resume the same actor or receive a
 * fresh one, but neither a socket nor an actor lease can roll backwards.
 * Keep the last active serials across vacancies. Only commit a full set. */
static int oso_movie_connections(void *hero,unsigned long token,unsigned *previous,
                                 unsigned long owner[4],uint64_t leases[4],
                                 unsigned long sockets[4],unsigned long *voters)
{
    unsigned mask=oso_active_roster();
    unsigned long owners[4],connection[4];
    uint64_t lease[4];
    extern FILE *oso_open_driver_snapshot(void);
    FILE *f;
    int ok;
    if (!mask || (mask&~15u) || ((mask^*previous)&(token ? 1u : 15u)) ||
        !(f=oso_open_driver_snapshot())) return 0;
    for (unsigned i=0;i<4;i++) owners[i]=oso_owner_id(i);
    ok=oso_driver_binding(f,mask,owners,connection);
    if (fclose(f) || !ok) return 0;
    for (unsigned i=0;i<4;i++) if (mask&(1u<<i)) {
        void *actor=oso_player_actor(i+1);
        lease[i]=oso_actor_generation(i+1);
        if (!actor || !lease[i] || (actor==hero)!=(i==0)) return 0;
        for (unsigned j=0;j<i;j++) if ((mask&(1u<<j)) &&
            (actor==oso_player_actor(j+1) || lease[i]==lease[j])) return 0;
        if (!token || !i) {
            if (owner[i]!=owners[i] || leases[i]!=lease[i] ||
                (sockets[i] && sockets[i]!=connection[i])) return 0;
        } else if (sockets[i]) {
            if (connection[i]<sockets[i] ||
                (!(*previous&(1u<<i)) && connection[i]==sockets[i])) return 0;
            if (owners[i]==owner[i]) {
                if (lease[i]!=leases[i]) return 0;
            } else if (owners[i]<=sockets[i] || lease[i]<=leases[i]) return 0;
        }
    }
    for (unsigned i=0;i<4;i++) if (mask&(1u<<i)) {
        owner[i]=owners[i];
        leases[i]=lease[i];
        sockets[i]=connection[i];
    }
    *previous=mask;
    if (voters) memcpy(voters,connection,sizeof connection);
    return 1;
}
#endif
