#ifndef _TIMER_H
#define _TIMER_H

#include "TMR/Struct.h"
#include "TMR/Specif/counter.h"

typedef void (td_fn_vTimerEventCallback)();
typedef td_fn_vTimerEventCallback* td_p_fn_vTimerEventCallback;

#define     C_uwTimerMaxCount       16

#define     C_wTimerUnused          0
#define     C_wTimerReady           1
#define     C_wTimerRunning         2
#define     C_wTimerStop            3
#define     C_wTimerPaused          4

#define     C_wTimerEvent           5

typedef struct _tdstTimer
{

    short           m_wTimerType;

    short           m_wTimerState;

    stTimerCount    m_stTimerCount_InitValue;

    stTimerCount    m_stTimerCount_LastValue;

    stTimerCount    m_stTimerCount_TotalValue;

    unsigned long   m_ulEventId;

    td_p_fn_vTimerEventCallback  m_p_fn_vEventCallback;

} tdstTimer;

#define		C_wTimerError			      32767
#define		C_wTimerTrue			      32766
#define		C_wTimerFalse			      32765

#define		C_wTimerFrequencyLow	  0
#define		C_wTimerFrequencyMedium	1
#define		C_wTimerFrequencyHigh	  2

#define		C_ulTimerEventOneTime	  0
#define		C_ulTimerEventPeriodic	1

#define fn_wTimerInitLibrary           TMR_fn_wInitLibrary
#define fn_wTimerExitLibrary           TMR_fn_wExitLibrary
#define fn_wTimerCreate(A)             TMR_fn_wCreateTimer(A)
#define fn_wTimerStart(A)              TMR_fn_wStartTimer(A)
#define fn_wTimerStop(A)               TMR_fn_wStopTimer(A)
#define fn_wTimerRead(A,B)             TMR_fn_wReadTimer(A,B)
#define fn_wTimerReset(A)              TMR_fn_wResetTimer(A)
#define fn_wTimerDestroy(A)            TMR_fn_wDestroyTimer(A)
#define fn_wTimerPause(A)              TMR_fn_wPauseTimer(A)
#define fn_wTimerGetFrequency(A,B)     TMR_fn_wGetTimerFrequency(A,B)
#define fn_wTimerDelay(A)              TMR_fn_wWait(A)
#define fn_ulTimerDelayUnit(A)         TMR_fn_ulGetWaitTickPerSecond(A)
#define fn_wTimerCreateEvent(A,B,C,D)  TMR_fn_wCreateEvent(A,B,C,D)
#define fn_ulTimerFrameCycleNumber     TMR_fn_ulFrameCycleNumber
#define fn_ulTimerMonitorFrequency     TMR_fn_ulMonitorFrequency

extern short TMR_fn_wInitLibrary( void );
extern short __stdcall TMR_fn_wExitLibrary( void );
extern short __stdcall TMR_fn_wCreateTimer( short wTimerType );
extern short __stdcall TMR_fn_wStartTimer( short wTimerHandle );
extern short __stdcall TMR_fn_wStopTimer( short wTimerHandle );
extern short __stdcall TMR_fn_wReadTimer( short wTimerHandle, stTimerCount *p_stTimerState );
extern short __stdcall TMR_fn_wResetTimer( short wTimerHandle );
extern short __stdcall TMR_fn_wSetTimerValue( short wTimerHandle, stTimerCount *p_stValue );
extern short __stdcall TMR_fn_wDestroyTimer( short wTimerHandle );
extern short __stdcall TMR_fn_wPauseTimer( short wTimerHandle );
extern short __stdcall TMR_fn_wGetTimerFrequency( short wTimerHandle , unsigned long *p_ulFrequency );
extern short __stdcall TMR_fn_wWait( unsigned long ulTimeToWait );
extern short __stdcall TMR_fn_ulGetWaitTickPerSecond(unsigned long *p_ulWaitFrequency);
extern short __stdcall TMR_fn_wCreateEvent( unsigned long ulPeriod,
							                           td_p_fn_vTimerEventCallback p_fn_vEventCallback,
							                           short wTimerType,
							                           unsigned long ulTimerEventType
							                         );
extern unsigned long __stdcall TMR_fn_ulFrameCycleNumber( void );
extern unsigned long __stdcall TMR_fn_ulMonitorFrequency( void );

#endif
