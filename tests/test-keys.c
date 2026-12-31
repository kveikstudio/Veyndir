#define COBJMACROS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#define DIR FILE_ATTRIBUTE_DIRECTORY
#define N 32768
#define fmt(a, ...) StringCchPrintfW(a, ARRAYSIZE(a), __VA_ARGS__)
#define cp(a,b) StringCchCopyW(a,ARRAYSIZE(a),b)
typedef unsigned long long U;
static HWND win,list;
static struct Test {DWORD attr;WCHAR *name;} *view[2];
static int visible;
static WCHAR cwd[N];
static int selected(void){return -1;}
static HRESULT join(WCHAR *out, WCHAR *a,WCHAR *b){return StringCchPrintfW(out,N,L"%s\\%s",a,b);}
static void issue(const WCHAR *s){wprintf(L"issue %ls\n",s);}

static int windowsKey,shiftKey,received;
static SHORT WINAPI testState(int key){
    if(key==VK_LWIN && windowsKey) return (SHORT)0x8000;
    if(key==VK_SHIFT && shiftKey)return (SHORT)0x8000;
    return 0;
}
static BOOL WINAPI onPost(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_APP+176)received++;
    return TRUE;
}
#define GetAsyncKeyState testState
#define SendInput(a,b,c) 2
#define PostMessageW onPost
#define CallNextHookEx(a,b,c,d) 0
#include "../native/windows/integration.h"
int main(void){
    KBDLLHOOKSTRUCT event={0};
    event.vkCode='E';
    if(vRemap(0,WM_KEYDOWN,(LPARAM)&event)) return 1;
    windowsKey=1;shiftKey=1;
    if(vRemap(0,WM_KEYDOWN,(LPARAM)&event))return 2;
    shiftKey=0;event.vkCode='R';
    if(vRemap(0,WM_KEYDOWN,(LPARAM)&event))return 3;
    event.vkCode='E';
    if(!vRemap(0,WM_KEYDOWN,(LPARAM)&event))return 4;
    if(!vRemap(0,WM_KEYDOWN,(LPARAM)&event)||received!=1)return 5;
    windowsKey=0;event.flags=LLKHF_UP;
    if(!vRemap(0,WM_KEYUP,(LPARAM)&event)||vDown)return 6;
    event.flags=0;
    if(vRemap(0,WM_KEYDOWN,(LPARAM)&event))return 7;
    puts("PASS Win+E, repeat, keyup, Shift, plain E and unrelated shortcut");
    return 0;
}
