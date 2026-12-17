/* Exercise the real recovery -> driver -> publisher -> decoder boundary.
 * The other maps' selectors are all off in this Rhop fixture. */
#include "../net/oso_vehicle.h"
#include <stdarg.h>
typedef struct { int lState; } IPT_tdstEntryElement;
static struct {
    IPT_tdstEntryElement *d_stEntryElementArray;
    unsigned ulNumberOfEntryElement;
} IPT_g_hInputStructure;
static unsigned oso_bound_key(IPT_tdstEntryElement *e) { (void)e; return 0; }
static int oso_scene_active(void) { return !!oso_cut; }
#define OSO_RAZOR_DRIVER_IMPLEMENTATION
#include "../actors/oso_razor_driver.h"
#undef OSO_RAZOR_DRIVER_IMPLEMENTATION

enum { GAM_C_Active=4, OSO_MINE_LANDING, OSO_SKI_LANDING, OSO_SHELL_LANDING,
       OSO_SHELL_BLOCKED, OSO_SHELL_RIDING };
static struct { unsigned phase; HIE_tdstSuperObject *ship; } oso_mine;
static struct { unsigned phase; HIE_tdstSuperObject *skier; } oso_ski;
static struct { unsigned phase,crash; HIE_tdstSuperObject *shell; } oso_ride;
#define oso_director_map_equal(x,y) (!strcmp(x,y))
#define oso_shell_map() 0
#define oso_ski_map() 0
#define oso_mine_map() 0
#define oso_mine_active() 0
#define oso_mine_hero(x) 0
#define oso_mine_snapshot_pilot() 0
#define oso_ski_active() 0
#define oso_ski_fixed(x,i,f,m) 0
#define oso_ski_snapshot_pilot() 0
#define oso_shell_active() 0
#define oso_shell_behavior(x,p,m) 0
#define oso_shell_hero(x) 0
#define oso_shell_snapshot_pilot(x) 0
#define oso_combat_roster() mask
typedef MTH3D_tdstVector POS_tdstCompletePosition;
static POS_tdstCompletePosition position={-60,7,-449};
#define HIE_fn_hGetSuperObjectGlobalMatrix(x) ((x)==a+24 ? &position : NULL)
#define POS_fn_p_stGetTranslationVector(x) (x)
#define oso_coord(v) isfinite(v)
static int oso_read_basis(POS_tdstCompletePosition *m,short axes[6])
{
    assert(m==&position);
    memset(axes,0,6*sizeof *axes);
    axes[0]=axes[4]=32767;
    return 1;
}
unsigned oso_vehicle_anim(void *actor) { assert(actor==a+24); return 42; }
/* Capture at most one native row in memory (MinGW tmpfile can require
 * write access to the drive root). Keep the actual format and decoder. */
static char row[256];
static int capture_row(FILE *out,const char *format,...)
{
    int n;
    va_list args;
    assert(out==stdout && !row[0]);
    va_start(args,format);
    n=vsnprintf(row,sizeof row,format,args);
    va_end(args);
    assert(n>0 && (size_t)n<sizeof row && row[n-1]=='\n');
    row[n-1]=0;
    return n;
}
#define fprintf capture_row
#include "../actors/oso_vehicle_publish.h"
#undef fprintf

static void observe(int phase,unsigned pilot,unsigned others)
{
    OsoVehicleFrame frame;
    row[0]=0;
    oso_publish_vehicle(stdout,STEP);
    if (phase<0) assert(!row[0]);
    else {
        assert(oso_vehicle_decode(&frame,row) && frame.tick==STEP && frame.phase==(unsigned)phase);
        assert(frame.pilot==pilot && frame.passengers==others);
        if (phase) {
            assert(frame.owner==owner[pilot-1] && !strcmp(oso_vehicle_other_level(&frame),"Rhop_10"));
            assert(frame.animation==42 && frame.xyz[2]==-449 && frame.hp==30);
        }
    }
}

static void steer(unsigned seat,unsigned keys)
{
    OsoSeatFrame f=prepare();
    OsoInputAge applied[4]={{0}};
    unsigned bit=oso_seat_bit(seat);
    assert(!(f.ready&14u));
    oso_razor_driver_prepare(&seats,&f,original_ready,generation);
    assert((f.ready&14u)==bit);
    f.keys[seat-1]=keys;
    applied[seat-1]=(OsoInputAge){STEP,generation[seat-1],0,1,1,1,keys,0};
    assert(oso_razor_recovery_apply(&seats,&f)==1);
    oso_razor_driver_applied(&f,applied,applied);
    assert(oso_razor_recovery_staged(guest+seat-1));
    assert(oso_razor_pilot()==seat && MAIN==a+24 && seats.hero==a+1);
}

static void flight_roundtrip(void)
{
    unsigned mode;
    setup(10); /* sparse P2/P4, P1 is only the native template */
    observe(0,0,0);
    movie();
    observe(-1,0,0);
    queue(0);
    observe(-1,0,0);
    MAIN=NEXT;
    NEXT=NULL;
    a[24].reflex=3;
    steer(2,0);
    assert(oso_razor_driver_route(a+24,0,&mode)==1);
    observe(2,2,8);
    presence(2,202,202); /* P3 arrived in flight; no physical allocation */
    steer(2,8);
    assert(oso_razor_driver_route(a+24,0,&mode)==2 && !seats.slot[2].actor);
    observe(2,2,8);
    generation[1]=0;
    observe(-1,0,0);
    presence(1,101,0);
    steer(4,0);
    observe(2,4,0);
    steer(4,32);
    assert(oso_razor_driver_route(a+24,0,&mode)==4);
    dismount();
    observe(-1,0,0);
    ground=1;
    for (unsigned i=0;i<11;i++) tick();
    observe(-1,0,0);
    tick();
    observe(0,0,0);
    assert(seats.slot[2].actor && !oso_razor_vehicle());
    oso_razor_driver_reset();
}
