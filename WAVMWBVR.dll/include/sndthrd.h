#ifndef _SNDTHRD_H_
#define _SNDTHRD_H_

void SND_CALL SND_fn_vInitThreadSnd(void);
void SND_CALL SND_fn_vDesInitThreadSnd(void);
void SND_CALL SND_fn_vEnterCriticalSectionThreadSnd_(void);
void SND_CALL SND_fn_vQuitCriticalSectionThreadSnd(void);
void SND_CALL SND_fn_vMouchardThreadsnd(char *szFile, long lLine);

#endif
