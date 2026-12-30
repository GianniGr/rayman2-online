#include "GAM/PlayAnim.h"
#include "GAM/STRUCTUR/State.h"
#include "GAM.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/Micros.h"
#include "GAM/ObjsTbls.h"
#include "TMP/Tmp_Ext.h"

#include "GAM/Actions/3dData.h"

#include "GAM/PlayAnim/PlayEvts.h"
#include "GAM/PlayAnim/Specif/PC_Playevts.h"

#include "GAM/STRUCTUR/Anim_s.h"

#include "SND/SND.h"
#include "SND/sound3D.h"

void fn_vInitAllEvents(HIE_tdxHandleToSuperObject p_stSuperObject, unsigned short uwFirstFrame)
{
    MS_tdxHandleTo3dData h_3dData;
    tdxHandleToState h_State;
    tdstAnim3d *p_stAnim;
    tdstEvent *p_stEvent;
    unsigned char i;

    h_3dData = M_GetMSHandle(p_stSuperObject, 3dData);
    h_State  = fn_h3dDataGetCurrentState(h_3dData);
    if (h_State == NULL) return;
    p_stAnim = fn_p_stGetAnimInState(h_State);

    p_stEvent = fn_p_GetEventsAddress(p_stAnim, uwFirstFrame, fn_h3dDataGetCurrentObjectsTable(h_3dData));

    if (p_stEvent != NULL) {

        fn_v3dDataAllocateEventActivation(h_3dData, p_stAnim->ucNumberOfEvents);

        if (uwFirstFrame) {

            for (i = 0; (i < p_stAnim->ucNumberOfEvents) && (p_stEvent[i].uwFrameNumber < uwFirstFrame); i++);

            fn_v3dDataSetNextEvent(h_3dData, i);
        }

        else {
            if (fn_scGetSpeedInState(h_State) > 0)
                fn_v3dDataSetNextEvent(h_3dData, 0);
            else
                fn_v3dDataSetNextEvent(h_3dData, (unsigned char)(p_stAnim->ucNumberOfEvents - 1));
        }

        for (i = 0; i < p_stAnim->ucNumberOfEvents; i++, p_stEvent++)
            fn_v3dDataSetEventActivationByIndex(h_3dData, i, GAM_fn_ucGetFirstCallOfEvent(p_stEvent));
    }
}

void fn_vDesInitAllEvents(HIE_tdxHandleToSuperObject p_stSuperObject,tdxHandleToState hNextState,BOOL bStopEvents)
{
	MS_tdxHandleTo3dData h_3dData;
	tdxHandleToState h_State;
	tdstAnim3d * p_stAnim;
	tdstEvent * p_stEvent;
	int i,j;
	unsigned short uwFrameNumber;

	h_3dData = M_GetMSHandle( p_stSuperObject, 3dData );
	h_State  = fn_h3dDataGetCurrentState(h_3dData);
	if ( h_State == NULL )
		return;
	p_stAnim = fn_p_stGetAnimInState(h_State);

	if ((p_stAnim)&&(p_stAnim->ucNumberOfEvents!=0))
	{
		uwFrameNumber=h_3dData->uwCurrentFrame;
		if ( uwFrameNumber >= p_stAnim -> uwNumberOfFrames )
			uwFrameNumber = ( unsigned short ) ( p_stAnim -> uwNumberOfFrames - 1 );

		p_stEvent=	fn_p_GetEventsAddress( p_stAnim,uwFrameNumber,fn_h3dDataGetCurrentObjectsTable(h_3dData) );

		if ( p_stEvent != NULL )
		{
			if ( bStopEvents )
			{
				tdstAnim3d * p_stNextAnim = NULL;
				tdstEvent * p_stNextEvent = NULL;
				tdstEvent * p_stNextEvent2;

				if (hNextState)
				{
					p_stNextAnim = fn_p_stGetAnimInState(hNextState);
					if ((p_stNextAnim)&&(p_stNextAnim->ucNumberOfEvents!=0))
					{
						p_stNextEvent = fn_p_GetEventsAddress(p_stNextAnim,0,fn_h3dDataGetCurrentObjectsTable(h_3dData));

						if(p_stNextEvent!=NULL)
						{
							p_stNextEvent2 = (tdstEvent*)TMP_M_p_Malloc(sizeof(tdstEvent) * p_stNextAnim->ucNumberOfEvents);
							memcpy(p_stNextEvent2,p_stNextEvent,sizeof(tdstEvent) * p_stNextAnim->ucNumberOfEvents);
							p_stNextEvent=p_stNextEvent2;

							p_stEvent = fn_p_GetEventsAddress(p_stAnim,uwFrameNumber,fn_h3dDataGetCurrentObjectsTable(h_3dData));

							for (i = 0; i < p_stAnim->ucNumberOfEvents;i++,p_stEvent++)
							{
								int bNeverPlayFound = FALSE;

								if (GAM_fn_ucGetFirstCallOfEvent(p_stEvent) == C_ucNeverPlay )
								{

									p_stNextEvent=p_stNextEvent2;

									for (j = 0;j < p_stNextAnim->ucNumberOfEvents;j++,p_stNextEvent++)
									{

										if (GAM_fn_ucGetFirstCallOfEvent(p_stNextEvent) == C_ucNeverPlay)
										{

											if (GAM_fn_p_xGetEventOfEvent(p_stEvent) == GAM_fn_p_xGetEventOfEvent(p_stNextEvent))
											{
												bNeverPlayFound = TRUE;
												break;
											}
										}

										else
											break;
									}

									if (!bNeverPlayFound)
										fn_vPlayEvent(p_stEvent,C_ucStopEvent,p_stSuperObject);
								}

								else
									break;
							}
							TMP_M_Free(p_stNextEvent2);
						}
						else
						{

							p_stEvent = fn_p_GetEventsAddress(p_stAnim,0,fn_h3dDataGetCurrentObjectsTable(h_3dData));

							for (i = 0; i < p_stAnim->ucNumberOfEvents;i++,p_stEvent++)
							{
								if (GAM_fn_ucGetFirstCallOfEvent(p_stEvent) == C_ucNeverPlay )
									fn_vPlayEvent(p_stEvent,C_ucStopEvent,p_stSuperObject);
							}
						}
					}
					else
					{

						p_stEvent = fn_p_GetEventsAddress(p_stAnim,0,fn_h3dDataGetCurrentObjectsTable(h_3dData));

						for (i = 0; i < p_stAnim->ucNumberOfEvents;i++,p_stEvent++)
						{
							if (GAM_fn_ucGetFirstCallOfEvent(p_stEvent) == C_ucNeverPlay )
								fn_vPlayEvent(p_stEvent,C_ucStopEvent,p_stSuperObject);
						}
					}
				}
			}
		}
	}

	fn_v3dDataSetNextEvent(h_3dData,0);

	fn_v3dDataFreeEventActivation(h_3dData);
}

void fn_vPlayEventsSinceLastOneNoLoop( HIE_tdxHandleToSuperObject p_stSuperObject )
{
	MS_tdxHandleTo3dData h_3dData;
	tdxHandleToState h_State;
	tdstAnim3d * p_stAnim;
	tdstEvent * p_stEvent;

	h_3dData = M_GetMSHandle( p_stSuperObject, 3dData );
	h_State  = fn_h3dDataGetCurrentState(h_3dData);
	if ( h_State == NULL ) return;
	p_stAnim = fn_p_stGetAnimInState(h_State);

	p_stEvent=	fn_p_GetEventsAddress( p_stAnim, h_3dData->uwCurrentFrame,fn_h3dDataGetCurrentObjectsTable(h_3dData) );

	if ( p_stEvent != NULL )
	{
		if ( fn_scGetSpeedInState(h_State) > 0 )
		{

			while ( fn_uc3dDataGetNextEvent(h_3dData) !=p_stAnim->ucNumberOfEvents && p_stEvent[ fn_uc3dDataGetNextEvent(h_3dData) ].uwFrameNumber <= fn_uw3dDataGetCurrentFrame(h_3dData))
			{

				if ( fn_uc3dDataGetEventActivationByIndex(h_3dData,fn_uc3dDataGetNextEvent(h_3dData)) == 0 )
				{

					fn_vPlayEvent( &p_stEvent[ fn_uc3dDataGetNextEvent(h_3dData) ], C_ucNormal ,p_stSuperObject);

					fn_v3dDataSetEventActivationByIndex(h_3dData,fn_uc3dDataGetNextEvent(h_3dData),GAM_fn_ucGetPeriodOfEvent(&(p_stEvent[ fn_uc3dDataGetNextEvent(h_3dData) ])));
				}
				else
				{

					if ( fn_uc3dDataGetEventActivationByIndex(h_3dData,fn_uc3dDataGetNextEvent(h_3dData)) != C_ucNeverPlay )
						fn_v3dDataAddEventActivationByIndex(h_3dData,fn_uc3dDataGetNextEvent(h_3dData),-1);
				}

				fn_v3dDataAddNextEvent(h_3dData,1);
			}
		}

		else
		{

			while ( fn_uc3dDataGetNextEvent(h_3dData) != 255 && p_stEvent[ fn_uc3dDataGetNextEvent(h_3dData) ].uwFrameNumber >= fn_uw3dDataGetCurrentFrame(h_3dData))
			{

				if ( fn_uc3dDataGetEventActivationByIndex(h_3dData,fn_uc3dDataGetNextEvent(h_3dData)) == 0 )
				{
					fn_vPlayEvent( &p_stEvent[ fn_uc3dDataGetNextEvent(h_3dData) ], C_ucReverse ,p_stSuperObject);
					fn_v3dDataSetEventActivationByIndex(h_3dData,fn_uc3dDataGetNextEvent(h_3dData),GAM_fn_ucGetPeriodOfEvent(&(p_stEvent[ fn_uc3dDataGetNextEvent(h_3dData) ])));
				}
				else
				{

					if ( fn_uc3dDataGetEventActivationByIndex(h_3dData,fn_uc3dDataGetNextEvent(h_3dData) ) != C_ucNeverPlay )
						fn_v3dDataAddEventActivationByIndex(h_3dData,fn_uc3dDataGetNextEvent(h_3dData),-1);
				}
				fn_v3dDataAddNextEvent(h_3dData,-1);

			}
		}
	}
}

void fn_vPlayLastEventsBeforeRestart( HIE_tdxHandleToSuperObject p_stSuperObject )
{
	MS_tdxHandleTo3dData h_3dData;
	tdxHandleToState h_State;
	tdstAnim3d * p_stAnim;
	tdstEvent * p_stEvent;

	  char i;

	h_3dData = M_GetMSHandle( p_stSuperObject, 3dData );
	h_State  = fn_h3dDataGetCurrentState(h_3dData);
	if ( h_State == NULL ) return;
	p_stAnim = fn_p_stGetAnimInState(h_State);

	p_stEvent=	fn_p_GetEventsAddress( p_stAnim, h_3dData->uwCurrentFrame-1,fn_h3dDataGetCurrentObjectsTable(h_3dData) );

	if ( p_stEvent != NULL )
	{
		if ( fn_scGetSpeedInState(h_State) > 0 )
		{

			for ( i = fn_uc3dDataGetNextEvent(h_3dData); i < p_stAnim->ucNumberOfEvents; i++ )
			{

				if ( fn_uc3dDataGetEventActivationByIndex(h_3dData,i) == 0 )
				{
					fn_vPlayEvent( &p_stEvent[ i ], C_ucNormal ,p_stSuperObject);
					fn_v3dDataSetEventActivationByIndex(h_3dData, i, GAM_fn_ucGetPeriodOfEvent(&(p_stEvent[ i ])));
				}
				else
				{

					if ( fn_uc3dDataGetEventActivationByIndex(h_3dData,i) != C_ucNeverPlay )
						fn_v3dDataAddEventActivationByIndex(h_3dData, i , -1);
				}
			}

			fn_v3dDataSetNextEvent(h_3dData,0);
		}
		else
		{

			if ( fn_uc3dDataGetNextEvent(h_3dData) != 255 )
			{
				for ( i = fn_uc3dDataGetNextEvent(h_3dData); i >= 0; i-- )
				{

					if ( fn_uc3dDataGetEventActivationByIndex(h_3dData,i) == 0 )
					{
						fn_vPlayEvent( &p_stEvent[ i ], C_ucReverse ,p_stSuperObject);
						fn_v3dDataSetEventActivationByIndex(h_3dData, i, GAM_fn_ucGetPeriodOfEvent(&(p_stEvent[ i ])));
					}
					else
					{

						if ( fn_uc3dDataGetEventActivationByIndex(h_3dData,i) != C_ucNeverPlay )
							fn_v3dDataAddEventActivationByIndex(h_3dData, i , -1);
					}
				}
			}

			fn_v3dDataSetNextEvent(h_3dData,(unsigned char)(p_stAnim->ucNumberOfEvents - 1));
		}
	}
}

void __cdecl fn_vPlayEvent( tdstEvent * p_stEvent, unsigned char ucMode ,HIE_tdxHandleToSuperObject p_stSuperObject)
{
	SND_tduRefEvt SoundEvt;

	switch( GAM_fn_ucGetTypeOfEvent(p_stEvent) )
	{
	case C_ucSOUND_EVENT :
		SoundEvt.pstPtr=(SND_tdstBlockEvent*)GAM_fn_p_xGetEventOfEvent(p_stEvent);
		SND_fn_lSendRequestSound((SND_tdxHandle)p_stSuperObject,g_lSoundObjectTypeAnim,SoundEvt,0,NULL);
		break;

	case C_ucGENERATE_EVENT :
		break;

	case C_ucGENERIC_EVENT :
		{
			long lEvent;
			unsigned char ucTypeOfEvent;

			HIE_tdxHandleToSuperObject hSupObjTakenObject;

			lEvent=(long)(intptr_t)GAM_fn_p_xGetEventOfEvent(p_stEvent);
			ucTypeOfEvent=(unsigned char)(lEvent&0xff);

			if ( (ucTypeOfEvent >= C_ucEvent_User0) && (ucTypeOfEvent <= C_ucEvent_User7) )

			{
				MTH3D_tdstVector stPosition;

				hSupObjTakenObject = fn_hGetSuperObjectInChannel(fn_h3dDataGetChannelSOList(M_GetMSHandle(p_stSuperObject,3dData)),p_stEvent->uwChannelNumber);
				if ( hSupObjTakenObject )
				{
					unsigned long ulCustomBits = fn_ulStandardGameGetCustomBitsSO(p_stSuperObject);

					if(!(ulCustomBits & GAM_C_CustBitNeedModuleMatrices))
					{
						fn_vStandardGameSetCustomBitsSO(p_stSuperObject,ulCustomBits|GAM_C_CustBitNeedModuleMatrices);
						PLA_fn_vRefreshGlobalMatrixUnderCharacter(p_stSuperObject);
						fn_vStandardGameSetCustomBitsSO(p_stSuperObject,ulCustomBits);
					}

					POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hSupObjTakenObject), &stPosition);
					fn_v3dDataSetUserEventFlag
						(
						M_GetMSHandle(p_stSuperObject,3dData),
						(unsigned char) (ucTypeOfEvent - C_ucEvent_User0),
						TRUE,
						&stPosition
						);
				}
			}
		}
		break;
	default :
		break;
	}

}

unsigned short __cdecl fn_uwGetNbEngineFrameSinceLastMechEvent(HIE_tdxHandleToSuperObject p_stSuperObject)
{
	return fn_uw3dDataGetNbEngineFrameSinceLastMechEvent(M_GetMSHandle(p_stSuperObject,3dData));
}

unsigned char GAM_fn_ucGetTypeOfEvent(tdstEvent *_p_stEvent)
{
    return _p_stEvent->p_stfEventInTBL->ucTypeOfEvent;
}

/* 0x0041B0E0 */
void *GAM_fn_p_xGetEventOfEvent(tdstEvent *_p_stEvent)
{
    return _p_stEvent->p_stfEventInTBL->p_xEvent;
}

/* 0x0041B0F0 */
unsigned char GAM_fn_ucGetFirstCallOfEvent(tdstEvent* _p_stEvent)
{
    return _p_stEvent->p_stfEventInTBL->ucFirstCall;
}

/* 0x0041B100 */
unsigned char GAM_fn_ucGetPeriodOfEvent(tdstEvent *_p_stEvent)
{
    return _p_stEvent->p_stfEventInTBL->ucPeriod;
}
#include "GLI/PixFmt.h"
#include "FIL/FIL_Pub.h"

/* 0x004A71A0 */
static long GAM_PC_g_lSnapShotCounter;

/* 0x0041B110 */
void __cdecl fn_vGetAndSaveSnapShotOfScreenAsBMP(void)
{
    unsigned long  ulWidth;
    unsigned long  ulHeight;
    unsigned char *p_ucBuffer;
    char           szFileName[260];

    ulWidth    = g_stEngineStructure.stViewportAttr.dwWidth;
    ulHeight   = g_stEngineStructure.stViewportAttr.dwHeight;
    p_ucBuffer = (unsigned char *)malloc(ulHeight * ulWidth * 3);
    if (p_ucBuffer != NULL)
    {
        GLD_vGetFrontBufferIn24BitsAA(g_stEngineStructure.hGLDDevice,
                                      g_stEngineStructure.hGLDViewport,
                                      ulWidth, ulHeight, p_ucBuffer);
        do
        {
            sprintf(szFileName, "SnapShot\\Snap%04d.bmp", (int)GAM_PC_g_lSnapShotCounter++);
        } while (FIL_fn_bIsFileExist(szFileName));
        FIL_fn_vSaveBMPInFile(szFileName, p_ucBuffer, ulWidth, ulHeight, 3, 3);
        free(p_ucBuffer);
    }
}
