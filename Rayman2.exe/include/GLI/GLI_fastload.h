#pragma once
/*
 =======================================================================================
  Name        : GLI_fastload.h
  Description : Loading screen: progress bar refreshed at a bounded rate
 =======================================================================================
 */

struct GLI_PC_stProgressUi;

/* Minimum time between two refreshes of the progress bar on screen, in milliseconds */
#define GLI_C_ulProgressRefreshPeriod  100

/**********************************************************************************************/
/* Name: GLI_fn_vRefreshProgressUiIfDue */
/* Goal: VIG_fn_vDisplayBarToVignette, at most once per GLI_C_ulProgressRefreshPeriod */
/**********************************************************************************************/
void __cdecl GLI_fn_vRefreshProgressUiIfDue(struct GLI_PC_stProgressUi *p_stUiObject);
