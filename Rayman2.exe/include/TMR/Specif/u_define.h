/****************************************
 * TIMER
 * u_define.h
 * Calling conventions of the targets without MSVC: one convention per
 * target, the keywords spell nothing; their INLINE. Reached through cpa_std.h.
 ****************************************/

#ifndef __U_DEFINE_H__
#define __U_DEFINE_H__

#ifndef __stdcall
#define __stdcall
#endif /*__stdcall*/

#ifndef __cdecl
#define __cdecl
#endif /*__cdecl*/

#ifndef __fastcall
#define __fastcall
#endif /*__fastcall*/

/* exports of the driver modules: the shared objects export every external name */
#ifndef __declspec
#define __declspec(x)
#endif /*__declspec*/

/* functions defined in headers: the original engine's INLINE for every
   compiler but CodeWarrior. A plain __inline is an inline definition only in
   C99 and later, with no external symbol for a call not inlined. */
#ifndef INLINE
#define INLINE static __inline
#endif /*INLINE*/

#endif /*__U_DEFINE_H__*/
