#include "GAM/Caps.h"
#include "GAM.h"

/* 0x00494B50 */
void fn_vSetCapabilities(struct tdstEngineObject_ *_p_stObject, unsigned long _ubf32Capabilities)
{
  fn_vStandardGameSetCapabilities(_p_stObject->h_StandardGame, _ubf32Capabilities);
}

/* 0x00494B60 */
unsigned long fn_ulGetCapabilities(struct tdstEngineObject_ *_p_stObject)
{
  return (fn_ulStandardGameGetCapabilities(_p_stObject->h_StandardGame));
}

/* 0x00494B70 */
void fn_vAddCapabilities(struct tdstEngineObject_ *_p_stObject, unsigned long _ubf32Capabilities)
{
  fn_vStandardGameAddCapabilities(_p_stObject->h_StandardGame, _ubf32Capabilities);
}

/* 0x00494B80 */
void fn_vSubCapabilities(struct tdstEngineObject_ *_p_stObject, unsigned long _ubf32Capabilities)
{
  fn_vStandardGameSubCapabilities(_p_stObject->h_StandardGame, _ubf32Capabilities);
}

/* 0x00494BA0 */
void fn_vChangeCapabilities(struct tdstEngineObject_ *_p_stObject, unsigned long _ubf32Capabilities, long lValue)
{
  switch (lValue)
  {
  case 0:
  case 2:
    fn_vStandardGameAddCapabilities(_p_stObject->h_StandardGame, _ubf32Capabilities);
    break;
  case 1:
  case 3:
    fn_vStandardGameSetCapabilities(_p_stObject->h_StandardGame, _ubf32Capabilities);
    break;
  case 4:
    fn_vStandardGameSubCapabilities(_p_stObject->h_StandardGame, _ubf32Capabilities);
    break;
  case 5:
    fn_vStandardGameSetCapabilities(_p_stObject->h_StandardGame, (unsigned long)0);
    break;
  }
}
