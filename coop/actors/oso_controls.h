#ifndef OSO_CONTROLS_H
#define OSO_CONTROLS_H
#include <math.h>

/* DirectInput scan codes from the already acquired keyboard. The game
   resolves these through its own action bindings and level scripts.
   The high bit of the 16-bit INPUT mask is reserved for pause. */
#define OSO_BUTTONS 32767u
static const unsigned char oso_control_scans[15] = {
    0xc8, 0xd0, 0xcb, 0xcd, 0x1e, 0x39, /* arrows, A, Space */
    0x1d, 0x2a, 0x38, 0x2c, 0x2d, 0x2e, /* left Ctrl, Shift, Alt, Z, X, C */
    0x10, 0x52, 0x24                    /* Q, keypad zero, J */
};

static inline unsigned oso_control_bit(unsigned scan)
{
    for (unsigned i = 0; i < sizeof oso_control_scans; ++i)
        if (scan == oso_control_scans[i]) return 1u << i;
    return 0;
}

/* Signed displacement between two one-based 16-bit turns. */
static inline int oso_yaw_delta(unsigned from, unsigned to)
{
    return (int)((to - from + 32768u) & 65535u) - 32768;
}

/* The joystick routine uses the camera's second basis vector for down.
   At a vertical camera angle it uses the next projected axis instead.
   This is independent of the avatar's own facing. */
static inline unsigned oso_encode_camera_axis(double x,double y,double zx,double zy)
{
    const double turn=6.283185307179586;
    if (!isfinite(x) || !isfinite(y)) return 0;
    if (x*x+y*y<1e-10) { x=zx; y=zy; }
    if (!isfinite(x) || !isfinite(y) || x*x+y*y<1e-10 || x*x+y*y>1.01) return 0;
    return 1u+((unsigned)((atan2(y,x)+turn)*(65536.0/turn)+0.5)&65535u);
}

static inline int oso_decode_camera_axis(unsigned heading,float *x,float *y)
{
    double angle;
    if (!heading || heading>65536u) return 0;
    angle=(heading-1u)*(6.283185307179586/65536.0);
    *x=(float)cos(angle);
    *y=(float)sin(angle);
    return 1;
}

/* The general animation ID is a level asset number, never a pointer.
   Low half is a one-based frame number. Zero means no sample. */
static inline unsigned oso_pack_anim(unsigned id, unsigned frame, unsigned count)
{
    if (id > 65535u || frame >= count || frame >= 65535u) return 0;
    return (id << 16) | (frame + 1u);
}

static inline int oso_anim_correction(unsigned packed, unsigned id,
    unsigned current, unsigned count, unsigned events)
{
    unsigned frame = (packed & 65535u) - 1u;
    /* Never jump across gameplay or sound events, or borrow a different
       clip's frame number. Allow one native step of timing jitter. */
    if (!packed || (packed >> 16) != id || events || frame >= count ||
        current >= count || (current <= frame + 1 && frame <= current + 1))
        return -1;
    return (int)frame;
}
#endif
