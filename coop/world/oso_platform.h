#ifndef OSO_PLATFORM_H
#define OSO_PLATFORM_H
#include <errno.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Two unit axes determine a proper rotation. Keep the engine's scale separate. */
#define OSO_PLATFORM_CAP 160
typedef struct { long id; short v[6]; int riders; } OsoRotation;

/* Transient guest state. No object address is serialized or retained
 * across world applications. A missing companion conveys no dismount. */
typedef struct {
    unsigned long tick;
    unsigned announced;
    void *support[4];
    /* A resolved, actively tagged platform that is still the local
       parent. A zero ID means unknown, even if other rows carry R0. */
    long local_id[4];
    void *local_parent[4];
} OsoPassengerFrame;

static unsigned oso_platform_passengers(void *const supports[4],void *platform)
{
    unsigned mask=0;
    if (platform) for (unsigned i=0;i<4;i++)
        if (supports[i]==platform) mask|=1u<<i;
    return mask;
}

static int oso_platform_riding(const OsoPassengerFrame *frame,unsigned long tick,unsigned seat)
{
    return tick && tick==frame->tick && seat>=1 && seat<=4 &&
           (frame->announced & (1u<<(seat-1)));
}

#ifdef OSO_PLATFORM_ENGINE
/* The next MEC platform pass transports every attached actor by the change
 * from its previous matrix. The guest places confirmed riders in the new
 * world coordinates immediately. Consume that same correction now so the
 * next native collision pass applies only subsequent platform motion. */
static int oso_platform_rebase(const OsoPassengerFrame *frame,HIE_tdstSuperObject *so,
                               DNM_tdstDynamics *dyn,unsigned long tick)
{
    unsigned matched=0,live;
    HIE_tdstSuperObject *child;
    if (!so || !dyn || DNM_M_bDynamicsIsInit(dyn) || !MEC_fn_bIsBaseMechanic(dyn) ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_scene_active() ||
        oso_control_sequence() || oso_encounter_held() || oso_team_wipe() ||
        oso_reconnecting() || oso_party_paused()) return 0;
    live=oso_roster() & ~(unsigned)oso_dead() & 15u;
    for (child=so->hFirstElementDyn; child; child=child->hNextBrotherDyn) {
        int i;
        float target[3];
        DNM_tdstDynamics *rider;
        if (child->ulTypeOfLinkedObject!=HIE_C_ulActor) continue;
        /* An NPC or another locally predicted rider also needs the native
           delta. Fall back for the entire parent if any child is uncertain. */
        for (i=0;i<4;i++) if (frame->support[i]==so && frame->local_parent[i]==so &&
            oso_platform_riding(frame,tick,i+1) && (live&(1u<<i)) &&
            oso_player_actor(i+1)==child) break;
        if (i==4 || !oso_actor_generation(i+1) || child->hFatherDyn!=so ||
            !child->hGlobalMatrix || !child->hLocalMatrix || HIE_fn_SO_bIsSuperimposed(child) ||
            !oso_position(i+1,target)) return 0;
        rider=fn_p_stDynamGetDynamicsSO(child);
        if (!rider || !DNM_M_bDynamicsIsComplexSize(rider) || DNM_M_bDynamicsIsInit(rider) ||
            !MEC_fn_bIsBaseMechanic(rider) || DNM_M_bDynamicsIsLockPlatform(rider) ||
            DNM_M_hDynamicsGetPlatformSO(rider)!=so) return 0;
        matched|=1u<<i;
    }
    if (!matched) return 0;
    MEC_fn_vImposeActorMatrix(so);
    MTH3D_M_vNullVector(DNM_M_pDynamicsGetAddTranslation(dyn));
    DNM_M_vDynamicsSetImposeTranslation(dyn,0);
    DNM_M_vDynamicsSetImposeRotation(dyn,0);
    DNM_M_vDynamicsSetComputeInvertMatrix(dyn,1);
    return 1;
}
#endif

static double oso_dot3(const double *x,const double *y)
{
    return x[0]*y[0]+x[1]*y[1]+x[2]*y[2];
}

static void oso_cross3(const double *x,const double *y,double *z)
{
    z[0]=x[1]*y[2]-x[2]*y[1];
    z[1]=x[2]*y[0]-x[0]*y[2];
    z[2]=x[0]*y[1]-x[1]*y[0];
}

/* Reject non-rotations. Re-orthogonalize after rounding to signed 16-bit. */
static int oso_basis(double v[9])
{
    double *x=v,*y=v+3,*z=v+6;
    double xx=oso_dot3(x,x),yy=oso_dot3(y,y),xy=oso_dot3(x,y);
    if (!(fabs(xx-1)<.002 && fabs(yy-1)<.002 && fabs(xy)<.002)) return 0;
    for (int i=0;i<3;i++) x[i]/=sqrt(xx);
    xy=oso_dot3(x,y);
    for (int i=0;i<3;i++) y[i]=(y[i]-xy*x[i])/sqrt(yy-xy*xy);
    oso_cross3(x,y,z);
    return 1;
}

static int oso_rotation_pack(short q[6],const double input[9])
{
    double v[9];
    memcpy(v,input,sizeof v);
    if (!oso_basis(v)) return 0;
    for (int i=6;i<9;i++) if (!(fabs(input[i]-v[i])<.002)) return 0;
    for (int i=0;i<6;i++) q[i]=(short)round(v[i]*32767.);
    return 1;
}

static int oso_rotation_unpack(double v[9],const short q[6])
{
    for (int i=0;i<6;i++) v[i]=q[i]/32767.;
    return oso_basis(v);
}

/* After every actual platform, append a fixed actor's two axes if they
 * still fit. No rider field, including R0, belongs to an enemy pose. */
static inline int oso_append_facing(char *line,int capacity,int *used,int *count,long id,const short q[6])
{
    char row[72];
    double v[9];
    int bytes;
    if (*count>=OSO_PLATFORM_CAP || *used<0 || *used>=capacity ||
        id<1 || id>1000000 || !oso_rotation_unpack(v,q)) return 0;
    for (int i=0;i<6;i++) if (q[i]<-32767) return 0;
    bytes=snprintf(row,sizeof row," %ld,%d,%d,%d,%d,%d,%d",
                   id,q[0],q[1],q[2],q[3],q[4],q[5]);
    if (bytes<=0 || bytes>=(int)sizeof row || bytes>=capacity-*used) return 0;
    memcpy(line+*used,row,bytes+1);
    *used+=bytes;
    ++*count;
    return 1;
}

static int oso_read_int(const char **p, long lo, long hi, long *v)
{
    char *end;
    errno = 0;
    if (!((**p >= '0' && **p <= '9') || **p == '-')) return 0;
    *v = strtol(*p, &end, 10);
    if (errno || *p == end || *v < lo || *v > hi) return 0;
    *p = end;
    return 1;
}

/* Parse a complete companion before applying any platform transform. */
static int oso_rotation_frame(const char *p, unsigned long tick, OsoRotation *out)
{
    char prefix[32];
    long count, value;
    unsigned occupied=0;
    int n = snprintf(prefix,sizeof prefix,"PLATFORM %lu ",tick);
    if (!p || !tick || strncmp(p,prefix,n)) return 0;
    p+=n;
    if (!oso_read_int(&p,1,OSO_PLATFORM_CAP,&count)) return 0;
    for (int i=0;i<count;i++) {
        double v[9];
        if (*p++!=' ' || !oso_read_int(&p,1,1000000,&out[i].id)) return 0;
        for (int j=0;j<i;j++) if (out[j].id==out[i].id) return 0;
        for (int j=0;j<6;j++) {
            if (*p++!=',' || !oso_read_int(&p,-32767,32767,&value)) return 0;
            out[i].v[j]=(short)value;
        }
        out[i].riders=-1;
        if (*p==',' && p[1]=='R') {
            p+=2;
            if (*p<'0' || *p>'9' || (*p=='0' && p[1]>='0' && p[1]<='9') ||
                !oso_read_int(&p,0,15,&value) || (occupied & (unsigned)value)) return 0;
            occupied|=(unsigned)value;
            out[i].riders=(int)value;
        }
        if (!oso_rotation_unpack(v,out[i].v)) return 0;
    }
    if (*p=='\r') ++p;
    if (*p=='\n') ++p;
    return *p ? 0 : (int)count;
}
#endif
