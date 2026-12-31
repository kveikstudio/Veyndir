#pragma once
// Only the per-user filesystem-directory default verb. Never touch Folder,
// Drive, the global open command, login settings, shortcuts or shell hooks.
#include <winreg.h>
static const WCHAR shellDirectoryKey[] = L"Software\\Classes\\Directory\\shell";
static const WCHAR shellVeyndirVerb[] = L"Veyndir.OpenFolder";

typedef struct
{
    DWORD present;
    WCHAR name[1024];
} ShellDefault;

// Refuse malformed, unexpectedly long or non-string defaults rather than
// converting them. A missing value and an empty value must restore differently.
static int shellReadDefault(HKEY key, LPCWSTR value, ShellDefault *out)
{
    DWORD type, bytes = sizeof(out->name);
    ZeroMemory(out, sizeof *out);
    LSTATUS result = RegQueryValueExW(key, value, NULL, &type, (BYTE *)out->name, &bytes);
    if (result == ERROR_FILE_NOT_FOUND)
        return 1;
    if (result != ERROR_SUCCESS || type != REG_SZ || bytes < sizeof(WCHAR) ||
        bytes % sizeof(WCHAR) || out->name[bytes / sizeof(WCHAR) - 1] ||
        (wcslen(out->name) + 1) * sizeof(WCHAR) != bytes)
        return 0;
    out->present = 1;
    return 1;
}
static int shellPutString(HKEY key, LPCWSTR value, LPCWSTR text)
{
    return RegSetValueExW(key, value, 0, REG_SZ, (const BYTE *)text,
                          (DWORD)((wcslen(text) + 1) * sizeof(WCHAR))) == ERROR_SUCCESS;
}
static int shellOptionEnabled(void)
{
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, shellDirectoryKey, 0, KEY_QUERY_VALUE, &key))
        return 0;
    ShellDefault current;
    int enabled = shellReadDefault(key, NULL, &current) && !lstrcmpiW(current.name, shellVeyndirVerb);
    RegCloseKey(key);
    return enabled;
}
static int shellOwnRegistration(HKEY key, ShellDefault *backup)
{
    HKEY verb;
    if (RegOpenKeyExW(key, shellVeyndirVerb, 0, KEY_QUERY_VALUE, &verb))
        return 0;
    DWORD marker, type, n = sizeof(marker);
    int valid = !RegQueryValueExW(verb, L"VeyndirBackup", NULL, &type, (BYTE *)&marker, &n) &&
                type == REG_DWORD && n == sizeof(marker) && shellReadDefault(verb, L"Previous", backup) &&
                marker == 0x4c494e00 + backup->present && lstrcmpiW(backup->name, shellVeyndirVerb);
    RegCloseKey(verb);
    return valid;
}
static int shellDeleteVerb(HKEY key)
{
    // Delete only our two specific keys. A nested third-party key blocks removal.
    LSTATUS rc = RegDeleteKeyW(key, L"Veyndir.OpenFolder\\command");
    if (rc && rc != ERROR_FILE_NOT_FOUND)
        return 0;
    return !RegDeleteKeyW(key, shellVeyndirVerb);
}
static int shellSameDefault(HKEY key, const ShellDefault *before)
{
    ShellDefault now;
    return shellReadDefault(key, NULL, &now) && now.present == before->present &&
           !wcscmp(now.name, before->name);
}
static int shellEnableAt(HKEY key, const ShellDefault *before)
{
    WCHAR exe[2048], command[2070];
    DWORD len = GetModuleFileNameW(NULL, exe, ARRAYSIZE(exe));
    if (!len || len >= ARRAYSIZE(exe) || wcschr(exe, '%') || exe[1] != ':' ||
        GetDriveTypeW((WCHAR[]){exe[0], ':', '\\', 0}) != DRIVE_FIXED ||
        FAILED(fmt(command, L"\"%s\" \"%%1\"", exe)) || !lstrcmpiW(before->name, shellVeyndirVerb))
        return 0;
    DWORD disposition;
    HKEY verb;
    if (RegCreateKeyExW(key, shellVeyndirVerb, 0, NULL, 0, KEY_WRITE, NULL, &verb, &disposition))
        return 0;
    if (disposition != REG_CREATED_NEW_KEY)
    {
        RegCloseKey(verb);
        return 0;
    }
    // Commit the default last. Failure before that leaves the old verb active.
    DWORD marker = 0x4c494e00 + before->present;
    HKEY cmd;
    int ok = shellPutString(verb, NULL, UI(374)) &&
             (!before->present || shellPutString(verb, L"Previous", before->name)) &&
             !RegSetValueExW(verb, L"VeyndirBackup", 0, REG_DWORD, (const BYTE *)&marker, sizeof(marker)) &&
             !RegCreateKeyExW(verb, L"command", 0, NULL, 0, KEY_WRITE, NULL, &cmd, NULL);
    if (ok)
    {
        ok = shellPutString(cmd, NULL, command);
        RegCloseKey(cmd);
    }
    RegCloseKey(verb);
    ok = ok && shellSameDefault(key, before) && shellPutString(key, NULL, shellVeyndirVerb);
    if (!ok)
        shellDeleteVerb(key);
    return ok;
}
static int shellDisableAt(HKEY key, const ShellDefault *before)
{
    ShellDefault backup;
    if (!shellOwnRegistration(key, &backup) || !shellSameDefault(key, before))
        return 0;
    if (!lstrcmpiW(before->name, shellVeyndirVerb))
    {
        if (backup.present ? !shellPutString(key, NULL, backup.name) : RegDeleteValueW(key, NULL) != ERROR_SUCCESS)
            return 0;
    }
    // When another app has taken over, leave its current default alone.
    return shellDeleteVerb(key);
}
static void shellOptionToggle(void)
{
    const REGSAM rights = KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_CREATE_SUB_KEY | KEY_ENUMERATE_SUB_KEYS;
    HKEY key = NULL;
    ShellDefault current = {0}, backup;
    LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, shellDirectoryKey, 0, rights, &key);
    if (status != ERROR_FILE_NOT_FOUND && (status != ERROR_SUCCESS || !shellReadDefault(key, NULL, &current)))
    {
        if (!status) RegCloseKey(key);
        issue(UI(376));
        return;
    }
    int activeNow = !lstrcmpiW(current.name, shellVeyndirVerb);
    int clean = !activeNow && key && shellOwnRegistration(key, &backup);
    LPCWSTR prompt = activeNow ? UI(377)
        : clean ? UI(378)
        : UI(379);
    if (MessageBoxW(win, prompt, UI(380), MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES)
    {
        int ok = (key || !RegCreateKeyExW(HKEY_CURRENT_USER, shellDirectoryKey, 0, NULL, 0, rights,
                                          NULL, &key, NULL)) &&
                 (activeNow || clean ? shellDisableAt(key, &current) : shellEnableAt(key, &current));
        if (ok)
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
        else
            issue(UI(381));
    }
    if (key) RegCloseKey(key);
}
