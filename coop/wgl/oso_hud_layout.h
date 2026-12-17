#ifndef OSO_HUD_LAYOUT_H
#define OSO_HUD_LAYOUT_H
/* Pixel rectangles have exclusive right and bottom edges. Reserve the
 * native gauges first, then announcements, then the three remote players. */
enum { OSO_HUD_RESERVED=2 };
typedef struct { int x,y,w,h; } OsoHudRect;
typedef struct {
    OsoHudRect used[12];
    int count, width, height;
} OsoHudLayout;

static void oso_hud_reset(OsoHudLayout *layout, int w, int h)
{
    layout->count = OSO_HUD_RESERVED;
    layout->width = w;
    layout->height = h;
    layout->used[0] = (OsoHudRect){0,0,w/3,h/5};
    /* The Lum and cage counters occupy the opposite corner. The cage
       extends below the second row of digits during the opening. */
    layout->used[1] = (OsoHudRect){3*w/4,0,w-3*w/4,27*h/100};
}

static int oso_hud_overlap(OsoHudRect a, OsoHudRect b)
{
    return a.x < b.x+b.w+2 && b.x < a.x+a.w+2 &&
           a.y < b.y+b.h+2 && b.y < a.y+a.h+2;
}

/* Find the closest free vertical position. If the desired position overlaps
 * a reserved item, the nearest alternative must touch a reserved edge. */
static int oso_hud_reserve(OsoHudLayout *layout, OsoHudRect *r)
{
    int i, j, best=-1, distance=layout->height+1;
    if (r->w<=0 || r->h<=0 || r->w>layout->width || r->h>layout->height ||
        layout->count>=12) return 0;
    if (r->x<0) r->x=0;
    if (r->x>layout->width-r->w) r->x=layout->width-r->w;
    if (r->y<0) r->y=0;
    if (r->y>layout->height-r->h) r->y=layout->height-r->h;
    for (i=-1;i<2*layout->count;i++) {
        OsoHudRect candidate=*r;
        int delta;
        if (i>=0) {
            OsoHudRect other=layout->used[i/2];
            candidate.y=(i%2) ? other.y+other.h+2 : other.y-r->h-2;
        }
        if (candidate.y<0 || candidate.y>layout->height-r->h) continue;
        delta=candidate.y-r->y;
        if (delta<0) delta=-delta;
        if (delta>=distance) continue;
        for (j=0;j<layout->count;j++)
            if (oso_hud_overlap(candidate,layout->used[j])) break;
        if (j==layout->count) {
            best=candidate.y;
            distance=delta;
            if (!delta) break;
        }
    }
    if (best<0) return 0;
    r->y=best;
    layout->used[layout->count++]=*r;
    return 1;
}
#endif
