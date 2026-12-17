/* Standalone C fixture. No Windows, engine or save files required. */
#include <assert.h>
#include <stdio.h>
#include "oso_health_transfer.h"

/* Python struct.pack("<4sBBBBQ4B", ...) + 4 * "<I4B" + bytes(4).
 * P3 missing, P2 not continuing. H and B deliberately differ. */
static const uint8_t golden[56]={
    'O','H','P','1',11,9,0,0,
    0x10,0x32,0x54,0x76,0x98,0xba,0xdc,0xfe,27,30,110,12,
    0x50,0x60,0x70,0x80,27,30,110,12,
    4,3,2,1,1,1,110,0,
    0,0,0,0,0,0,0,0,
    255,255,255,255,110,110,110,110,
    0,0,0,0
};

static void reject(const uint8_t *bytes, size_t size)
{
    OsoHealthTransfer data;
    uint8_t before[sizeof data];
    memset(&data,0xa5,sizeof data);
    memcpy(before,&data,sizeof data);
    assert(!oso_health_decode(&data,bytes,size));
    assert(!memcmp(before,&data,sizeof data));
}

int main(void)
{
    static const uint8_t mutations[][2]={
        {0,'X'},{3,'2'},{4,27},{5,13},{5,128},{6,1},{7,1},
        {16,0},{16,31},{17,0},{17,111},{18,109},{18,111},{19,31},
        {24,26},{25,31},{27,27}, /* valid values, wrong P1 alias */
        {32,0},{32,2},{33,0},{33,111},{34,111},{35,2},
        {52,1},{53,1},{54,1},{55,1}
    };
    uint8_t wire[57]={0}, saved[57];
    OsoHealthTransfer data,copy;
    unsigned i,m,k;
    assert(OSO_HEALTH_BYTES==sizeof golden);
    assert(oso_health_decode(&data,golden,sizeof golden));
    assert(data.epoch==UINT64_C(0xfedcba9876543210));
    assert(data.presence==11 && data.continuation==9);
    assert(data.fixed.h==27 && data.fixed.c==30 && data.fixed.l==110 && data.fixed.b==12);
    assert(data.row[0].owner==0x80706050u && data.row[1].owner==0x01020304u);
    assert(data.row[1].health.h==1 && !data.row[1].health.b &&
           !data.row[2].owner && data.row[3].owner==UINT32_MAX);
    assert(oso_health_encode(wire+1,56,&data) && !memcmp(wire+1,golden,56));
    assert(oso_health_decode(&copy,wire+1,56));
    for (i=0;i<56;i++) reject(golden,i);
    reject(wire,57);
    reject(NULL,56);
    assert(!oso_health_decode(NULL,golden,56));
    for (i=0;i<sizeof mutations/sizeof *mutations;i++) {
        memcpy(wire,golden,56);
        wire[mutations[i][0]]=mutations[i][1];
        reject(wire,56);
    }
    for (i=36;i<44;i++) {
        memcpy(wire,golden,56);
        wire[i]=1;
        reject(wire,56);
    }
    memcpy(wire,golden,56);
    memset(wire+8,0,8);
    reject(wire,56);
    memcpy(wire,golden,56);
    memset(wire+44,0,4);
    reject(wire,56);
    memcpy(wire+44,wire+28,4);
    reject(wire,56);

    /* Every sparse roster, including fixed-only and absent P1. Invalid
     * captures must leave even a reused output buffer untouched. */
    for (m=0;m<16;m++) {
        OsoHealthTransfer roster={0};
        roster.epoch=UINT64_MAX;
        roster.fixed=data.fixed;
        roster.presence=(uint8_t)m;
        for (i=0;i<4;i++) if (m & (1u<<i)) {
            roster.row[i].owner=i+1;
            roster.row[i].health=data.fixed;
            roster.row[i].health.h-=(uint8_t)i;
        }
        for (k=0;k<16;k++) {
            roster.continuation=(uint8_t)k;
            memcpy(saved,wire,sizeof wire);
            if (k & ~m) {
                assert(!oso_health_encode(wire,56,&roster));
                assert(!memcmp(saved,wire,sizeof wire));
            } else {
                assert(oso_health_encode(wire,56,&roster));
                assert(oso_health_decode(&copy,wire,56));
                assert(copy.presence==m && copy.continuation==k && copy.fixed.h==27);
                assert(copy.epoch==UINT64_MAX);
            }
        }
    }
    memcpy(saved,wire,sizeof wire);
    assert(!oso_health_encode(wire,55,&data) && !oso_health_encode(wire,57,&data));
    assert(!oso_health_encode(wire,56,NULL) && !oso_health_encode(NULL,56,&data));
    data.fixed.h=0;
    data.presence=data.continuation=0;
    memset(data.row,0,sizeof data.row);
    assert(!oso_health_encode(wire,56,&data));
    assert(!memcmp(saved,wire,sizeof wire));
    puts("OHP1 codec passed");
    return 0;
}
