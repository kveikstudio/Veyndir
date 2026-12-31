#pragma once
// Opt in by creating this file. No always-live copy of the tab list.
// Paths are restored directly into Blood's tab storage.
static WCHAR sessionFile[MAX_PATH];
static int sessionExplicit = 1;
static WCHAR sessionTemp[MAX_PATH];

static int sessionLocation(void)
{
#if defined(VEYNDIR_TEST) || defined(VEYNDIR_SHOTS)
    return 0;
#else
    if (*sessionFile) return 1;
    WCHAR base[MAX_PATH];
#ifdef VEYNDIR_SESSION_PROBE
    DWORD length=GetEnvironmentVariableW(L"VEYNDIR_SESSION_TEST",base,MAX_PATH);
    if (!length || length>=MAX_PATH) return 0;
#else
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, base))) return 0;
#endif
    if (!PathAppendW(base, L"Veyndir-Sitzung.dat")) return 0;
    cp(sessionFile, base);
    return 1;
#endif
}
static int sessionEnabled(void)
{
    if (!sessionLocation()) return 0;
    DWORD a = GetFileAttributesW(sessionFile);
    return a != INVALID_FILE_ATTRIBUTES && !(a & (DIR | LINK));
}
static void sessionToggle(void)
{
    if (sessionEnabled()) {
        if (!DeleteFileW(sessionFile)) issue(UI(403));
        else sessionExplicit = 1;
        return;
    }
    if (sessionLocation()) {
        HANDLE h = CreateFileW(sessionFile, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            sessionExplicit = 0;
            return;
        }
    }
    issue(UI(404));
}
int lx_session_files(WCHAR *target,WCHAR *temp)
{
    StringCchCopyW(target,MAX_PATH,sessionFile);
    StringCchCopyW(temp,MAX_PATH,sessionTemp);
    return sessionEnabled();
}
UINT_PTR lx_session_open(int writing)
{
    // Explicit destinations bypass session restore, including the shell
    // folder lookup. Keep the saved tabs untouched when this window closes.
    if (!writing) {
        int argc = 0;
        WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        int explicitPath = !argv || argc > 1;
        LocalFree(argv);
        if (explicitPath) return 0;
    } else if (sessionExplicit) return 0;
    if (!sessionEnabled()) return 0;
    HANDLE sessionStream;
    if (writing) {
        if (FAILED(fmt(sessionTemp, L"%s.%lu.tmp", sessionFile, GetCurrentProcessId()))) return 0;
        sessionStream = CreateFileW(sessionTemp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    } else {
        sessionExplicit = 0;
        sessionStream = CreateFileW(sessionFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    }
    return sessionStream == INVALID_HANDLE_VALUE ? 0 : (UINT_PTR)sessionStream;
}
