#pragma once
// Opt in by creating this file. No always-live copy of the tab list.
// Paths are restored directly into Blood's tab storage.
static WCHAR sessionFile[MAX_PATH];
static int sessionExplicit = 1;
static HANDLE sessionStream = INVALID_HANDLE_VALUE;
static WCHAR sessionTemp[MAX_PATH];

static int sessionLocation(void)
{
#if defined(VEYNDIR_TEST) || defined(VEYNDIR_SHOTS)
    return 0;
#else
    if (*sessionFile) return 1;
    WCHAR base[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, base)) ||
        !PathAppendW(base, L"Veyndir-Sitzung.dat")) return 0;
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
static int sessionIO(void *p, DWORD bytes, int writing)
{
    DWORD n = 0;
    BOOL ok = writing ? WriteFile(sessionStream, p, bytes, &n, NULL)
                      : ReadFile(sessionStream, p, bytes, &n, NULL);
    return ok && n == bytes;
}
void lx_session_end(int commit)
{
    if (sessionStream == INVALID_HANDLE_VALUE) return;
    BOOL closed = CloseHandle(sessionStream);
    sessionStream = INVALID_HANDLE_VALUE;
    if (*sessionTemp) {
        // ReplaceFile requires an existing target. Disabling in another window wins.
        if (!commit || !closed || !sessionEnabled() ||
            !ReplaceFileW(sessionFile, sessionTemp, NULL, 0, NULL, NULL))
            DeleteFileW(sessionTemp);
        *sessionTemp = 0;
    }
}
int lx_session_open(int writing)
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
    if (writing) {
        if (FAILED(fmt(sessionTemp, L"%s.%lu.tmp", sessionFile, GetCurrentProcessId()))) return 0;
        sessionStream = CreateFileW(sessionTemp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    } else {
        sessionExplicit = 0;
        sessionStream = CreateFileW(sessionFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    }
    return sessionStream != INVALID_HANDLE_VALUE;
}

// Transfer only bounded records. Blood owns the format and the commit decision.
int lx_session_words(DWORD *words, DWORD count, int writing)
{
    return (count == 2 || count == 3) && sessionIO(words,count*sizeof *words,writing);
}
int lx_session_path(WCHAR *path, DWORD units, int writing)
{
    if (units < 3 || units >= N || !sessionIO(path,units*sizeof *path,writing)) return 0;
    if (!writing) path[units]=0;
    return !PathIsRelativeW(path);
}
