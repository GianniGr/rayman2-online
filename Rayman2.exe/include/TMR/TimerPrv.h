#ifndef __U_TIMER_H__
#define __U_TIMER_H__

#define  fn_wTimerReleaseEvents()

extern unsigned long a3_ulTimerFrequency[3];

unsigned long   fn_ulTimerCpuClock( void );
unsigned long   fn_ulTimerFrameLength( void );
unsigned long   fn_ulTimerVerticalRefreshRate( unsigned long );

void            fn_vTimerGetCounter( short, void *);
unsigned long   fn_ulTimerTickPerSecond(short);

unsigned long fn_ulTimerEventTickPerSecond(short);
short fn_wTimerReleaseEvent(unsigned long *p_EventFreqTab);
short fn_wTimerDestroyEvent(unsigned long ulEventId);

void fn_vTimerWait(unsigned long);
unsigned long fn_ulTimerWaitTicksPerSecond(void);

#endif
