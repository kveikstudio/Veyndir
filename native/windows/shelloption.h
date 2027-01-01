#pragma once
#include <winreg.h>
// Only the per-user filesystem-directory default verb. Never touch Folder,
// Drive, the global open command, login settings, shortcuts or shell hooks.
static const WCHAR shellDirectoryKey[] = L"Software\\Classes\\Directory\\shell";
static const WCHAR shellVeyndirVerb[] = L"Veyndir.OpenFolder";

extern int lx_folder_enabled(HKEY,LPCWSTR,LPCWSTR);
extern void lx_folder_toggle(HWND,HKEY,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR);

static int shellOptionEnabled(void)
{
    return lx_folder_enabled(HKEY_CURRENT_USER,shellDirectoryKey,shellVeyndirVerb);
}
static void shellOptionToggle(void)
{
    lx_folder_toggle(win,HKEY_CURRENT_USER,shellDirectoryKey,shellVeyndirVerb,
                     L"command",L"Veyndir.OpenFolder\\command",L"Previous",L"VeyndirBackup");
}
