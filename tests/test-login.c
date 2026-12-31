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

#define VEYNDIR_TEST_START
#include "../native/windows/login.h"
int main(void){
    if(GetFileAttributesW(L"Veyndir - Windows.lnk")!=INVALID_FILE_ATTRIBUTES)return 20;
    if(vLogin(0,0)!=0)return 21;
    for(int i=1;i<=7;i++){
        if(vLogin(i,7^i)!=i || vLogin(0,0)!=i)return 30+i;
    }
    if(vLogin(0,3)!=4 || vLogin(0,0)!=4 || vLogin(0,4)!=0 || vLogin(0,0)!=0)return 40;
    if(GetFileAttributesW(L"Veyndir - Windows.lnk")!=INVALID_FILE_ATTRIBUTES)return 41;
    puts("PASS all 7 combinations, partial disable, last link removed");return 0;
}
