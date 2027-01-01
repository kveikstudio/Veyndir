#pragma once
#include "locales.generated.h"

static int uiLang, uiChoice;
#define UI(id) (messages[uiLang][id])
static const WCHAR langKey[] = L"Software\\Veyndir", langValue[] = L"Language";

#ifdef VEYNDIR_BLOOD
extern int lx_language_init(const WCHAR *, const WCHAR *, const WCHAR *const *, size_t, int *);
extern void lx_language_menu(HMENU, const WCHAR *, const WCHAR *const *, size_t, int);
extern void lx_language_save(HWND, int, int *, const WCHAR *const *, size_t, const WCHAR *, const WCHAR *,
                             const WCHAR *, const WCHAR *, const WCHAR *, const WCHAR *);
extern int lx_language_suffix(int);

static const WCHAR *pluralSuffix(void)
{
    static const WCHAR *const suffix[] = {L"e", L"", L"s"};
    return suffix[lx_language_suffix(uiLang)];
}
static void languageInit(void)
{
    uiLang = lx_language_init(langKey,langValue,localeCodes,ARRAYSIZE(localeCodes),&uiChoice);
}
static void languageMenu(HMENU settings)
{
    const WCHAR *names[]={UI(601),L"Deutsch",L"English",L"Español",L"Français",L"Italiano",L"Português",L"简体中文",L"日本語"};
    lx_language_menu(settings,UI(600),names,ARRAYSIZE(names),uiChoice);
}
static void languageSave(HWND owner,int choice)
{
    lx_language_save(owner,choice,&uiChoice,localeCodes,ARRAYSIZE(localeCodes),langKey,langValue,
                     L"auto",L"Veyndir",UI(602),UI(603));
}
#else
// The standalone C file-dialog probe links without the Blood runtime.
static void languageInit(void)
{
    WCHAR code[16];
    DWORD bytes=sizeof(code);
    if(RegGetValueW(HKEY_CURRENT_USER,langKey,langValue,RRF_RT_REG_SZ,NULL,code,&bytes)==ERROR_SUCCESS)
        for(int i=0;i<ARRAYSIZE(localeCodes);i++)
            if(!lstrcmpiW(code,localeCodes[i])) {uiChoice=i+1;uiLang=i;return;}
    static const WORD langs[]={LANG_GERMAN,LANG_ENGLISH,LANG_SPANISH,LANG_FRENCH,LANG_ITALIAN,
                               LANG_PORTUGUESE,LANG_CHINESE,LANG_JAPANESE};
    WORD primary=PRIMARYLANGID(GetUserDefaultUILanguage());
    uiLang=1;
    for(int i=0;i<ARRAYSIZE(langs);i++) if(primary==langs[i]) uiLang=i;
}
#endif
