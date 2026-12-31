#pragma once
// Opt in by creating this file. No always-live copy of the tab list.
// The temporary restore buffer is released before the initial folder is read.
static WCHAR sessionFile[MAX_PATH];
static int sessionExplicit = 1;
static HANDLE sessionStream = INVALID_HANDLE_VALUE;
static WCHAR sessionTemp[MAX_PATH];
static int sessionLeft;
static unsigned sessionCurrent;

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
static void sessionEnd(int commit)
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
int lx_session_begin(int count, int selectedTab)
{
    // Explicit destinations bypass session restore, including the shell
    // folder lookup. Keep the saved tabs untouched when this window closes.
    if (!count) {
        int argc = 0;
        WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        int explicitPath = !argv || argc > 1;
        LocalFree(argv);
        if (explicitPath) return 0;
    } else if (sessionExplicit) return 0;
    if (!sessionEnabled()) return 0;
    DWORD header[3] = {0x3144534c, (DWORD)count, (DWORD)selectedTab};
    if (count) {
        if (count > 32 || selectedTab < 0 || selectedTab >= count) return 0;
        if (FAILED(fmt(sessionTemp, L"%s.%lu.tmp", sessionFile, GetCurrentProcessId()))) return 0;
        sessionStream = CreateFileW(sessionTemp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    } else {
        sessionExplicit = 0;
        sessionStream = CreateFileW(sessionFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    }
    if (sessionStream == INVALID_HANDLE_VALUE) return 0;
    if (!sessionIO(header, sizeof header, count != 0) || header[0] != 0x3144534c ||
        !header[1] || header[1] > 32 || header[2] >= header[1]) {
        sessionEnd(0);
        return 0;
    }
    sessionLeft = header[1];
    sessionCurrent = header[2];
    return sessionLeft;
}
int lx_session_read(WCHAR *out)
{
    DWORD meta[2];
    if (!sessionIO(meta, sizeof meta, 0) || meta[0] < 3 || meta[0] >= N || meta[1] > 1 ||
        !sessionIO(out, meta[0] * sizeof(WCHAR), 0)) goto fail;
    out[meta[0]] = 0;
    if (wcslen(out) != meta[0] || PathIsRelativeW(out) || wcspbrk(out, L"*?")) goto fail;
    if (!--sessionLeft) sessionEnd(0);
    return (int)(meta[0] * 2 + meta[1]);
fail:
    sessionEnd(0);
    return 0;
}
int lx_session_selected(void) { return sessionCurrent; }
void lx_session_write(const WCHAR *path, int tiles)
{
    if (sessionStream == INVALID_HANDLE_VALUE) return;
    DWORD meta[2] = {(DWORD)wcslen(path), (DWORD)tiles};
    if (meta[0] >= N || !sessionIO(meta, sizeof meta, 1) ||
        !sessionIO((void *)path, meta[0] * sizeof(WCHAR), 1)) sessionEnd(0);
    else if (!--sessionLeft) sessionEnd(1);
}
