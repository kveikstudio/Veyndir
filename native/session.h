#pragma once
static WCHAR sessionFile[MAX_PATH], sessionTemp[MAX_PATH];
static int sessionExplicit = 1;
#if defined(VEYNDIR_TEST) || defined(VEYNDIR_SHOTS)
#define SESSION_MODE 0
#elif defined(VEYNDIR_SESSION_PROBE)
#define SESSION_MODE 2
#else
#define SESSION_MODE 1
#endif

extern int lx_session_enabled(WCHAR *,size_t,int);
extern int lx_session_toggle(WCHAR *,size_t,int,int *);
extern UINT_PTR lx_session_start(WCHAR *,size_t,WCHAR *,size_t,int,int *,int);
static int sessionEnabled(void)
{
    return lx_session_enabled(sessionFile,MAX_PATH,SESSION_MODE);
}
static void sessionToggle(void)
{
    int message=lx_session_toggle(sessionFile,MAX_PATH,SESSION_MODE,&sessionExplicit);
    if(message) issue(UI(message));
}
int lx_session_files(WCHAR *target,WCHAR *temp)
{
    StringCchCopyW(target,MAX_PATH,sessionFile);
    StringCchCopyW(temp,MAX_PATH,sessionTemp);
    return sessionEnabled();
}
UINT_PTR lx_session_open(int writing)
{
    return lx_session_start(sessionFile,MAX_PATH,sessionTemp,MAX_PATH,SESSION_MODE,&sessionExplicit,writing);
}
