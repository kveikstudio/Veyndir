#pragma once
// Native Windows.Data.Pdf, loaded on first use by the preview MTA.
#include <windows.data.pdf.h>
#include <wincodec.h>
#include <asyncinfo.h>
#include <roapi.h>
#include <winstring.h>

typedef __x_ABI_CWindows_CData_CPdf_CIPdfDocumentStatics PdfFactory;
typedef __x_ABI_CWindows_CData_CPdf_CIPdfDocument PdfDocument;
typedef __x_ABI_CWindows_CData_CPdf_CIPdfPage PdfPage;
typedef __x_ABI_CWindows_CData_CPdf_CIPdfPageRenderOptions PdfOptions;
typedef __x_ABI_CWindows_CStorage_CStreams_CIRandomAccessStream PdfStream;
typedef __FIAsyncOperation_1_Windows__CData__CPdf__CPdfDocument PdfLoad;
typedef __x_ABI_CWindows_CFoundation_CIAsyncAction PdfAction;
typedef __x_ABI_CWindows_CFoundation_CSize PdfSize;

#define PDF_TRY(op) do { HRESULT hr_=(op); if(FAILED(hr_))return hr_; } while(0)
#define PDF_DROP(obj) do { if(obj) (obj)->lpVtbl->Release(obj); } while(0)

typedef HRESULT(WINAPI *PdfWrap)(IStream*,DWORD,REFIID,void**);
typedef void(WINAPI *PdfUninit)(void);
typedef HRESULT(WINAPI *PdfActivate)(HSTRING,IInspectable**);
typedef struct {
    PdfWrap wrap;
    PdfUninit uninit;
    PdfActivate activate;
    HSTRING_HEADER header;
    HSTRING opt;
    PdfFactory *factory;
    PdfDocument *doc;
    PdfPage *page;
    PdfLoad *load;
    PdfAction *render;
    PdfOptions *opts;
    IInspectable *obj;
    PdfStream *in,*out;
    IStream *src,*dest;
    IAsyncInfo *async;
    IWICImagingFactory *wic;
    IWICBitmapDecoder *decoder;
    IWICBitmapFrameDecode *frame;
    IWICFormatConverter *convert;
} PdfContext;

static const GUID pdfStreamId={0x905a0fe1,0xbc53,0x11df,{0x8c,0x49,0x00,0x1e,0x4f,0xc6,0x86,0xda}};
static const GUID pdfAsyncId={0x36,0,0,{0xc0,0,0,0,0,0,0,0x46}};

HRESULT lx_pdf_start(PdfContext *c,HMODULE base,HMODULE sh)
{
    static const GUID factoryId={0x433a0b5f,0xc007,0x4788,{0x90,0xf2,0x08,0x14,0x3d,0x92,0x25,0x99}};
    static const WCHAR docName[]=L"Windows.Data.Pdf.PdfDocument";
    static const WCHAR optName[]=L"Windows.Data.Pdf.PdfPageRenderOptions";
    typedef HRESULT(WINAPI *Init)(RO_INIT_TYPE);
    typedef HRESULT(WINAPI *StringRef)(PCWSTR,UINT32,HSTRING_HEADER*,HSTRING*);
    typedef HRESULT(WINAPI *Factory)(HSTRING,REFIID,void**);
    c->wrap=(PdfWrap)GetProcAddress(sh,"CreateRandomAccessStreamOverStream");
    Init init=(Init)GetProcAddress(base,"RoInitialize");
    PdfUninit uninit=(PdfUninit)GetProcAddress(base,"RoUninitialize");
    StringRef stringRef=(StringRef)GetProcAddress(base,"WindowsCreateStringReference");
    Factory factory=(Factory)GetProcAddress(base,"RoGetActivationFactory");
    c->activate=(PdfActivate)GetProcAddress(base,"RoActivateInstance");
    HSTRING_HEADER header; HSTRING name;
    if(!c->wrap||!init||!uninit||!stringRef||!factory||!c->activate)return E_NOTIMPL;
    PDF_TRY(init(RO_INIT_MULTITHREADED));
    c->uninit=uninit;
    PDF_TRY(stringRef(docName,ARRAYSIZE(docName)-1,&header,&name));
    PDF_TRY(stringRef(optName,ARRAYSIZE(optName)-1,&c->header,&c->opt));
    return factory(name,&factoryId,(void**)&c->factory);
}

HRESULT lx_pdf_open(PdfContext *c,IStream *src)
{
    c->src=src;
    PDF_TRY(c->wrap(src,0,&pdfStreamId,(void**)&c->in));
    PDF_TRY(c->factory->lpVtbl->LoadFromStreamAsync(c->factory,c->in,&c->load));
    return IUnknown_QueryInterface((IUnknown*)c->load,&pdfAsyncId,(void**)&c->async);
}
HRESULT lx_pdf_status(PdfContext *c,AsyncStatus *state){return c->async->lpVtbl->get_Status(c->async,state);}
void lx_pdf_cancel(PdfContext *c){c->async->lpVtbl->Cancel(c->async);}
HRESULT lx_pdf_count(PdfContext *c,UINT *pages)
{
    PDF_DROP(c->async); c->async=NULL;
    PDF_TRY(c->load->lpVtbl->GetResults(c->load,&c->doc));
    return c->doc->lpVtbl->get_PageCount(c->doc,pages);
}
HRESULT lx_pdf_page(PdfContext *c,UINT index,double *w,double *h)
{
    PdfSize size;
    PDF_TRY(c->doc->lpVtbl->GetPage(c->doc,index,&c->page));
    PDF_TRY(c->page->lpVtbl->get_Size(c->page,&size));
    *w=size.Width; *h=size.Height;
    return S_OK;
}
HRESULT lx_pdf_options(PdfContext *c,UINT w,UINT h)
{
    static const GUID optionsId={0x3c98056f,0xb7cf,0x4c29,{0x9a,0x04,0x52,0xd9,0x02,0x67,0xf4,0x25}};
    PDF_TRY(c->activate(c->opt,&c->obj));
    PDF_TRY(c->obj->lpVtbl->QueryInterface(c->obj,&optionsId,(void**)&c->opts));
    PDF_TRY(c->opts->lpVtbl->put_DestinationWidth(c->opts,w));
    return c->opts->lpVtbl->put_DestinationHeight(c->opts,h);
}
HRESULT lx_pdf_render_page(PdfContext *c,IStream *dest)
{
    c->dest=dest;
    PDF_TRY(c->wrap(dest,0,&pdfStreamId,(void**)&c->out));
    PDF_TRY(c->page->lpVtbl->RenderWithOptionsToStreamAsync(c->page,c->out,c->opts,&c->render));
    return IUnknown_QueryInterface((IUnknown*)c->render,&pdfAsyncId,(void**)&c->async);
}
HRESULT lx_pdf_frame(PdfContext *c,UINT *w,UINT *h)
{
    static const GUID cls={0xcacaf262,0x9370,0x4615,{0xa1,0x3b,0x9f,0x55,0x39,0xda,0x4c,0x0a}};
    static const GUID iid={0xec5ec8a9,0xc395,0x4314,{0x9c,0x77,0x54,0xd7,0xa9,0x35,0xff,0x70}};
    LARGE_INTEGER zero={0};
    PDF_DROP(c->async); c->async=NULL;
    PDF_TRY(c->render->lpVtbl->GetResults(c->render));
    PDF_TRY(IStream_Seek(c->dest,zero,STREAM_SEEK_SET,NULL));
    PDF_TRY(CoCreateInstance(&cls,NULL,CLSCTX_INPROC_SERVER,&iid,(void**)&c->wic));
    PDF_TRY(IWICImagingFactory_CreateDecoderFromStream(c->wic,c->dest,NULL,WICDecodeMetadataCacheOnDemand,&c->decoder));
    PDF_TRY(IWICBitmapDecoder_GetFrame(c->decoder,0,&c->frame));
    return IWICBitmapFrameDecode_GetSize(c->frame,w,h);
}
HRESULT lx_pdf_copy(PdfContext *c,UINT stride,UINT size,BYTE *data)
{
    static const GUID bgra={0x6fddc324,0x4e03,0x4bfe,{0xb1,0x85,0x3d,0x77,0x76,0x8d,0xc9,0x0f}};
    PDF_TRY(IWICImagingFactory_CreateFormatConverter(c->wic,&c->convert));
    PDF_TRY(IWICFormatConverter_Initialize(c->convert,(IWICBitmapSource*)c->frame,&bgra,WICBitmapDitherTypeNone,
        NULL,0,WICBitmapPaletteTypeCustom));
    return IWICFormatConverter_CopyPixels(c->convert,NULL,stride,size,data);
}
void lx_pdf_close(PdfContext *c)
{
    PDF_DROP(c->convert);PDF_DROP(c->frame);PDF_DROP(c->decoder);PDF_DROP(c->wic);PDF_DROP(c->async);
    PDF_DROP(c->render);PDF_DROP(c->opts);PDF_DROP(c->obj);PDF_DROP(c->page);PDF_DROP(c->doc);
    PDF_DROP(c->load);PDF_DROP(c->out);PDF_DROP(c->in);PDF_DROP(c->dest);PDF_DROP(c->src);PDF_DROP(c->factory);
    if(c->uninit)c->uninit();
}
#undef PDF_TRY
#undef PDF_DROP

extern HRESULT lx_pdf_render(PdfContext *,const WCHAR *,size_t,UINT,UINT *,UINT *,BYTE **,UINT *);
static HRESULT pdfRender(const WCHAR *path,UINT pageIndex,UINT *width,UINT *height,BYTE **pixels,UINT *pageCount)
{
    PdfContext ctx={0};
    return lx_pdf_render(&ctx,path,wcslen(path)+1,pageIndex,width,height,pixels,pageCount);
}
