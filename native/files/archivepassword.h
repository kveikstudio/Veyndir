#pragma once
// Only the UI thread displays a prompt, after an explicit extraction request.
// ES_PASSWORD keeps the input masked. Never use environment variables, files,
// command-line switches or credential storage to transport the entered value.
typedef struct { HWND edit; LxArchiveJob *job; int accepted; } ArPrompt;
_Static_assert(sizeof(ArPrompt)==24 && offsetof(ArPrompt,accepted)==16,"ArchivePrompt");
extern LRESULT CALLBACK lx_win_ar_prompt(HWND,UINT,WPARAM,LPARAM);
extern int lx_ar_prompt(HWND,HWND,const WCHAR*,WNDPROC,ArPrompt*,const WCHAR*);
// SecureZeroMemory cannot be optimized away after the last access.
void lx_ar_clear_secret(WCHAR *text,size_t units){SecureZeroMemory(text,units*sizeof(WCHAR));}
static int arPassword(LxArchiveJob *j)
{
    ArPrompt p={.job=j};
    busy++;
    int accepted=lx_ar_prompt(win,list,L"VeyndirArchiveKey",lx_win_ar_prompt,&p,j->source);
    busy--;
    return accepted;
}
// Windows libarchive cannot decode all encrypted RAR/7z files. Offer to open the
// archive in the explicitly installed GUI, never an executable beside the input.
extern int lx_ab_offer(HWND,const WCHAR*,size_t);
static int arOfferExternal(const WCHAR *source){return lx_ab_offer(win,source,wcslen(source)+1);}
