#include "GAM/HitPts.h"
#include "GAM.h"
#include "GAM/Actions/StdGame.h"

unsigned char fn_ucGetHitPoints(struct tdstEngineObject_ *_p_stObject)   /* 0x004949A0 */
{
 return(fn_ucStandardGameGetHitPoints(_p_stObject->h_StandardGame));
}

void fn_vSetHitPointsInit(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue)   /* 0x004949B0 */
{
	fn_vStandardGameSetHitPointsInit ( _p_stObject -> h_StandardGame , _ucValue ) ;
}

void fn_vSetHitPoints(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue)   /* 0x004949C0 */
{
 fn_vStandardGameSetHitPoints(_p_stObject->h_StandardGame,_ucValue);
}

void fn_vSetHitPointsToMaxValue(struct tdstEngineObject_ *_p_stObject)   /* 0x004949D0 */
{
 fn_vStandardGameSetHitPoints(_p_stObject->h_StandardGame,fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame));
}

void fn_vAddHitPoints(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue)   /* 0x004949E0 */
{
 if (fn_ucStandardGameGetHitPoints(_p_stObject->h_StandardGame)+_ucValue<=fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame))
  fn_vStandardGameSetHitPoints(_p_stObject->h_StandardGame,(unsigned char)(fn_ucStandardGameGetHitPoints(_p_stObject->h_StandardGame)+_ucValue));
 else
  fn_vStandardGameSetHitPoints(_p_stObject->h_StandardGame,fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame));
}

unsigned char fn_ucSubHitPoints(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue)   /* 0x00494A30 */
{
	if ((long)fn_ucStandardGameGetHitPoints(_p_stObject->h_StandardGame)-(long)_ucValue>0)
		fn_vStandardGameSetHitPoints(_p_stObject->h_StandardGame,(unsigned char)(fn_ucStandardGameGetHitPoints(_p_stObject->h_StandardGame)-_ucValue));
	else
	{
		fn_vStandardGameSetHitPoints(_p_stObject->h_StandardGame,0);
	}
	return(fn_ucStandardGameGetHitPoints(_p_stObject->h_StandardGame));
}

unsigned char fn_ucGetHitPointsMax(struct tdstEngineObject_ *_p_stObject)   /* 0x00494A80 */
{
 return(fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame));
}

void fn_vSetHitPointsMax(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue)   /* 0x00494A90 */
{
 fn_vStandardGameSetHitPointsMax(_p_stObject->h_StandardGame,_ucValue);
}

void fn_vSetHitPointsMaxToMaxValue(struct tdstEngineObject_ *_p_stObject)   /* 0x00494AA0 */
{
 fn_vStandardGameSetHitPointsMax(_p_stObject->h_StandardGame,fn_ucStandardGameGetHitPointsMaxMax(_p_stObject->h_StandardGame));
}

void fn_vAddHitPointsMax(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue)   /* 0x00494AB0 */
{
 if (fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame)+_ucValue<=fn_ucStandardGameGetHitPointsMaxMax(_p_stObject->h_StandardGame))
  fn_vStandardGameSetHitPointsMax(_p_stObject->h_StandardGame,(unsigned char)(fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame)+_ucValue));
 else
  fn_vStandardGameSetHitPointsMax(_p_stObject->h_StandardGame,fn_ucStandardGameGetHitPointsMaxMax(_p_stObject->h_StandardGame));
}

unsigned char fn_ucSubHitPointsMax(struct tdstEngineObject_ *_p_stObject,unsigned char _ucValue)   /* 0x00494B00 */
{
 if ((long)fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame)-(long)_ucValue>0)
  fn_vStandardGameSetHitPointsMax(_p_stObject->h_StandardGame,(unsigned char)(fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame)-_ucValue));
 else
 {
  fn_vStandardGameSetHitPointsMax(_p_stObject->h_StandardGame,0);
 }
 fn_vAddHitPoints(_p_stObject,0);
 return(fn_ucStandardGameGetHitPointsMax(_p_stObject->h_StandardGame));
}
