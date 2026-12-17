#ifndef OSO_WORLD_REF_H
#define OSO_WORLD_REF_H
#include <stdint.h>
#include <string.h>

/* WREF target base hp1 hp2 count truncated rows...
 * A single dot copies one complete entity at the same ordinal. No floating
 * point conversion, partial entity merge or dependency on game memory. */
static int oso_ref_number(const char **cursor, uint32_t limit, uint32_t *value)
{
    const char *p=*cursor;
    uint32_t n=0;
    while (*p>='0' && *p<='9') {
        unsigned digit=(unsigned)(*p-'0');
        if (p-*cursor>=10 || n>limit/10 || (n==limit/10 && digit>limit%10)) return 0;
        n=n*10+digit;
        ++p;
    }
    if (p==*cursor || (*p && *p!=' ')) return 0;
    *value=n;
    *cursor=p;
    return 1;
}

static int oso_ref_header(const char **cursor, uint32_t *count)
{
    uint32_t value;
    const char *p=*cursor;
    for (int i=0;i<2;++i) {
        if (*p++!=' ') return 0;
        if (!strncmp(p,"-1 ",3)) p+=2;
        else if (!oso_ref_number(&p,255,&value)) return 0;
    }
    if (*p++!=' ' || !oso_ref_number(&p,192,count) || *p++!=' ' ||
        !oso_ref_number(&p,1,&value)) return 0;
    *cursor=p;
    return 1;
}

/* Decode into independent scratch space. Only a completely reconstructed
 * line enters the same commit path as a full WORLD. Input strings have
 * already been bounded by the native line receiver and have no CR or LF. */
static int oso_world_expand(char *out, size_t cap, const char *wire, const char *old,
                            uint32_t previous, uint32_t incoming)
{
    const char *target, *p, *q, *header;
    uint32_t tick, base, old_tick, rows, old_rows;
    size_t written, digits, fields;
    if (!previous || previous==UINT32_MAX || incoming!=previous+1 ||
        strncmp(wire,"WREF ",5) || strncmp(old,"WORLD ",6)) return 0;
    p=target=wire+5;
    q=old+6;
    if (!oso_ref_number(&q,UINT32_MAX,&old_tick) || old_tick!=previous ||
        !oso_ref_header(&q,&old_rows) ||
        !oso_ref_number(&p,UINT32_MAX,&tick) || tick!=incoming) return 0;
    digits=(size_t)(p-target);
    if (*p++!=' ' || !oso_ref_number(&p,UINT32_MAX,&base) || base!=previous) return 0;
    header=p;
    if (!oso_ref_header(&p,&rows)) return 0;
    fields=(size_t)(p-header);
    written=6+digits+fields;
    if (written>=cap) return 0;
    memcpy(out,"WORLD ",6);
    memcpy(out+6,target,digits);
    memcpy(out+6+digits,header,fields);
    for (uint32_t i=0;i<rows;++i) {
        const char *row, *prior=NULL;
        size_t length, prior_length=0;
        if (*p++!=' ') return 0;
        row=p;
        length=strcspn(row," ");
        p+=length;
        if (i<old_rows) {
            if (*q++!=' ') return 0;
            prior=q;
            prior_length=strcspn(q," ");
            q+=prior_length;
        }
        if (length==1 && *row=='.') {
            if (!prior) return 0;
            row=prior;
            length=prior_length;
        }
        if (!length || !memchr(row,',',length) || length+1>=cap-written) return 0;
        out[written++]=' ';
        memcpy(out+written,row,length);
        written+=length;
    }
    if (*p) return 0;
    out[written]=0;
    return 1;
}
#endif
