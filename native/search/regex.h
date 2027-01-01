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

extern RxProgram *lx_rx_new(const WCHAR *,size_t);
extern RxProgram *lx_rx_filter(RxProgram *,const WCHAR *,size_t,int *);
extern int lx_rx_match(const RxProgram *,const WCHAR *,size_t);
static RxProgram *rxLocal;
static int rxInvalid;

static RxProgram *rxCompile(const WCHAR *pattern){return lx_rx_new(pattern,wcslen(pattern));}
static int rxMatch(const RxProgram *p,const WCHAR *text){return lx_rx_match(p,text,wcslen(text));}
static void rxFilter(const WCHAR *query){rxLocal=lx_rx_filter(rxLocal,query,wcslen(query),&rxInvalid);}
