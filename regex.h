#pragma once
// Thompson NFA for filename filters. No backtracking, dynamic code or filesystem access.
// Program and parse storage are allocated only for a re: query. Each search owns its copy.
enum { RX_MAX=384, RX_RANGES=192, RX_DEPTH=24, RX_INF=65535 };
enum { RX_ACCEPT, RX_LITERAL, RX_ANY, RX_START, RX_END, RX_SET, RX_NEGSET,
       RX_FORK, RX_GROUP, RX_BOUNDARY, RX_NONBOUNDARY };
enum { RX_DIGIT=1, RX_SPACE=2, RX_WORD=4 };

typedef struct {
    unsigned short kind,next,other;
    unsigned value;
} RxOp;
typedef struct { unsigned lo,hi,mask; } RxRange;
typedef struct {
    RxOp op[RX_MAX];
    RxRange ranges[RX_RANGES];
    int count,start;
} RxProgram;
typedef struct {
    RxOp op;
    unsigned short minCount,maxCount,prev;
} RxNode;
typedef struct {
    const WCHAR *p;
    RxProgram *program;
    RxNode nodes[RX_MAX];
    unsigned used,rangeCount,work;
    int bad;
} RxParser;

static RxProgram *rxLocal;
static int rxInvalid;

// Keep a surrogate pair together, including for dot, classes and quantifiers.
static unsigned rxRead(const WCHAR **p)
{
    unsigned c=**p;
    if(!c)return 0;
    (*p)++;
    if(c>=0xd800 && c<=0xdbff && **p>=0xdc00 && **p<=0xdfff)
        c=0x10000+((c-0xd800)<<10)+(*(*p)++-0xdc00);
    return c;
}
static int rxEncode(unsigned c,WCHAR *buf)
{
    if(c<=0xffff){buf[0]=(WCHAR)c;return 1;}
    c-=0x10000;
    buf[0]=(WCHAR)(0xd800+(c>>10));buf[1]=(WCHAR)(0xdc00+(c&1023));
    return 2;
}
static unsigned rxFold(unsigned c)
{
    if(c<128)return c>='A' && c<='Z'?c+32:c;
    WCHAR buf[3]={0};
    int len=rxEncode(c,buf);
    CharLowerBuffW(buf,len);
    const WCHAR *p=buf;
    return rxRead(&p);
}
static unsigned rxFlags(unsigned c)
{
    if(!c)return 0;
    if(c<128){
        if(c>='0' && c<='9')return RX_DIGIT|RX_WORD;
        if((c>='a' && c<='z') || c=='_')return RX_WORD;
        return c==' ' || (c>=9 && c<=13)?RX_SPACE:0;
    }
    WCHAR buf[2];WORD flags[2]={0};
    int len=rxEncode(c,buf);
    GetStringTypeW(CT_CTYPE1,buf,len,flags);
    WORD type=flags[0]|flags[1];
    return (type&C1_DIGIT?RX_DIGIT:0)|(type&C1_SPACE?RX_SPACE:0)|
           (type&(C1_ALPHA|C1_DIGIT)?RX_WORD:0);
}
static RxRange rxRange(RxParser *s)
{
    unsigned c=rxRead(&s->p),mask=0;
    if(c=='\\'){
        c=rxRead(&s->p);
        switch(c){
        case 'd':case 'D':mask=RX_DIGIT;break;
        case 'w':case 'W':mask=RX_WORD;break;
        case 's':case 'S':mask=RX_SPACE;break;
        default:
            if(!c || (c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9'))s->bad=1;
        }
        if(mask && c<'a')mask|=8;
    }
    c=rxFold(c);
    return (RxRange){c,c,mask};
}
static int rxNumber(RxParser *s)
{
    if(*s->p<'0' || *s->p>'9')s->bad=1;
    int n=0;
    while(*s->p>='0' && *s->p<='9'){
        n=n*10+(*s->p++-'0');
        if(n>=RX_MAX){s->bad=1;return 0;}
    }
    return n;
}
static int rxParse(RxParser *s,int depth)
{
    if(depth>RX_DEPTH){s->bad=1;return 0;}
    int branches=0,last=0;
    while(!s->bad && *s->p && *s->p!=')'){
        if(s->used+1>=RX_MAX){s->bad=1;return 0;}
        if(*s->p=='|'){
            if(!last){s->bad=1;return 0;}
            s->nodes[last].op.other=(unsigned short)branches;
            branches=last;
            last=0;
            s->p++;continue;
        }
        int id=++s->used;
        RxNode *a=&s->nodes[id];
        a->prev=(unsigned short)last;
        last=id;
        a->minCount=a->maxCount=1;
        WCHAR c=*s->p;
        if(c=='('){
            s->p++;
            if(s->p[0]=='?' && s->p[1]==':')s->p+=2;
            a->op.kind=RX_GROUP;
            a->op.value=rxParse(s,depth+1);
            if(*s->p!=')'){s->bad=1;return 0;}
            s->p++;
        }else if(c=='.' || c=='^' || c=='$'){
            s->p++;
            a->op.kind=c=='.'?RX_ANY:c=='^'?RX_START:RX_END;
        }else if(c=='\\' && (s->p[1]=='b' || s->p[1]=='B')){
            a->op.kind=s->p[1]=='b'?RX_BOUNDARY:RX_NONBOUNDARY;
            s->p+=2;
        }else if(c=='['){
            s->p++;
            a->op.kind=RX_SET;
            if(*s->p=='^'){s->p++;a->op.kind=RX_NEGSET;}
            a->op.value=s->rangeCount;
            while(!s->bad && *s->p && *s->p!=']'){
                if(s->rangeCount==RX_RANGES){s->bad=1;return 0;}
                RxRange r=rxRange(s);
                if(*s->p=='-' && s->p[1] && s->p[1]!=']'){
                    s->p++;
                    RxRange end=rxRange(s);
                    if(r.mask || end.mask || end.lo<r.lo){s->bad=1;return 0;}
                    r.hi=end.lo;
                }
                s->program->ranges[s->rangeCount++]=r;
            }
            if(*s->p!=']' || s->rangeCount==a->op.value){s->bad=1;return 0;}
            s->p++;
            a->op.next=(unsigned short)s->rangeCount;
        }else{
            if(wcschr(L"*+?{}]",c)){s->bad=1;return 0;}
            RxRange r=rxRange(s);
            if(r.mask){
                if(s->rangeCount==RX_RANGES){s->bad=1;return 0;}
                a->op.kind=RX_SET;a->op.value=s->rangeCount;
                s->program->ranges[s->rangeCount++]=r;
                a->op.next=(unsigned short)s->rangeCount;
            }else{
                a->op.kind=RX_LITERAL;a->op.value=r.lo;
            }
        }
        c=*s->p;
        if(c=='?' || c=='*' || c=='+' || c=='{'){
            if(a->op.kind==RX_START || a->op.kind==RX_END || a->op.kind>=RX_BOUNDARY){s->bad=1;return 0;}
            s->p++;
            if(c=='{'){
                a->minCount=a->maxCount=(unsigned short)rxNumber(s);
                if(*s->p==','){
                    s->p++;
                    a->maxCount=*s->p=='}'?RX_INF:(unsigned short)rxNumber(s);
                }
                if(*s->p!='}' || a->maxCount<a->minCount){s->bad=1;return 0;}
                s->p++;
            }else{
                a->minCount=c=='+'?1:0;
                a->maxCount=c=='?'?1:RX_INF;
            }
            // Greedy vs. lazy does not affect a yes/no match.
            if(*s->p=='?')s->p++;
        }
    }
    if(!last)s->bad=1;
    s->nodes[last].op.other=(unsigned short)branches;
    return last;
}
static int rxEmit(RxParser *s,RxOp op)
{
    if(s->program->count>=RX_MAX){s->bad=1;return 0;}
    int n=s->program->count++;
    s->program->op[n]=op;
    return n;
}
static int rxCompileSeq(RxParser *s,int last,int tail);
static int rxAtom(RxParser *s,RxNode *a,int tail)
{
    if(s->bad || ++s->work>4096){s->bad=1;return 0;}
    if(a->op.kind==RX_GROUP)return rxCompileSeq(s,a->op.value,tail);
    RxOp op=a->op;
    op.other=op.next; // end of range list
    op.next=(unsigned short)tail;
    return rxEmit(s,op);
}
static int rxFork(RxParser *s,int left,int right)
{
    return rxEmit(s,(RxOp){RX_FORK,(unsigned short)left,(unsigned short)right,0});
}
static int rxCompileSeq(RxParser *s,int last,int tail)
{
    int result=-1;
    for(int branch=last;branch && !s->bad;branch=s->nodes[branch].op.other){
        int next=tail;
        for(int id=branch;id && !s->bad;id=s->nodes[id].prev){
            RxNode *a=&s->nodes[id];
            int required=a->minCount;
            if(a->maxCount==RX_INF){
                int split=rxFork(s,0,next);
                int repeat=rxAtom(s,a,split);
                s->program->op[split].next=(unsigned short)repeat;
                next=required?repeat:split;
                if(required)required--;
            }else{
                for(int n=a->maxCount;n>required && !s->bad;n--){
                    int optional=rxAtom(s,a,next);
                    next=rxFork(s,optional,next);
                }
            }
            while(required-- && !s->bad)next=rxAtom(s,a,next);
        }
        result=result<0?next:rxFork(s,next,result);
    }
    return result;
}
static RxProgram *rxCompile(const WCHAR *pattern)
{
    RxProgram *p=calloc(1,sizeof *p);
    RxParser *s=calloc(1,sizeof *s);
    if(!p || !s){free(p);free(s);return NULL;}
    s->p=pattern;s->program=p;
    p->count=1; // op zero is the accepting state
    int root=rxParse(s,0);
    if(!s->bad && !*s->p)p->start=rxCompileSeq(s,root,0);
    else s->bad=1;
    if(s->bad){free(p);p=NULL;}
    free(s);return p;
}

typedef struct {
    unsigned short ids[RX_MAX],n;
    unsigned char seen[RX_MAX];
} RxList;
static void rxAdd(RxList *q,int id)
{
    if(!q->seen[id]){
        q->seen[id]=1;
        q->ids[q->n++]=(unsigned short)id;
    }
}
static int rxMatch(RxProgram *p,const WCHAR *text)
{
    RxList queues[2];
    RxList *q=&queues[0],*next=&queues[1];
    q->n=next->n=0;
    memset(q->seen,0,p->count);
    memset(next->seen,0,p->count);
    int first=1;
    unsigned prev=0;
    for(;;){
        unsigned c=rxFold(rxRead(&text)),flags=rxFlags(c);
        rxAdd(q,p->start);
        for(int i=0;i<q->n;i++){
            const RxOp *op=&p->op[q->ids[i]];
            int ok=0;
            switch(op->kind){
            case RX_ACCEPT:return 1;
            case RX_START:if(first)rxAdd(q,op->next);continue;
            case RX_END:if(!c)rxAdd(q,op->next);continue;
            case RX_BOUNDARY:case RX_NONBOUNDARY:
                if(!!((prev^flags)&RX_WORD)==(op->kind==RX_BOUNDARY))rxAdd(q,op->next);
                continue;
            case RX_FORK:rxAdd(q,op->next);rxAdd(q,op->other);continue;
            case RX_ANY:ok=1;break;
            case RX_LITERAL:ok=op->value==c;break;
            case RX_SET:case RX_NEGSET:
                for(unsigned j=op->value;j<op->other;j++){
                    const RxRange *r=&p->ranges[j];
                    if(r->mask ? (!!(flags&r->mask)!=!!(r->mask&8)) : (c>=r->lo && c<=r->hi)){ok=1;break;}
                }
                if(op->kind==RX_NEGSET)ok=!ok;
                break;
            }
            if(c && ok)rxAdd(next,op->next);
        }
        if(!c)return 0;
        prev=flags;first=0;
        memset(q->seen,0,p->count);q->n=0;
        RxList *tmp=q;q=next;next=tmp;
    }
}
static void rxFilter(const WCHAR *query)
{
    free(rxLocal);rxLocal=NULL;rxInvalid=0;
    if(!_wcsnicmp(query,L"re:",3)){
        rxLocal=rxCompile(query+3);
        rxInvalid=!rxLocal;
    }
}
