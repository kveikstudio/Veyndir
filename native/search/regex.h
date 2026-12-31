#pragma once
// The Thompson compiler and matcher live in src/regex.blood. Each re: filter
// owns one program. Keep this layout in sync with Blood's @repr(C) types.
typedef struct {
    unsigned short kind,next,other;
    unsigned value;
} RxOp;
typedef struct { unsigned lo,hi,mask; } RxRange;
typedef struct {
    RxOp ops[384];
    RxRange ranges[192];
    int count,start;
} RxProgram;
_Static_assert(sizeof(RxProgram)==6920, "Unexpected regex ABI");

extern int lx_rx_compile(RxProgram *p,const WCHAR *text,size_t units);
extern int lx_rx_match(const RxProgram *p,const WCHAR *text,size_t units);
static RxProgram *rxLocal;
static int rxInvalid;

static int rxEncode(unsigned c,WCHAR *buf)
{
    if(c<=0xffff){buf[0]=(WCHAR)c;return 1;}
    c-=0x10000;
    buf[0]=(WCHAR)(0xd800+(c>>10));buf[1]=(WCHAR)(0xdc00+(c&1023));
    return 2;
}

unsigned lx_rx_fold(unsigned c)
{
    WCHAR buf[2];
    int len=rxEncode(c,buf);
    CharLowerBuffW(buf,len);
    if(len==2 && buf[0]>=0xd800 && buf[0]<=0xdbff && buf[1]>=0xdc00 && buf[1]<=0xdfff)
        return 0x10000+((buf[0]-0xd800)<<10)+(buf[1]-0xdc00);
    return buf[0];
}

unsigned lx_rx_flags(unsigned c)
{
    WCHAR buf[2];WORD flags[2]={0};
    int len=rxEncode(c,buf);
    GetStringTypeW(CT_CTYPE1,buf,len,flags);
    WORD type=flags[0]|flags[1];
    return (type&C1_DIGIT?1:0)|(type&C1_SPACE?2:0)|(type&(C1_ALPHA|C1_DIGIT)?4:0);
}

static RxProgram *rxCompile(const WCHAR *pattern)
{
    RxProgram *p=calloc(1,sizeof *p);
    if(p && !lx_rx_compile(p,pattern,wcslen(pattern))){free(p);return NULL;}
    return p;
}

static int rxMatch(const RxProgram *p,const WCHAR *text)
{
    return lx_rx_match(p,text,wcslen(text));
}

static void rxFilter(const WCHAR *query)
{
    free(rxLocal);rxLocal=NULL;rxInvalid=0;
    if(!_wcsnicmp(query,L"re:",3)){
        rxLocal=rxCompile(query+3);
        rxInvalid=!rxLocal;
    }
}
