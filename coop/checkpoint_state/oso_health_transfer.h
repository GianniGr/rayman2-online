#ifndef OSO_HEALTH_TRANSFER_H
#define OSO_HEALTH_TRANSFER_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* OSP3 suffix before the entry checksum. Only the byte codec defines the
 * layout; never persist the in-memory structs (alignment, padding). */
#define OSO_HEALTH_BYTES 56u
typedef struct { uint8_t h,c,l,b; } OsoHealth;
typedef struct { uint32_t owner; OsoHealth health; } OsoHealthRow;
typedef struct {
    uint8_t presence, continuation;
    uint64_t epoch;
    OsoHealth fixed;
    OsoHealthRow row[4]; /* bit i and row[i] describe seat i+1 */
} OsoHealthTransfer;

static int oso_health_valid(const OsoHealth *hp)
{
    return hp && hp->h && hp->h<=hp->c && hp->c<=hp->l &&
           hp->l==110 && hp->b<=hp->c;
}

static int oso_health_transfer_valid(const OsoHealthTransfer *data)
{
    unsigned i,j;
    if (!data || !data->epoch || data->presence>15 ||
        (data->continuation & ~data->presence) || !oso_health_valid(&data->fixed))
        return 0;
    for (i=0;i<4;i++) {
        const OsoHealthRow *row=&data->row[i];
        const OsoHealth *hp=&row->health;
        if (!(data->presence & (1u<<i))) {
            if (row->owner || hp->h || hp->c || hp->l || hp->b) return 0;
            continue;
        }
        if (!row->owner || !oso_health_valid(hp)) return 0;
        for (j=0;j<i;j++) if (row->owner==data->row[j].owner) return 0;
        if (!i && (hp->h!=data->fixed.h || hp->c!=data->fixed.c ||
                   hp->l!=data->fixed.l || hp->b!=data->fixed.b)) return 0;
    }
    return 1;
}

static void oso_health_put(uint8_t *p, const OsoHealth *hp)
{
    p[0]=hp->h;
    p[1]=hp->c;
    p[2]=hp->l;
    p[3]=hp->b;
}

static void oso_health_get(OsoHealth *hp, const uint8_t *p)
{
    hp->h=p[0];
    hp->c=p[1];
    hp->l=p[2];
    hp->b=p[3];
}

/* <4sBBBBQ4B, four <I4B rows, four reserved zero bytes. */
static int oso_health_encode(uint8_t *dst, size_t size, const OsoHealthTransfer *data)
{
    uint8_t bytes[OSO_HEALTH_BYTES]={0};
    unsigned i,j;
    if (!dst || size!=sizeof bytes || !oso_health_transfer_valid(data)) return 0;
    memcpy(bytes,"OHP1",4);
    bytes[4]=data->presence;
    bytes[5]=data->continuation;
    for (i=0;i<8;i++) bytes[8+i]=(uint8_t)(data->epoch>>(8*i));
    oso_health_put(bytes+16,&data->fixed);
    for (i=0;i<4;i++) {
        uint8_t *p=bytes+20+8*i;
        for (j=0;j<4;j++) p[j]=(uint8_t)(data->row[i].owner>>(8*j));
        oso_health_put(p+4,&data->row[i].health);
    }
    memcpy(dst,bytes,sizeof bytes);
    return 1;
}

static int oso_health_decode(OsoHealthTransfer *out, const uint8_t *src, size_t size)
{
    OsoHealthTransfer data={0};
    unsigned i,j;
    if (!out || !src || size!=OSO_HEALTH_BYTES || memcmp(src,"OHP1",4) ||
        src[6] || src[7] || src[52] || src[53] || src[54] || src[55]) return 0;
    data.presence=src[4];
    data.continuation=src[5];
    for (i=0;i<8;i++) data.epoch|=(uint64_t)src[8+i]<<(8*i);
    oso_health_get(&data.fixed,src+16);
    for (i=0;i<4;i++) {
        const uint8_t *p=src+20+8*i;
        for (j=0;j<4;j++) data.row[i].owner|=(uint32_t)p[j]<<(8*j);
        oso_health_get(&data.row[i].health,p+4);
    }
    if (!oso_health_transfer_valid(&data)) return 0;
    *out=data;
    return 1;
}

#endif
