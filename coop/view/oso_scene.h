#ifndef OSO_SCENE_H
#define OSO_SCENE_H
typedef struct {
    unsigned long map_revision;
    unsigned long update;
    unsigned long scene;
} OsoScene;

/* Preserve the first guide's wire tag. The other two Learn_10 instances
   share its script but have independent native page counters and texts. */
#define OSO_GUIDE_COUNT 3
static const struct { long actor; unsigned pages,first; } oso_guides[OSO_GUIDE_COUNT]={
    {54,9,505}, {79,7,515}, {63,3,524}
};

static int oso_guide_slot(long actor)
{
    int i;
    for (i=0;i<OSO_GUIDE_COUNT;++i) if (oso_guides[i].actor==actor) return i;
    return -1;
}

static unsigned long oso_guide_token(int slot,unsigned long serial,unsigned page)
{
    if (slot<0 || slot>=OSO_GUIDE_COUNT || !page || page>oso_guides[slot].pages ||
        !(serial&0xfffffful)) return 0;
    return ((5ul+slot)<<29) | ((unsigned long)page<<24) | (serial & 0x00fffffful);
}

static int oso_guide_token_slot(unsigned long token)
{
    int slot=(int)((token>>29)&7u)-5;
    unsigned page=(unsigned)((token>>24)&31u);
    return token && oso_guide_token(slot,token,page)==token ? slot : -1;
}

static unsigned oso_page_number(unsigned long token)
{
    return oso_guide_token_slot(token)>=0 ? (unsigned)((token>>24)&31u) : 0;
}

/* Never turn a network integer into an arbitrary text index. */
static unsigned oso_guide_handle(unsigned long token)
{
    int slot=oso_guide_token_slot(token);
    return slot>=0 ? oso_guides[slot].first+oso_page_number(token)-1 : 0;
}

/* Preserve the local Windows-1252 bytes. Strip only formatting actually
 * present in the five PC language tables. The HUD is not a script parser. */
static int oso_guide_lines(const char *text, char lines[3][32])
{
    unsigned i=0, row=0, col=0;
    char tmp[3][32]={{0}};
    lines[0][0]=lines[1][0]=lines[2][0]=0;
    if (!text) return 0;
    while (i<128 && text[i]) {
        unsigned char c=(unsigned char)text[i++];
        if (c=='/') {
            if (text[i]=='L' && text[i+1]==':' && row<2 && col) {
                ++row;
                col=0;
                i+=2;
            } else if (text[i]=='o' && (text[i+1]=='2' || text[i+1]=='4') &&
                       text[i+2]=='0' && text[i+3]=='0' && text[i+4]==':') i+=5;
            else if (text[i]=='E' && text[i+1]=='1' && text[i+2]==':') i+=3;
            else return 0;
        } else {
            if (c<32 || (c>=127 && c<161) || col>=31) return 0;
            tmp[row][col++]=(char)c;
        }
    }
    if (i>=128 || !row || !col) return 0;
    for (i=0;i<32;++i) {
        lines[0][i]=tmp[0][i];
        lines[1][i]=tmp[1][i];
        lines[2][i]=tmp[2][i];
    }
    return (int)row+1;
}

/* Clients can render fewer frames than the host and may enter the native
   guide late. Track observed approvals, never advance from wall time. */
typedef struct {
    unsigned long epoch, tick;
    unsigned page, approved, local;
    int waiting;
} OsoGuideSync;

static void oso_guide_snapshot(OsoGuideSync *s,unsigned long epoch,unsigned long tick,
                               unsigned long scene)
{
    unsigned page=oso_page_number(scene);
    if (epoch && tick && s->epoch==epoch && tick<=s->tick) return;
    if (!epoch || !tick || s->epoch!=epoch || (scene && !page)) {
        *s=(OsoGuideSync){0};
        s->epoch=epoch;
    }
    if (!epoch || !tick) return;
    s->tick=tick;
    if (page) {
        if (page<s->page) return;
        s->page=page;
        s->approved=page-1;
    } else if (s->page) {
        s->approved=s->page;
        s->page=0;
    }
}

static void oso_guide_local_edge(OsoGuideSync *s,unsigned long from,unsigned long to)
{
    if (from==4 && to==11) {
        ++s->local;
        s->waiting=1;
    } else if (from==11 && to==4) {
        s->waiting=0;
    } else if (from==11 || from==4) {
        s->local=s->approved=s->page=0;
        s->waiting=0;
    }
}

static long oso_guide_local_button(OsoGuideSync *s,long pressed)
{
    if (!s->waiting) return s->page ? 0 : pressed;
    if (!s->page && s->local>s->approved) return pressed;
    if (s->local>s->approved) return 0;
    s->waiting=0;
    return 1;
}

static int oso_scene_load(OsoScene *s, unsigned long revision)
{
    if (!revision || revision <= s->map_revision) return 0;
    s->map_revision = revision;
    s->scene = s->update = 0;
    return 1;
}

/* Every update is a complete snapshot for this map. Zero ends a scene. */
static int oso_scene_accept(OsoScene *s, unsigned long revision,
                            unsigned long update, unsigned long scene)
{
    if (!revision || revision != s->map_revision || update <= s->update) return 0;
    s->scene = scene;
    s->update = update;
    return 1;
}

static int oso_show_extra(const OsoScene *s, int extra)
{
    return !extra || !s->scene;
}

static int oso_show_plate(const OsoScene *s, unsigned local, unsigned other,
                          unsigned roster, int enabled)
{
    if (s->scene || !enabled || local < 1 || local > 4 ||
        other < 1 || other > 4 || other == local) return 0;
    return !!(roster & (1u << (other-1)));
}
#endif
