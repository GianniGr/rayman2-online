#ifndef OSO_DRIVER_BINDING_H
#define OSO_DRIVER_BINDING_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* The pilot's stable owner may outlive several sockets. An input mailbox
   alone cannot renew its own authority. Require a complete relay binding
   from the same roster, then let the ride check the native actor lease. */
static int oso_driver_sample(FILE *in,unsigned active,const unsigned long owners[4],
                             unsigned long generations[4],int include_held)
{
    unsigned long fields[9]={0};
    int c;
    if (!in || !owners || !generations || active>15) return 0;
    for (unsigned i=0;i<9;i++) {
        unsigned digits=0;
        while ((c=fgetc(in))>='0' && c<='9') {
            unsigned d=(unsigned)(c-'0');
            if (++digits>10 || fields[i]>(UINT32_MAX-d)/10u) return 0;
            fields[i]=fields[i]*10u+d;
        }
        if (!digits || (i<8 && c!=' ')) return 0;
    }
    if (c=='\r') c=fgetc(in);
    if (c=='\n') c=fgetc(in);
    if (c!=EOF || ferror(in) || fields[0]!=active) return 0;
    for (unsigned i=0;i<4;i++) {
        unsigned long gen=fields[5+i];
        if ((include_held || (active&(1u<<i))) && fields[1+i]!=owners[i]) return 0;
        if (!(active&(1u<<i))) {
            if (gen) return 0;
            continue;
        }
        if (!owners[i] || gen<owners[i]) return 0;
        for (unsigned j=0;j<4;j++) if (i!=j &&
            (gen==fields[5+j] || gen==fields[1+j] || owners[i]==fields[1+j])) return 0;
    }
    memcpy(generations,fields+5,4*sizeof *generations);
    return 1;
}
static int oso_driver_binding(FILE *in,unsigned active,const unsigned long owners[4],
                              unsigned long generations[4])
{
    return oso_driver_sample(in,active,owners,generations,1);
}
#endif
