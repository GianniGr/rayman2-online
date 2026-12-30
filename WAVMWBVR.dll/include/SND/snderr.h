#ifndef _SNDERR_H_
#define _SNDERR_H_

#define SNDERR_DISPLAY_ALLWAYS 1
#define SNDERR_DISPLAY_ONLY_ONCE 2
#define SNDERR_DISPLAY_IF_WANTED 3

typedef enum e_uwSndErrNumber_{
	E_uwSndFatalErr,

	E_uwSndMemoryBlockError,
	E_uwSndThreadDeadLockError,
	E_uwSndThreadReentranceDetectedError,
    E_uwSndInitNotDoneError,
    E_uwSndBadHostConfiguration,
	E_uwSndFatalError4,
	E_uwSndStartOfWarning,

	E_uwSndMemoryAllocError,
	E_uwSndMemoryReAllocError,
	E_uwSndCannotOpenFile,
	E_uwSndErrorReadingFile,
	E_uwSndINIFileNotFound,

	E_uwSndScriptLoadError,

	E_uwSndDLLCannotFindFunction,
	E_uwSndDLLCannotLoadDLL,
	E_uwSndEndOfWarningLevel2,

	E_uwSndResourceMissing,
	E_uwSndTooManyEvents,
	E_uwSndInvalidTypeOfEvent,
	E_uwSndTooManyVoices,
	E_uwSndInvalidTypeOfResource,
	E_uwSndTooManySequences,
	E_uwSndTooManySamples,
	E_uwSndTooManySwitchs,
	E_uwSndTooManySplits,
	E_uwSndInvalidDynParamForResource,
	E_uwSndInvalidStaticParamForResource,
	E_uwSndThreadMultiThreadDetectedError,
	E_uwSndSystemError,
    E_uwSndWaveCreateThread,

  E_uwSndCDLoadTrack,
  E_uwSndCDStatus,
  E_uwSndCDSet,
  E_uwSndCDPlay,
  E_uwSndCDStop,
  E_uwSndCDNotifyFailure,
  E_uwSndCDNotifyAborted,
  E_uwSndCDNotifySuperseded,
  E_uwSndCDCreateThread,
  E_uwSndCDClose,
  E_uwSndCDFade,
  E_uwSndCDSeek,
  E_uwSndCDNbTracks,
  E_uwSndCDRegisterWndClass,

  E_uwSndMIDILoadTrack,
  E_uwSndMIDIUnloadTrack,
  E_uwSndMIDIStatus,
  E_uwSndMIDISet,
  E_uwSndMIDIPlay,
  E_uwSndMIDIStop,
  E_uwSndMIDINotifyFailure,
  E_uwSndMIDINotifyAborted,
  E_uwSndMIDINotifySuperseded,
  E_uwSndMIDICreateThread,
  E_uwSndMIDIOpen,
  E_uwSndMIDIClose,
  E_uwSndMIDIFade,
  E_uwSndMIDISeek,
  E_uwSndMIDINbTracks,
  E_uwSndMIDIAllTracksUsed,

  E_uwSndMixerNoMixer,
  E_uwSndMixerNoId,
  E_uwSndMixerOpen,
  E_uwSndMixerCapacities,
  E_uwSndMixerDesinit,
  E_uwSndEventNotInABank,
  E_uwSndEventUsesUnloadedBank,

	E_uwSndEndOfWarningLevel3,
	E_uwSndErrNumber
} e_uwSndErrNumber;

void SND_fn_vUpdateLastError(unsigned long ulChannelId,
							 unsigned short uwErrNum,
							 long lDebugData,
							 unsigned char ucOpenInfoWindow,
							 unsigned char ucStopForDebug,
                             char* message);

#define SND_M_UpdateLastError(ulChannelId,uwErrNum,lDebugData,ucOpenInfoWindow,ucStopForDebug,message)	\
	SND_fn_vUpdateLastError(ulChannelId, uwErrNum, lDebugData, ucOpenInfoWindow, ucStopForDebug, message)

#define SND_M_ClearLastError(ulChannelId)	\
	Erm_M_ClearLastError(ulChannelId)
#define SND_M_CheckError(ulChannelId)	\
	Erm_M_uwCheckError(Snd,ulChannelId)

	void SND_CALL SND_fn_vInitErrorSnd(SND_tdstInitStruct *pInitStruct);
	void SND_CALL SND_fn_vDesInitErrorSnd();
    void SND_CALL SND_fn_vDisplayError(unsigned short uwErrNum,char * message);
    int SND_CALL snd_erreur_init(int num_err);

    void SND_CALL SND_fn_vDisplayErrorEx(unsigned short uwErrNum,char * message,int flags);

#define SND_M_DisplayError(err_num,message) SND_fn_vDisplayError(err_num,message)
#define SND_M_DisplayErrorEx(err_num,message,flags) SND_fn_vDisplayErrorEx(err_num,message,flags)

#define SND_ERREUR_INIT_BADSNDDRIVER 30
#define SND_ERREUR_INIT_SNDDRIVERBUSY 31
#define SND_ERREUR_INIT_BADCDDRIVER 32
#define SND_ERREUR_INIT_CDDRIVERBUSY 33




#define INIT_RETRY 2
#define INIT_IGNORE 3
#define INIT_FAILED 4
#define INIT_PLAY	5
#define INIT_PLAYASIF	6

#endif
