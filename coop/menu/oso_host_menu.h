#ifndef OSO_HOST_MENU_H
#define OSO_HOST_MENU_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* The launcher owns a fresh control directory per graphical process.
 * The native game can select only a slot and an enumerated adapter.
 * No user text is executed or used as a path. */
static unsigned oso_host_serial, oso_host_pending, oso_host_adapter;
static unsigned oso_host_capacity=2;
static char oso_host_ips[16][16];
static unsigned oso_host_count;
static int oso_host_path(wchar_t *out, const wchar_t *file, unsigned serial)
{
#ifdef _WIN32
    const wchar_t *root = _wgetenv(L"OSO_MENU_HOST");
    int n;
    if (!root || !*root) return 0;
    n = swprintf(out,1024,L"%ls\\%ls%u.txt",root,file,serial);
    return n>0 && n<1024;
#else
    return 0;
#endif
}

static void oso_host_networks(void)
{
    wchar_t path[1024];
    FILE *f;
    if (oso_host_count || !oso_host_path(path,L"net",0)) return;
    f=_wfopen(path,L"r");
    if (!f) return;
    while (oso_host_count<16 && fscanf(f,"%15[0-9.] ",oso_host_ips[oso_host_count])==1)
        ++oso_host_count;
    fclose(f);
}

static const char *oso_host_address(void)
{
    static char label[48];
    oso_host_networks();
    if (!oso_host_count) return "/C:HOST OFFLINE";
    snprintf(label,sizeof label,"/C:HOST IP %s",oso_host_ips[oso_host_adapter]);
    return label;
}

static void oso_host_next_address(void)
{
    oso_host_networks();
    if (!oso_host_pending && oso_host_count)
        oso_host_adapter=(oso_host_adapter+1)%oso_host_count;
}

static const char *oso_host_slot(int slot, int detail)
{
    static char labels[4][40];
    int i = detail ? 3 : slot-1;
    wchar_t path[1024];
    char row[32];
    FILE *f;
    if (slot<1 || slot>3 || !oso_host_path(path,L"slot",slot)) return "/C:HOST UNAVAILABLE";
    f=_wfopen(path,L"r");
    if (!f) return "/C:HOST UNAVAILABLE";
    if (!fgets(row,sizeof row,f) ||
        (detail && (!strchr(row,'\n') || !fgets(row,sizeof row,f)))) row[0]=0;
    fclose(f);
    row[strcspn(row,"\r\n")]=0;
    if (!row[0] || strspn(row," ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")!=strlen(row))
        return "/C:CHECK SAVE";
    snprintf(labels[i],40,"/C:%s",row);
    return labels[i];
}

static int oso_host_write(int slot)
{
    wchar_t tmp[1024], path[1024];
    FILE *f;
    int ok;
    unsigned id=oso_host_serial+1;
    if (!oso_host_path(tmp,L"tmp",id) || !oso_host_path(path,L"request",id)) return 0;
    f=_wfopen(tmp,L"w");
    if (!f) return 0;
    ok=fprintf(f,"%d %u %u\n",slot,oso_host_adapter,oso_host_capacity)>0;
    if (fclose(f) || !ok || _wrename(tmp,path)) return 0;
    oso_host_serial=id;
    return 1;
}

static int oso_host_active(void) { return oso_host_pending!=0; }

static int oso_host_begin(int slot)
{
    oso_host_networks();
    if (slot<1 || slot>3 || !oso_host_count || oso_host_pending || !oso_host_write(slot)) return 0;
    oso_host_pending=oso_host_serial;
    return 1;
}

static void oso_host_stop(void)
{
    if (oso_host_pending && oso_host_write(0)) oso_host_pending=0;
}

static int oso_host_poll(char ip[16], char port[6], char error[48])
{
    wchar_t path[1024];
    char line[48]={0};
    FILE *f;
    unsigned value=0;
    if (oso_host_pending && oso_host_path(path,L"reply",oso_host_pending)) {
        f=_wfopen(path,L"r");
        if (!f) return 0;
        if (!fgets(line,sizeof line,f)) line[0]=0;
        fclose(f);
        line[strcspn(line,"\r\n")]=0;
        if (sscanf(line,"READY %u",&value)==1 && value && value<=65535) {
            strcpy(ip,oso_host_ips[oso_host_adapter]);
            snprintf(port,6,"%u",value);
            return 1;
        }
    }
    if (!line[0] || strspn(line," ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")!=strlen(line))
        strcpy(line,"HOST START FAILED");
    strcpy(error,line);
    oso_host_stop();
    return -1;
}
#endif
