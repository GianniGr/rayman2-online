#ifndef OSO_KEY_MAPS_H
#define OSO_KEY_MAPS_H
/* PC fixed objects. Ball d0 is a Boolean, NOT collectability; socket
 * d1 is 1 on all seven, socket d2 is false only on the moving receiver. */
typedef struct {
    const char *level;
    int ball,socket,colour,enabled;
    int family,model,receiver,receiver_model;
    int ball_reset,socket_reset,reflex,clip,lit;
    unsigned long saved;
} OsoPlumKeyProfile;
static const OsoPlumKeyProfile oso_plum_key_profiles[]={
    {"Plum_10",46,73,0,1,23,28,20,24,2,3,3,346,341,0},
    {"Plum_10",74,35,2,1,23,28,20,24,2,3,3,346,341,0},
    {"Water_10",94,28,0,1,32,43,20,26,2,2,1,395,368,128},
    {"Water_10",95,29,2,1,32,43,20,26,2,2,1,395,368,128},
    {"Vulca_10",24,25,0,0,16,22,17,23,0,0,3,336,339,2},
    {"Vulca_10",44,60,2,1,16,22,17,23,0,0,3,336,339,2},
    {"Vulca_10",45,61,0,1,16,22,17,23,0,0,3,336,339,2},
};
enum { OSO_KEY_COUNT=sizeof oso_plum_key_profiles/sizeof *oso_plum_key_profiles };

static int oso_key_level(void)
{
    const char *level=g_stEngineStructure.szLevelName;
    return !_stricmp(level,"Plum_10") || !_stricmp(level,"Water_10") || !_stricmp(level,"Vulca_10");
}

static int oso_key_profile_id(long id,int socket)
{
    int i;
    for (i=0;i<OSO_KEY_COUNT;++i) {
        const OsoPlumKeyProfile *p=oso_plum_key_profiles+i;
        if (id==(socket ? p->socket : p->ball) && !_stricmp(g_stEngineStructure.szLevelName,p->level))
            return i;
    }
    return -1;
}

enum { OSO_KEY_WATER=27, OSO_KEY_TRIGGER=22, OSO_KEY_LIFT=23, OSO_KEY_VULCA=62 };
static int oso_key_gate(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st;
    int id;
    if (!so || !gp_stDynamicWorld || so->hFatherDyn!=gp_stDynamicWorld ||
        !(st=oso_std(so)) || (st->ucMiscFlags&(GAM_C_Always|7))!=6 ||
        fn_h_StandardGameGetSuperObject(st)!=so) return 0;
    id=(int)st->otObjectPersonalType+1;
    if (id==OSO_KEY_WATER && st->otObjectFamilyType==19 && st->otObjectModelType==25 &&
        !_stricmp(g_stEngineStructure.szLevelName,"Water_10")) return id;
    if ((id==OSO_KEY_TRIGGER && st->otObjectFamilyType==14 && st->otObjectModelType==20) ||
        (id==OSO_KEY_LIFT && st->otObjectFamilyType==15 && st->otObjectModelType==21) ||
        (id==OSO_KEY_VULCA && st->otObjectFamilyType==21 && st->otObjectModelType==33))
        if (!_stricmp(g_stEngineStructure.szLevelName,"Vulca_10")) return id;
    return 0;
}
#endif
