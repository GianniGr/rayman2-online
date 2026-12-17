#ifndef OSO_DESTINATION_H
#define OSO_DESTINATION_H
#include <string.h>

/* A change notification can be consumed even if the native loop does not
 * load the new map. Only a paired, different map warrants another request.
 * Same-map links and restarts must stay edge-triggered. */
static int oso_retry_destination(int paired, int different, int *remaining)
{
    if (!paired) return 0;
    if (!different) *remaining = 0;
    if (*remaining <= 0) return 0;
    --*remaining;
    return 1;
}

/* Only pass the transport's bare name or that same name followed by one
 * pair of unsigned 16-bit decimal coordinates to the unbounded engine API. */
static int oso_destination_valid(const char *level, const char *request, size_t capacity)
{
    const char *p;
    size_t n;
    int field;
    if (!level || !request || !(n=strlen(level)) || n>15 ||
        n!=strspn(level,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") ||
        strlen(request)>=capacity || strncmp(level,request,n)) return 0;
    p=request+n;
    if (!*p) return 1;
    for (field=0;field<2;field++) {
        unsigned value=0, digits=0;
        if (*p!='$') return 0;
        ++p;
        while (*p>='0' && *p<='9') {
            value=value*10u+(unsigned)(*p++-'0');
            if (++digits>5 || value>65535u) return 0;
        }
        if (!digits) return 0;
    }
    return !*p;
}
#endif
