#ifndef _ANIM_H_
#define _ANIM_H_

#pragma once

#ifndef __ANIM_S_H__
typedef struct tdstAnim3d_ tdstAnim3d;
#endif

struct HIE_tdstSuperObject_;
struct tdstFamilyList_;

extern void ANI_fn_vFreeze(HIE_tdxHandleToSuperObject hSuperObjPerso);     /* 0x00494C10 */
extern void ANI_fn_vUnFreeze(HIE_tdxHandleToSuperObject hSuperObjPerso);   /* 0x00494C30 */

extern tdstAnim3d * fn_p_stLoadAnimationFile(char * szFileName,struct tdstFamilyList_ *p_stFamily);

#endif
