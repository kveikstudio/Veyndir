// File metadata and commands which operate on the current Windows folder.
extern int lx_cloud(DWORD attr, DWORD state);
// Some processes receive disguised placeholders (even a fully synchronized
// directory then looks like an ordinary folder). Request real metadata on
// enumeration threads only. No provider settings or pin state are changed.
static void exposeCloudMetadata(void)
{
    typedef CHAR(WINAPI * ModeFn)(CHAR);
    ModeFn mode = (ModeFn)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlSetThreadPlaceholderCompatibilityMode");
    if (mode)
        mode(2); // PHCM_EXPOSE_PLACEHOLDERS
}
static const WCHAR *cloudNames(int i) {
    const WCHAR *names[] = {
    L"", UI(536), UI(537), UI(538), UI(539), UI(540), UI(291)};
    return names[i];
}
static int cloudState(const WIN32_FIND_DATAW *d)
{
    typedef DWORD(WINAPI * CloudFn)(DWORD, DWORD);
    static CloudFn stateFn;
    static int loaded;
    if (!(d->dwFileAttributes & (LINK | 0x005c1000)))
        return 0;
    if (!loaded)
    {
        HMODULE mod = LoadLibraryExW(L"cldapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (mod)
            stateFn = (CloudFn)GetProcAddress(mod, "CfGetPlaceholderStateFromAttributeTag");
        loaded = 1;
    }
    DWORD state = stateFn ? stateFn(d->dwFileAttributes, d->dwReserved0) : 0;
    return lx_cloud(d->dwFileAttributes, state);
}
static void terminalHere(const WCHAR *path)
{
    WCHAR app[MAX_PATH], fallback[MAX_PATH];
    SHELLEXECUTEINFOW se = {.cbSize = sizeof se,
                            .hwnd = win,
                            .lpVerb = L"open",
                            .lpDirectory = path,
                            .nShow = SW_SHOWNORMAL,
                            .fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC};
    // Pass the path via working directory, never as command text.
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, app)) &&
        PathAppendW(app, L"Microsoft\\WindowsApps\\wt.exe"))
    {
        se.lpFile = app;
        se.lpParameters = L"-d .";
        if (ShellExecuteExW(&se))
            return;
    }
    if (GetSystemDirectoryW(fallback, MAX_PATH) && PathAppendW(fallback, L"WindowsPowerShell\\v1.0\\powershell.exe"))
    {
        se.lpFile = fallback;
        se.lpParameters = L"-NoLogo -NoProfile";
        if (ShellExecuteExW(&se))
            return;
    }
    issue(UI(546));
}
static void folderMenu(void)
{
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 53, UI(547));
    AppendMenuW(menu, MF_STRING, 20, UI(548));
    AppendMenuW(menu, MF_STRING, 30, UI(549));
    AppendMenuW(menu, MF_STRING, 35, UI(550));
    AppendMenuW(menu, MF_STRING, 37, UI(551));
    tagsMenu(menu);
    AppendMenuW(menu, MF_STRING | (canUndo() ? 0 : MF_GRAYED), 52, UI(552));
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, 50, gallery ? UI(553) : UI(554));
    AppendMenuW(menu, MF_STRING | ((flags & 1) ? MF_CHECKED : 0), 24, UI(555));
    AppendMenuW(menu, MF_STRING | ((flags & 2) ? MF_CHECKED : 0), 25, UI(556));
    AppendMenuW(menu, MF_STRING, 4, UI(557));
    POINT p;
    GetCursorPos(&p);
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, win, NULL);
    DestroyMenu(menu);
    if (id)
        post(id);
}
static void extraMenu(void)
{
    HMENU menu = CreatePopupMenu();
    int idx = selected(), file = idx >= 0 && idx < visible;
    AppendMenuW(menu, MF_STRING | (dualPath()?MF_CHECKED:0), 80, UI(558));
    AppendMenuW(menu, MF_STRING, 81, UI(559));
    AppendMenuW(menu, MF_STRING, 82, UI(560));
    AppendMenuW(menu, MF_STRING, 84, UI(561));
    AppendMenuW(menu, MF_STRING | (searchMode ? MF_GRAYED : 0), 210, UI(630));
    tagsMenu(menu);
    AppendMenuW(menu, MF_STRING | (file && !searchMode ? 0 : MF_GRAYED),83,UI(562));
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING | (file ? 0 : MF_GRAYED), 51, UI(248));
    AppendMenuW(menu, MF_STRING | (file && !searchMode ? 0 : MF_GRAYED), 55, UI(250));
    AppendMenuW(menu, MF_STRING | (file && !searchMode && archiveType(view[idx]->name) ? 0 : MF_GRAYED), 56,
                UI(251));
    AppendMenuW(menu, MF_STRING | (file ? 0 : MF_GRAYED), 38, UI(563));
    AppendMenuW(menu, MF_STRING, 53, UI(547));
    AppendMenuW(menu, MF_STRING, 39, UI(564));
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING | ((flags & 1) ? MF_CHECKED : 0), 24, UI(555));
    AppendMenuW(menu, MF_STRING | ((flags & 2) ? MF_CHECKED : 0), 25, UI(556));
    AppendMenuW(menu, MF_STRING, 26, UI(565));
    HMENU settings=CreatePopupMenu();
    languageMenu(settings);
    themeMenu(settings);
    thumbMenu(settings);
    AppendMenuW(settings,MF_STRING | (sessionEnabled()?MF_CHECKED:0),85,UI(566));
    AppendMenuW(settings,MF_STRING | (shellOptionEnabled()?MF_CHECKED:0),86,UI(567));
    AppendMenuW(settings,MF_SEPARATOR,0,NULL);
    int savedIntegration=vLogin(0,0);
    if(savedIntegration<0)savedIntegration=0;
    AppendMenuW(settings,MF_STRING|((vEnabled(1)||(savedIntegration&1))?MF_CHECKED:0),87,UI(568));
    AppendMenuW(settings,MF_STRING|((vEnabled(2)||(savedIntegration&2))?MF_CHECKED:0),88,UI(569));
    AppendMenuW(settings,MF_STRING|((FindWindowW(vDeskClass,NULL)||(savedIntegration&4))?MF_CHECKED:0),89,UI(570));
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)settings,UI(571));
    AppendMenuW(menu, MF_STRING, 203, UI(609));
    AppendMenuW(menu, MF_STRING, 48, UI(572));
    RECT rect;
    GetWindowRect(buttons[11], &rect);
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN, rect.right, rect.bottom, 0, win, NULL);
    DestroyMenu(menu);
    if (id)
        post(id);
}
