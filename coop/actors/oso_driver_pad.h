/* Always.c after oso_key and oso_swap_pad. The progression cursor and
   shell are native actors, not party clones. Each has its own inertia. */
#ifndef OSO_DRIVER_PAD_H
#define OSO_DRIVER_PAD_H
#include "oso_driver_binding.h"
#include "oso_shell_ride.h"

extern int oso_hub_cursor_seat(void *actor);
static unsigned long oso_socket_generation[4];
static OSO_Pad *oso_borrowed_pad;
static struct {
    void *subject;
    unsigned long owner,connection;
    uint64_t lease;
    unsigned seat;
    OSO_Pad pad;
} oso_driver;

static void oso_driver_reset(void)
{
    memset(&oso_driver,0,sizeof oso_driver);
    memset(oso_socket_generation,0,sizeof oso_socket_generation);
}

/* Delegated input and projectile handoffs need the actual socket.
   A partial write or simultaneous party change proves no rotation. */
static void oso_driver_connections(const char *level)
{
    FILE *f;
    memset(oso_socket_generation,0,sizeof oso_socket_generation);
    if (_stricmp(level,"Mapmonde") && !oso_shell_active() && _stricmp(level,"Bonux") &&
        _stricmp(level,"Ski_10") && _stricmp(level,"Ski_60") && _stricmp(level,"Mine_10") &&
        _stricmp(level,"Rhop_10") && _stricmp(level,"Plum_10") && _stricmp(level,"Bast_20") &&
        _stricmp(level,"Morb_20") && _stricmp(level,"Water_10")) return;
    f=oso_actor_file("drivers.txt","rb");
    if (!f) return;
    if (oso_driver_binding(f,oso_connected,oso_owners,oso_socket_generation) &&
        oso_shell_active()) {
        for (unsigned i=0;i<4;i++) if (oso_socket_generation[i])
            oso_shell_connection(i+1,oso_owners[i],oso_socket_generation[i]);
    }
    fclose(f);
}

int oso_actor_key_state(int seat,unsigned bit)
{
    const OsoInputAge *a;
    if (seat<2 || seat>4 || !oso_player_actor(seat)) return 0;
    a=&oso_applied[seat-1];
    if (!a->valid || !a->sampled || !a->generation || a->age>=15 ||
        a->generation!=oso_socket_generation[seat-1] || !a->seq ||
        a->raw!=oso_actor_keys(seat)) return 0;
    return oso_seat_key(&oso_native,seat,bit);
}

/* Only P1's native keyboard can use the legacy two-field mailbox.
   A guest taking over the runner needs the current applied TIMED sample.
   Absence/expiry is not a physical release of a menu button. */
unsigned long oso_bonus_sample(unsigned seat,unsigned *keys)
{
    const OsoInputAge *a;
    unsigned long generation;
    if (seat<1 || seat>4 || !keys || !oso_player_actor((int)seat)) return 0;
    generation=oso_socket_generation[seat-1];
    a=oso_axis_sample(seat);
    if (!generation || !a || !a->valid || !a->seen || !a->seq || a->age>=15 ||
        ((seat!=1 || a->generation) && (!a->sampled || a->generation!=generation)) ||
        (seat!=1 && a->raw!=oso_actor_keys((int)seat))) return 0;
    *keys=a->raw;
    return generation;
}

/* A borrowed subject never inherits the last occupant's analog impulse.
   Seat one in this branch means a fully neutral pad, never P1's keyboard. */
static OSO_Pad *oso_driver_pad(void *actor,unsigned seat)
{
    uint64_t lease=oso_actor_generation((int)seat);
    unsigned long owner=oso_owner_id(seat-1),conn=oso_socket_generation[seat-1];
    if (seat==1 || actor!=oso_driver.subject || seat!=oso_driver.seat ||
        lease!=oso_driver.lease || owner!=oso_driver.owner || conn!=oso_driver.connection) {
        oso_reset_pad(&oso_driver.pad);
        oso_driver.subject=actor;
        oso_driver.seat=seat;
        oso_driver.owner=owner;
        oso_driver.connection=conn;
        oso_driver.lease=lease;
    }
    return &oso_driver.pad;
}
#endif
