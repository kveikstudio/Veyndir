#pragma once
#include "locales.generated.h"

// Catalog order matches scripts/locales.ps1. Select once before starting workers.
static int uiLang, uiChoice;
#define UI(id) (messages[uiLang][id])
static const WCHAR *pluralSuffix(void)
{
    return uiLang == 0 ? L"e" : uiLang == 4 || uiLang >= 6 ? L"" : L"s";
}
static void languageInit(void)
{
    WCHAR code[16];
    DWORD bytes=sizeof(code);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Veyndir",L"Language",RRF_RT_REG_SZ,NULL,code,&bytes)==ERROR_SUCCESS)
        for(int i=0;i<ARRAYSIZE(localeCodes);i++)
            if(!lstrcmpiW(code,localeCodes[i])) {uiChoice=i+1;uiLang=i;return;}
    switch(PRIMARYLANGID(GetUserDefaultUILanguage())) {
    case LANG_GERMAN: uiLang=0; break;
    case LANG_SPANISH: uiLang=2; break;
    case LANG_FRENCH: uiLang=3; break;
    case LANG_ITALIAN: uiLang=4; break;
    case LANG_PORTUGUESE: uiLang=5; break;
    case LANG_CHINESE: uiLang=6; break;
    case LANG_JAPANESE: uiLang=7; break;
    default: uiLang=1;
    }
}
static void languageMenu(HMENU settings)
{
    const WCHAR *names[]={UI(601),L"Deutsch",L"English",L"Español",L"Français",L"Italiano",L"Português",L"简体中文",L"日本語"};
    HMENU langs=CreatePopupMenu();
    for(int i=0;i<ARRAYSIZE(names);i++)
        AppendMenuW(langs,MF_STRING|(uiChoice==i?MF_CHECKED:0),90+i,names[i]);
    AppendMenuW(settings,MF_POPUP,(UINT_PTR)langs,UI(600));
}
static void languageSave(HWND owner,int choice)
{
    if(choice==uiChoice)return;
    const WCHAR *code=choice?localeCodes[choice-1]:L"auto";
    LONG err=RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Veyndir",L"Language",REG_SZ,code,(lstrlenW(code)+1)*sizeof(WCHAR));
    if(!err)uiChoice=choice;
    MessageBoxW(owner,err?UI(603):UI(602),L"Veyndir",MB_OK|(err?MB_ICONERROR:MB_ICONINFORMATION));
}
