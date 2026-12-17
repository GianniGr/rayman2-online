#ifndef OSO_WIPE_H
#define OSO_WIPE_H

/* Windows host, after P76. Codec operates only on caller-owned staging data.
 * The ordinary native pair/entry validator and actor preflight are mandatory. */
#include <windows.h>
#include <wincrypt.h>
#include "oso_health_transfer.h"
#pragma comment(lib,"advapi32.lib")

#define OSO_WIPE_BYTES 132u
typedef struct {
    uint8_t level[16],magic[4],digest[32];
    uint32_t key,word;
    OsoHealthTransfer health;
} OsoWipeBase;

typedef struct {
    OsoWipeBase base;
    uint8_t valid,n,steps[4];
} OsoWipeTrace;

typedef struct {
    uint32_t word;
    OsoHealthTransfer health;
    OsoWipeTrace next; /* carry verified losses across another wipe of this base */
} OsoWipePlan;

static uint32_t oso_wipe_u32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

static void oso_wipe_put(uint8_t *p,uint32_t x)
{
    unsigned i;
    for (i=0;i<4;i++) p[i]=(uint8_t)(x>>(8*i));
}

static uint32_t oso_wipe_fnv(const uint8_t *p,size_t n)
{
    uint32_t h=2166136261u;
    while (n--) h=(h ^ *p++)*16777619u;
    return h;
}

/* Read only from the same raw generation as the digest, never live World.
 * The native reader still owns complete registration and binding checks. */
static int oso_wipe_cell(const uint8_t *state,size_t size,int full,uint32_t *word)
{
    const unsigned widths[]={12,16,24};
    uint32_t count=oso_wipe_u32(state+52),n,i;
    size_t pos=56;
    int found=0;
    if (count>512 || (!full && count)) return 0;
    pos+=12*count;
    for (i=0;i<(full ? 3u : 1u);i++) {
        if (pos>size-4) return 0;
        n=oso_wipe_u32(state+pos);
        if (n>8192 || (!full && n)) return 0;
        pos+=4+n*widths[i];
    }
    if (pos>size-4) return 0;
    n=oso_wipe_u32(state+pos);
    pos+=4;
    if (n<52 || n>2048 || (!full && n!=52) ||
        pos+28*n+(full ? count+4 : 0)+60!=size) return 0;
    for (i=0;i<n;i++,pos+=28) {
        const uint8_t *r=state+pos;
        if (oso_wipe_u32(r)!=3 || r[12]!=42 || r[13] || r[23]!=31) continue;
        if (found || r[14]!=4 || r[15] || oso_wipe_u32(r+16)!=21 ||
            r[20]!=0x84 || r[21]!=0x50 || r[22]!=1) return 0;
        *word=oso_wipe_u32(r+24);
        found=1;
    }
    return found;
}

/* Hash the very buffers validated for commit. Position includes its exact
 * newline(s); do not hash a reformatted sscanf result or re-open a path. */
static int oso_wipe_seed(OsoWipeTrace *out,const uint8_t *row,size_t nr,
                         const uint8_t *state,size_t ns)
{
    HCRYPTPROV provider=0;
    HCRYPTHASH hash=0;
    DWORD len=32;
    OsoWipeTrace t={0};
    int ok;
    if (!out) return 0;
    out->valid=0;
    if (!state || ns<116 || ns>UINT32_MAX ||
        (nr ? (!row || nr>=512 || row[nr-1]!='\n' || memcmp(state,"OSC8",4))
            : memcmp(state,"OSP3",4)) ||
        state[19] || !state[4] || !oso_wipe_u32(state+36) ||
        oso_wipe_fnv(state,ns-4)!=oso_wipe_u32(state+ns-4) ||
        !oso_wipe_cell(state,ns,nr!=0,&t.base.word) ||
        !oso_health_decode(&t.base.health,state+ns-60,56)) return 0;
    ok=CryptAcquireContextW(&provider,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT) &&
       CryptCreateHash(provider,CALG_SHA_256,0,0,&hash) &&
       (!nr || CryptHashData(hash,row,(DWORD)nr,0)) &&
       CryptHashData(hash,state,(DWORD)ns,0) &&
       CryptGetHashParam(hash,HP_HASHVAL,t.base.digest,&len,0) && len==32;
    if (hash) CryptDestroyHash(hash);
    if (provider) CryptReleaseContext(provider,0);
    if (!ok) return 0;
    memcpy(t.base.level,state+4,16);
    memcpy(t.base.magic,state,4);
    t.base.key=oso_wipe_u32(state+36);
    t.valid=1;
    *out=t;
    return 1;
}

static unsigned oso_wipe_bits(const OsoWipeTrace *t)
{
    return t->n ? t->steps[t->n-1] : t->base.word & 6u;
}

/* One call per completed, accepted operation. Flag every other writer
 * with loss=0; a discontinuity poisons this anchor until a fresh safe save. */
static int oso_wipe_change(OsoWipeTrace *t,uint32_t before,uint32_t after,int loss)
{
    unsigned a=before&6u,b=after&6u;
    if (!t || !t->valid) return 0;
    if (t->n>3 || a!=oso_wipe_bits(t)) { t->valid=0; return 0; }
    if (a==b) return 1;
    if (!loss || t->n==3 || !a || (b && !(a==6 && b==2) && !(a==2 && b==4))) {
        t->valid=0;
        return 0;
    }
    t->steps[t->n++]=(uint8_t)b;
    return 1;
}

static int oso_wipe_hex(uint8_t *dst,size_t n,const char *s)
{
    size_t i;
    if (!s || strlen(s)!=2*n) return 0;
    for (i=0;i<2*n;i++) {
        const char *digits="0123456789abcdef",*p=strchr(digits,s[i]);
        if (!p) return 0;
        if (!(i&1)) dst[i/2]=(uint8_t)((p-digits)<<4);
        else dst[i/2]|=(uint8_t)(p-digits);
    }
    return 1;
}

/* Common prefix from independently verified current host context. */
static int oso_wipe_prefix(uint8_t *p,const char *run,uint64_t epoch,
                            const OsoWipeBase *base,uint32_t wipe,unsigned active)
{
    unsigned i;
    if (!base || !epoch || epoch!=base->health.epoch || !base->key || base->key>=wipe ||
        !active || active>15 || (active & ~base->health.continuation) ||
        !oso_health_transfer_valid(&base->health) || !oso_wipe_hex(p+4,16,run)) return 0;
    for (i=0;i<8;i++) p[20+i]=(uint8_t)(epoch>>(8*i));
    memcpy(p+28,base->level,16);
    oso_wipe_put(p+44,base->key);
    oso_wipe_put(p+48,wipe);
    memcpy(p+52,base->magic,4);
    memcpy(p+56,base->digest,32);
    p[88]=(uint8_t)active;
    return 1;
}

/* death and zero come exclusively from a successful P81 oso_death_wipe. */
static int oso_wipe_export(uint8_t out[OSO_WIPE_BYTES],const OsoWipeTrace *t,
                           const char *run,uint64_t epoch,uint32_t wipe,unsigned active,
                           uint32_t live_word,const OsoHealthRow death[4],unsigned zero)
{
    uint8_t raw[OSO_WIPE_BYTES]={0};
    unsigned i;
    if (!out || !death || !t || !t->valid || t->n>3 || (zero & ~active) ||
        (live_word&6u)!=oso_wipe_bits(t) ||
        !oso_wipe_prefix(raw,run,epoch,&t->base,wipe,active)) return 0;
    memcpy(raw,"OWE1",4);
    raw[89]=(uint8_t)zero;
    raw[90]=(uint8_t)(t->base.word & 6u);
    raw[91]=t->n;
    memcpy(raw+92,t->steps,t->n);
    for (i=0;i<4;i++) {
        const OsoHealthRow *old=&t->base.health.row[i];
        const OsoHealth *hp=&death[i].health;
        if (!(active & (1u<<i))) {
            if (death[i].owner || hp->h || hp->c || hp->l || hp->b) return 0;
            continue;
        }
        if (death[i].owner!=old->owner || !oso_health_valid(hp) ||
            hp->c!=old->health.c || hp->l!=old->health.l ||
            ((zero & (1u<<i)) && hp->h!=hp->b)) return 0;
        oso_wipe_put(raw+96+8*i,death[i].owner);
        oso_health_put(raw+100+8*i,hp);
    }
    oso_wipe_put(raw+128,oso_wipe_fnv(raw,128));
    memcpy(out,raw,sizeof raw);
    return 1;
}

/* Call only on the final selected path (never preview). One process-static
 * attempted flag shared by entry, primary and previous. Rejection is terminal.
 * owners are fresh, authenticated destination identities, not the evidence. */
static int oso_wipe_claim(int *attempted,OsoWipePlan *out,const OsoWipeTrace *safe,
                          const char *delta,const char *run,uint64_t epoch,uint32_t tick_base,
                          unsigned ready,const uint32_t owners[4])
{
    uint8_t raw[OSO_WIPE_BYTES],prefix[89]={0};
    OsoWipePlan plan={0};
    unsigned i,active;
    if (!attempted || *attempted) return 0;
    *attempted=1;
    memcpy(prefix,"OWD1",4);
    if (!out || !owners || !safe || !safe->valid || safe->n ||
        !oso_wipe_hex(raw,sizeof raw,delta)) return 0;
    /* A socket may drop even after ticket issuance. Validate all victims,
     * including held owners, before health resolution stages any late bind. */
    active=raw[88];
    if (!ready || (ready & ~active) ||
        !oso_wipe_prefix(prefix,run,epoch,&safe->base,tick_base,active) ||
        memcmp(raw,prefix,sizeof prefix) || oso_wipe_u32(raw+128)!=oso_wipe_fnv(raw,128) ||
        (raw[89] & ~active) || raw[90]!=(safe->base.word&6u) || raw[91]>3) return 0;
    plan.next=*safe;
    for (i=0;i<4;i++) {
        unsigned b=raw[92+i];
        if (i>=raw[91]) {
            if (b) return 0;
        } else if (b>6 || (b&1u) || b==oso_wipe_bits(&plan.next) ||
                   !oso_wipe_change(&plan.next,oso_wipe_bits(&plan.next),b,1)) return 0;
    }
    plan.word=(safe->base.word & ~6u) | oso_wipe_bits(&plan.next);
    plan.health=safe->base.health;
    for (i=0;i<4;i++) {
        OsoHealthRow *r=&plan.health.row[i];
        const uint8_t *p=raw+96+8*i;
        if (!(active & (1u<<i))) {
            if (oso_wipe_u32(p) || oso_wipe_u32(p+4)) return 0;
            continue;
        }
        if (owners[i]!=r->owner || oso_wipe_u32(p)!=r->owner ||
            p[5]!=r->health.c || p[6]!=r->health.l ||
            ((raw[89] & (1u<<i)) && p[4]!=p[7])) return 0;
        oso_health_get(&r->health,p+4);
        if (!i) plan.health.fixed=r->health;
    }
    if (!oso_health_transfer_valid(&plan.health)) return 0;
    *out=plan;
    return 1;
}
#endif
