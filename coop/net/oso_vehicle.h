#ifndef OSO_VEHICLE_H
#define OSO_VEHICLE_H
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* VEHICLE tick id family model phase pilot owner passengers x y z
 *         a b c d e f animation hp maxhp
 * owner is the host actor identity, not a reconnect lease generation.
 * A positive tick with phase zero explicitly releases the vehicle. */
typedef struct OsoVehicleFrame {
    unsigned long tick;
    unsigned id, family, model, phase, pilot;
    uint32_t owner;
    unsigned passengers;
    float xyz[3];
    short axes[6];
    uint32_t animation;
    unsigned hp, maxhp;
} OsoVehicleFrame;

static inline unsigned oso_vehicle_members(const OsoVehicleFrame *f)
{
    return f->passengers | (f->pilot ? 1u<<(f->pilot-1) : 0u);
}

/* Same lengths and orthogonality tolerance as PLATFORM's oso_basis.
 * Use double accumulators: even three in-range squares can overflow int. */
static inline int oso_vehicle_basis(const short axes[6])
{
    const double unit=32767.*32767.;
    double xx=0,yy=0,xy=0;
    for (unsigned i=0;i<3;i++) {
        double x=axes[i],y=axes[i+3];
        xx+=x*x;
        yy+=y*y;
        xy+=x*y;
    }
    return fabs(xx-unit)<.002*unit && fabs(yy-unit)<.002*unit && fabs(xy)<.002*unit;
}

static inline int oso_vehicle_uint(const char **at, unsigned digits, uint32_t *value)
{
    const char *p=*at;
    uint32_t n=0;
    if (*p<'0' || *p>'9') return 0;
    while (*p>='0' && *p<='9') {
        unsigned d=(unsigned)(*p++-'0');
        if (!digits-- || n>(UINT32_MAX-d)/10u) return 0;
        n=n*10u+d;
    }
    *value=n;
    *at=p;
    return 1;
}

/* One-based personal ID, native family/model. Only Astro_10 starts in
 * flight. Astro_00 has the same numbers but a different fixed actor and
 * boards on foot. Never choose a shell profile from a packet alone. */
typedef struct {
    const char *level,*personal;
    int id,family,model,automatic;
} OsoShellProfile;
static const OsoShellProfile oso_shell_profiles[]={
    {"Rodeo_10","OLP_Obus1",19,13,18,0},
    {"Rodeo_40","OLP_Obus_1",34,16,22,0},
    {"Rodeo_60","OLP_Obus_1",15,11,14,0},
    {"Whale_05","XAP_MIC_Obus_Complexe_I1",23,15,21,0},
    {"Ile_10","MIC_ObusCavaleur",17,12,16,0},
    {"Astro_00","MIC_ObusViolent",14,11,13,0},
    {"Astro_10","fhf_ObusKiVole",14,11,13,1}
};

static inline const OsoShellProfile *oso_shell_profile(const char *level)
{
    if (!level) return NULL;
    for (unsigned i=0;i<sizeof oso_shell_profiles/sizeof *oso_shell_profiles;i++) {
        const char *a=level,*b=oso_shell_profiles[i].level;
        while (*a && toupper((unsigned char)*a)==toupper((unsigned char)*b)) { ++a; ++b; }
        if (!*a && !*b) return oso_shell_profiles+i;
    }
    return NULL;
}

static inline int oso_shell_tuple(const OsoShellProfile *p,unsigned id,unsigned family,unsigned model)
{
    return p && id==(unsigned)p->id && family==(unsigned)p->family && model==(unsigned)p->model;
}

/* These non-shell tuples have unique destinations. */
static inline const char *oso_vehicle_other_level(const OsoVehicleFrame *f)
{
    if (f->phase!=2) return NULL;
    if (f->id==19 && f->family==14 && f->model==18) return "Mine_10";
    if (f->id==24 && f->family==17 && f->model==22) return "Rhop_10";
    if (f->id==27 && f->family==14 && f->model==18) return "Ski_10";
    if (f->id==36 && f->family==20 && f->model==26) return "Ski_60";
    return NULL;
}

static inline int oso_vehicle_known(const OsoVehicleFrame *f)
{
    if (oso_vehicle_other_level(f)) return 1;
    for (unsigned i=0;i<sizeof oso_shell_profiles/sizeof *oso_shell_profiles;i++)
        if (oso_shell_tuple(oso_shell_profiles+i,f->id,f->family,f->model)) return 1;
    return 0;
}

/* The native line reader has already removed CR/LF. Check each separator
 * and decimal token: scanf's unsigned conversions also accept signs and
 * can silently wrap an overflowing owner into a different valid identity. */
static inline int oso_vehicle_decode(OsoVehicleFrame *out,const char *line)
{
    OsoVehicleFrame f={0};
    uint32_t header[8],hp,maxhp;
    if (!line || strncmp(line,"VEHICLE ",8)) return 0;
    line+=7;
    for (unsigned i=0;i<8;i++)
        if (*line++!=' ' || !oso_vehicle_uint(&line,10,&header[i])) return 0;
    f.tick=header[0];
    f.id=header[1];
    f.family=header[2];
    f.model=header[3];
    f.phase=header[4];
    f.pilot=header[5];
    f.owner=header[6];
    f.passengers=header[7];
    if (!f.tick || f.phase>3 || f.pilot>4 || f.passengers>15) return 0;
    if (!f.phase) {
        if (f.id || f.family || f.model) return 0;
    } else if (!oso_vehicle_known(&f)) return 0;
    if (f.pilot || f.owner || f.passengers) {
        if (f.phase<2 || !f.pilot || !f.owner ||
            (f.passengers & (1u<<(f.pilot-1)))) return 0;
    } else if (f.phase==2) return 0;

    for (unsigned i=0;i<3;i++) {
        char *end;
        if (*line++!=' ') return 0;
        size_t length=strspn(line,"0123456789.+-eE");
        if (!length || length>31u+(*line=='-' || *line=='+') || line[length]!=' ') return 0;
        double v=strtod(line,&end);
        if (end!=line+length || !isfinite(v) || fabs(v)>1e7 || (!f.phase && v!=0)) return 0;
        f.xyz[i]=(float)v;
        line=end;
    }
    for (unsigned i=0;i<6;i++) {
        uint32_t v;
        if (*line++!=' ') return 0;
        int negative=*line=='-';
        if (negative) ++line;
        if (!oso_vehicle_uint(&line,5,&v) || v>32767 || (!f.phase && v)) return 0;
        f.axes[i]=(short)(negative ? -(int)v : (int)v);
    }
    if (f.phase && !oso_vehicle_basis(f.axes)) return 0;
    if (*line++!=' ' || !oso_vehicle_uint(&line,10,&f.animation) ||
        *line++!=' ' || !oso_vehicle_uint(&line,3,&hp) || hp>255 ||
        *line++!=' ' || !oso_vehicle_uint(&line,3,&maxhp) || maxhp>255 || hp>maxhp || *line ||
        (!f.phase && (f.animation || hp || maxhp))) return 0;
    f.hp=hp;
    f.maxhp=maxhp;
    if (f.id==19 && f.family==14 && maxhp!=60) return 0;
    if (f.id==24 && (!hp || maxhp>110)) return 0;
    *out=f;
    return 1;
}

/* Like EXTRA, the optional companion precedes STATE. Never replace a
 * pending frame with an older or duplicate record, even on baseline replay. */
static inline int oso_vehicle_read(OsoVehicleFrame *pending,const char *line,unsigned long incoming)
{
    OsoVehicleFrame frame;
    if (!oso_vehicle_decode(&frame,line)) return 0;
    if (frame.tick>incoming && frame.tick>pending->tick) *pending=frame;
    return 1;
}

static inline void oso_vehicle_commit(OsoVehicleFrame *out,OsoVehicleFrame *pending,
                                      unsigned long paired_tick)
{
    *out=paired_tick && pending->tick==paired_tick ? *pending : (OsoVehicleFrame){0};
    *pending=(OsoVehicleFrame){0};
}
#endif
