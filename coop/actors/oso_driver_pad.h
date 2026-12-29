/* Always.c after oso_key and oso_swap_pad. The progression cursor and
   shell are native actors, not party clones. Each has its own inertia. */
#ifndef OSO_DRIVER_PAD_H
#define OSO_DRIVER_PAD_H
#include "oso_driver_binding.h"
#include "oso_shell_ride.h"

extern int oso_hub_cursor_seat(void *actor);
static unsigned long oso_socket_generation[4];
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
static unsigned long oso_marker786_generation[4];
#endif

#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
unsigned long oso_lesson_connection(void) { return oso_socket_generation[0]; }
/* The relay commits drivers before presence. A returning remote owner can
 * therefore change the ready mask between the host's two reads. Prove only
 * the ongoing P1 lesson press; do not bind any seat, vehicle or new lesson. */
static unsigned long oso_lesson_split;

static int oso_lesson_driver_map(const char *level)
{
    return !_stricmp(level,"Bast_20") ||
        !_stricmp(level,"Learn_60") ||
        !_stricmp(level,"Plum_00") ||
        !_stricmp(level,"Rodeo_10") ||
        !_stricmp(level,"Water_10") ||
        !_stricmp(level,"Water_20") ||
        !_stricmp(level,"Whale_05");
}

static void oso_lesson_check_split(FILE *file)
{
    unsigned long gen[4]={0};
    int first,second,mask;
    if (!(oso_connected&1u) || ferror(file) || fseek(file,0,SEEK_SET)) return;
    first=fgetc(file);
    if (first<'1' || first>'9') return;
    mask=first-'0';
    second=fgetc(file);
    if (second>='0' && second<='9') {
        mask=mask*10+second-'0';
        second=fgetc(file);
    }
    if (second!=' ' || mask>15 || !(mask&1)) return;
    /* A guest JOIN assigns an owner even before its first heartbeat.
     * Read the proposed IDs privately, then validate the entire same handle
     * with the normal binding parser. Only P1's existing socket may be used. */
    unsigned long ids[4]={0};
    const char *players=getenv("OSO_PLAYERS");
    unsigned limit=players && !strcmp(players,"4") ? 15u :
                   players && !strcmp(players,"3") ? 7u : 3u;
    for (unsigned i=0;i<4;i++) {
        unsigned digits=0;
        int c;
        while ((c=fgetc(file))>='0' && c<='9') {
            unsigned d=(unsigned)(c-'0');
            if (++digits>10 || ids[i]>(UINT32_MAX-d)/10u) return;
            ids[i]=ids[i]*10u+d;
        }
        if (!digits || c!=' ' || (ids[i] && !(limit&(1u<<i)))) return;
        for (unsigned j=0;j<i;j++) if (ids[i] && ids[i]==ids[j]) return;
    }
    if (ids[0]!=oso_owners[0] ||
        ((unsigned)mask==oso_connected && !memcmp(ids,oso_owners,sizeof ids)) ||
        ferror(file) || fseek(file,0,SEEK_SET) ||
        !oso_driver_binding(file,(unsigned)mask,ids,gen)) return;
    /* Party.join allocates from the same increasing serial as reserve.
     * A new guest cannot predate the witnessed P1 socket or reuse an ID. */
    for (unsigned i=0;i<4;i++) {
        if (ids[i] && ids[i]!=oso_owners[i]) {
            if (ids[i]<=gen[0]) return;
            for (unsigned j=0;j<4;j++) if (ids[i]<=oso_owners[j]) return;
        }
        for (unsigned j=1;j<4;j++)
            if (gen[i] && gen[i]==oso_owners[j] && gen[i]!=ids[i]) return;
    }
    oso_lesson_split=gen[0];
}

int oso_lesson_split_fire(unsigned long connection)
{
    const OsoInputAge *a=oso_axis_sample(1);
    return !oso_socket_generation[0] && connection && connection==oso_lesson_split &&
        oso_player_actor(1) && a && a->valid && a->seen && a->seq && !a->age &&
        a->sampled && a->generation==connection && (a->raw&32u);
}
#endif
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
/* Only a current generation-bearing native sample may approve an I11.
 * The legacy two-field keyboard mailbox has no socket identity. */
int oso_lesson_fire(unsigned long connection)
{
    const OsoInputAge *a=oso_axis_sample(1);
    unsigned keys=0;
    return connection && a && a->sampled && a->generation==connection &&
        oso_bonus_sample(1,&keys)==connection && (keys&32u);
}
#elif defined(RAYMAN2_REGRESS) && defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
/* Before actor_tick the previous local seat can still exist in a new epoch. */
uint64_t oso_lesson_local_lease(unsigned long epoch)
{
    return epoch && epoch==oso_actor_epoch && oso_seat()==1 && oso_native.local==1 &&
        oso_native.hero && oso_native.hero==g_stEngineStructure.g_hMainActor &&
        oso_native.hero==oso_player_actor(1) && oso_native.localLease==oso_actor_generation(1)
        ? oso_native.localLease : 0;
}
#endif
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
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
    oso_lesson_split=0;
#endif
    memset(oso_socket_generation,0,sizeof oso_socket_generation);
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
    memset(oso_marker786_generation,0,sizeof oso_marker786_generation);
#endif

}

/* Delegated input and projectile handoffs need the actual socket.
   A partial write or simultaneous party change proves no rotation. */
static void oso_driver_connections(const char *level)
{
    FILE *f;
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
    oso_lesson_split=0;
#endif
    memset(oso_socket_generation,0,sizeof oso_socket_generation);
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
    memset(oso_marker786_generation,0,sizeof oso_marker786_generation);
#endif

#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
    static const char *const maps[]={
        "Bast_10", "Bast_20", "Bast_22", "Cask_10", "Cask_30",
        "Chase_10", "Chase_22", "Earth_10", "Earth_20", "Earth_30",
        "GLob_10", "GLob_20", "Helic_10", "Helic_20", "Ile_10",
        "Learn_30", "Learn_31", "Learn_40", "Learn_60", "Mine_10",
        "Morb_00", "Morb_10", "Morb_20", "Nave_10", "Nave_15",
        "Nave_20", "Plum_00", "Plum_10", "Plum_20", "Rodeo_10",
        "Seat_10", "Seat_11", "Ski_10", "Vulca_10", "Vulca_20",
        "Water_10", "Water_20", "Whale_00", "Whale_05", "Whale_10"
    };
    int marker=0;
    for (unsigned i=0;i<sizeof maps/sizeof maps[0];i++)
        if (!_stricmp(level,maps[i])) { marker=1; break; }
#endif
    if (_stricmp(level,"Mapmonde") && !oso_shell_active() && _stricmp(level,"Bonux") &&
        _stricmp(level,"Ski_10") && _stricmp(level,"Ski_60") && _stricmp(level,"Mine_10") &&
        _stricmp(level,"Rhop_10") && _stricmp(level,"Plum_10") && _stricmp(level,"Bast_20") &&
        _stricmp(level,"Morb_20") && _stricmp(level,"Water_10") &&
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
        _stricmp(level,"GLob_20") && _stricmp(level,"Learn_31") && _stricmp(level,"Learn_40") &&
        _stricmp(level,"Plum_00") && _stricmp(level,"Whale_00") &&
#endif
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
        !oso_lesson_driver_map(level) &&
#endif
        _stricmp(level,"Jail_20")) {
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
        if (marker) {
            FILE *snapshot=oso_actor_file("drivers.txt","rb");
            if (snapshot) {
                oso_driver_binding(snapshot,oso_connected,oso_owners,oso_marker786_generation);
                fclose(snapshot);
            }
        }
#endif
        return;
    } /* #18 I9: visitor's own JustPressed(21) */
    f=oso_actor_file("drivers.txt","rb");
    if (!f) return;
    if (oso_driver_binding(f,oso_connected,oso_owners,oso_socket_generation) &&
        oso_shell_active()) {
        for (unsigned i=0;i<4;i++) if (oso_socket_generation[i])
            oso_shell_connection(i+1,oso_owners[i],oso_socket_generation[i]);
    }
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST) && !defined(OSO_DIRECTOR_TEST)
    if (!oso_socket_generation[0] && oso_lesson_driver_map(level))
        oso_lesson_check_split(f);
#endif
#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)
    if (marker) memcpy(oso_marker786_generation,oso_socket_generation,sizeof oso_marker786_generation);
#endif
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
