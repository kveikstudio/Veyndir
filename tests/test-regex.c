#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "regex.h"
static int fail=0, tests=0;
static void check(const WCHAR *p,const WCHAR *s,int expected){
    RxProgram *r=rxCompile(p);
    int got=r?rxMatch(r,s):-1;
    tests++;
    if(got!=expected){wprintf(L"FAIL %ls tested %ls got %d exp %d\n",p,s,got,expected);fail++;}
    free(r);
}
int lx_regex_checks(void){
    check(L"^IMG_\\d{4}\\.(jpg|png)$",L"img_2026.JPG",1);
    check(L"^IMG_\\d{4}\\.(jpg|png)$",L"IMG_202612.PNG",0);
    check(L"^IMG_\\d{4}\\.(jpg|png)$",L"IMG_2026.png",1);
    check(L"(cat|dog|cow)s?$",L"homeCOWS",1);
    check(L"(cat|dog|cow)s?$",L"dogs2",0);
    check(L"(ab(c|d)){1,3}x",L"abcabdx",1);
    check(L"^(ab(c|d)){1,3}x",L"abcabdabdabcx",0);
    check(L"^a{2,}z",L"az",0);
    check(L"^a{2,}z",L"aaaz",1);
    check(L"^a{0,}z",L"z",1);
    check(L"^a{0}z",L"z",1);
    check(L"^a{0}z",L"az",0);
    check(L"^a{0,1}z",L"az",1);
    check(L"^a{0,1}z",L"aaz",0);
    check(L"^a{0,1}z",L"z",1);
    check(L"^a+?b",L"aaaab",1);
    check(L"^a(?:foo|x|z)?b$",L"afoob",1);
    check(L"^a(?:foo|x|z)?b$",L"ab",1);
    check(L"^[ÄÜÖß]+$",L"öÄß",1);
    check(L"^\\w+\\s+你好\\.txt$",L"Öl 你好.TXT",1);
    check(L"^\\w+\\s+你好\\.txt$",L"Öl 你好.TX",0);
    check(L"^\\d+$",L"١٢٣",1);
    check(L"^a\\b",L"a.txt",1);
    check(L"^a\\B",L"a.txt",0);
    check(L"^a\\B",L"ax",1);
    check(L"^.$",L"😍",1);
    check(L"^[😍🎵]$",L"🎵",1);
    check(L"^[^0-9_]+$",L"abC",1);
    check(L"^[^0-9_]+$",L"ab0c",0);
    check(L"^[\\D_]+$",L"abc_",1);
    check(L"^[\\D_]+$",L"abc_2",0);
    check(L"^(a?)*$",L"aaaaaaaaa",1);
    check(L"^(a?)*$",L"aaaaaaaab",0);
    check(L"(a|b)*(abc|xyz)$",L"aabc",1);
    check(L"(^foo|bar$)",L"zbar",1);
    check(L"(^foo|bar$)",L"zzzfoox",0);
    const WCHAR *invalid[]={L"(",L")",L"[",L"[x-",L"[z-a]",L"[]",L"a|",L"(|b)",L"a**",L"^?",L"(?=x)",L"(aa)\\1",L"\\",L"\\k",L"a{4,2}",L"x{65536}",L"(a{300}){6}",L"*",L""};
    for(size_t i=0;i<ARRAYSIZE(invalid);i++)check(invalid[i],L"anything",-1);
    rxFilter(L"re:^abc$");if(rxInvalid||!rxLocal||!rxMatch(rxLocal,L"abc"))fail++;
    rxFilter(L"re:(");if(!rxInvalid||rxLocal)fail++;
    rxFilter(L"ext:pdf");if(rxInvalid||rxLocal)fail++;
    // Exercise repeated queue stamp rollover on an input longer than a filename.
    WCHAR longname[8193]; wmemset(longname,'a',8192);longname[8192]=0;
    check(L"^(a?)*$",longname,1);
    longname[8191]='!';
    check(L"^(a?)*$",longname,0);
    LARGE_INTEGER start,stop,hz;QueryPerformanceFrequency(&hz);
    WCHAR bad[256];wmemset(bad,'a',253);bad[253]='!';bad[254]=0;
    rxFilter(L"re:^(a+)+$");
    QueryPerformanceCounter(&start);
    for(int i=0;i<10000;i++){if(rxMatch(rxLocal,bad))fail++;}
    QueryPerformanceCounter(&stop);
    printf("%d tests, %d failures. Adversarial 10k x 254 chars %.2fms. Program %zu bytes.\n",tests,fail,1000.0*(stop.QuadPart-start.QuadPart)/hz.QuadPart,sizeof(RxProgram));
    rxFilter(L"");
    return fail?1:0;
}
