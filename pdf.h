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

#define PDF_TRY(op) do { hr=(op); if(FAILED(hr)) goto cleanup; } while(0)
#define PDF_DROP(obj) do { if(obj) (obj)->lpVtbl->Release(obj); } while(0)

static HRESULT pdfWait(IUnknown *operation)
{
    static const GUID asyncId={0x36,0,0,{0xc0,0,0,0,0,0,0,0x46}};
    IAsyncInfo *info=NULL;
    HRESULT hr=IUnknown_QueryInterface(operation,&asyncId,(void**)&info);
    if(FAILED(hr))return hr;
    ULONGLONG start=GetTickCount64();
    for(;;){
        AsyncStatus state;
        hr=info->lpVtbl->get_Status(info,&state);
        if(FAILED(hr)||state!=0)break;
        if(GetTickCount64()-start>20000){
            info->lpVtbl->Cancel(info);
            hr=HRESULT_FROM_WIN32(ERROR_TIMEOUT);break;
        }
        Sleep(5);
    }
    PDF_DROP(info);
    return hr;
}

// The Windows renderer writes an encoded PNG to the in-memory stream.
static HRESULT pdfPixels(IStream *s,UINT *width,UINT *height,BYTE **pixels)
{
    static const GUID cls={0xcacaf262,0x9370,0x4615,{0xa1,0x3b,0x9f,0x55,0x39,0xda,0x4c,0x0a}};
    static const GUID iid={0xec5ec8a9,0xc395,0x4314,{0x9c,0x77,0x54,0xd7,0xa9,0x35,0xff,0x70}};
    static const GUID bgra={0x6fddc324,0x4e03,0x4bfe,{0xb1,0x85,0x3d,0x77,0x76,0x8d,0xc9,0x0f}};
    HRESULT hr;
    IWICImagingFactory *f=NULL; IWICBitmapDecoder *dec=NULL;
    IWICBitmapFrameDecode *frame=NULL; IWICFormatConverter *convert=NULL;
    BYTE *data=NULL; UINT w,h;
    LARGE_INTEGER zero={0};
    PDF_TRY(IStream_Seek(s,zero,STREAM_SEEK_SET,NULL));
    PDF_TRY(CoCreateInstance(&cls,NULL,CLSCTX_INPROC_SERVER,&iid,(void**)&f));
    PDF_TRY(IWICImagingFactory_CreateDecoderFromStream(f,s,NULL,WICDecodeMetadataCacheOnDemand,&dec));
    PDF_TRY(IWICBitmapDecoder_GetFrame(dec,0,&frame));
    PDF_TRY(IWICBitmapFrameDecode_GetSize(frame,&w,&h));
    if(!w||!h||w>2400||h>2400){hr=E_INVALIDARG;goto cleanup;}
    PDF_TRY(IWICImagingFactory_CreateFormatConverter(f,&convert));
    PDF_TRY(IWICFormatConverter_Initialize(convert,(IWICBitmapSource*)frame,&bgra,WICBitmapDitherTypeNone,
        NULL,0,WICBitmapPaletteTypeCustom));
    data=malloc(w*h*4);
    if(!data){hr=E_OUTOFMEMORY;goto cleanup;}
    PDF_TRY(IWICFormatConverter_CopyPixels(convert,NULL,4*w,4*w*h,data));
    *pixels=data;data=NULL;*width=w;*height=h;
cleanup:
    free(data);PDF_DROP(convert);PDF_DROP(frame);PDF_DROP(dec);PDF_DROP(f);
    return hr;
}

// Page indexes are zero-based. Width and height specify the maximum bounding
// box on entry and the actual rendered size on success. Caller frees pixels.
static HRESULT pdfRender(const WCHAR *path,UINT pageIndex,UINT *width,UINT *height,BYTE **pixels,UINT *pageCount)
{
    static const GUID factoryId={0x433a0b5f,0xc007,0x4788,{0x90,0xf2,0x08,0x14,0x3d,0x92,0x25,0x99}};
    static const GUID optionsId={0x3c98056f,0xb7cf,0x4c29,{0x9a,0x04,0x52,0xd9,0x02,0x67,0xf4,0x25}};
    static const GUID streamId={0x905a0fe1,0xbc53,0x11df,{0x8c,0x49,0x00,0x1e,0x4f,0xc6,0x86,0xda}};
    static const WCHAR docName[]=L"Windows.Data.Pdf.PdfDocument";
    static const WCHAR optName[]=L"Windows.Data.Pdf.PdfPageRenderOptions";
    *pixels=NULL;*pageCount=0;
    if(!*width||!*height)return E_INVALIDARG;
    DWORD attr=GetFileAttributesW(path);
    if(attr==INVALID_FILE_ATTRIBUTES)return HRESULT_FROM_WIN32(GetLastError());
    if(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))
        return E_ACCESSDENIED;
    HMODULE base=LoadLibraryExW(L"combase.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    HMODULE sh=LoadLibraryExW(L"shcore.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    HRESULT hr=E_NOTIMPL;int initialized=0;
    typedef HRESULT(WINAPI *WrapStream)(IStream*,DWORD,REFIID,void**);
    typedef HRESULT(WINAPI *Init)(RO_INIT_TYPE);
    typedef void(WINAPI *Uninit)(void);
    typedef HRESULT(WINAPI *StringRef)(PCWSTR,UINT32,HSTRING_HEADER*,HSTRING*);
    typedef HRESULT(WINAPI *Factory)(HSTRING,REFIID,void**);
    typedef HRESULT(WINAPI *Activate)(HSTRING,IInspectable**);
    WrapStream wrap=sh?(WrapStream)GetProcAddress(sh,"CreateRandomAccessStreamOverStream"):NULL;
    Init init=base?(Init)GetProcAddress(base,"RoInitialize"):NULL;
    Uninit uninit=base?(Uninit)GetProcAddress(base,"RoUninitialize"):NULL;
    StringRef stringRef=base?(StringRef)GetProcAddress(base,"WindowsCreateStringReference"):NULL;
    Factory factory=base?(Factory)GetProcAddress(base,"RoGetActivationFactory"):NULL;
    Activate activate=base?(Activate)GetProcAddress(base,"RoActivateInstance"):NULL;
    HSTRING_HEADER docHeader,optHeader; HSTRING docStr,optStr;
    PdfFactory *f=NULL;PdfDocument *doc=NULL;PdfPage *page=NULL;
    PdfLoad *load=NULL;PdfAction *render=NULL;PdfOptions *opts=NULL;
    IInspectable *obj=NULL;
    PdfStream *in=NULL,*out=NULL;IStream *src=NULL,*dest=NULL;
    PdfSize size;
    if(!wrap||!init||!uninit||!stringRef||!factory||!activate)goto cleanup;
    PDF_TRY(init(RO_INIT_MULTITHREADED));initialized=1;
    PDF_TRY(stringRef(docName,ARRAYSIZE(docName)-1,&docHeader,&docStr));
    PDF_TRY(stringRef(optName,ARRAYSIZE(optName)-1,&optHeader,&optStr));
    PDF_TRY(factory(docStr,&factoryId,(void**)&f));
    PDF_TRY(SHCreateStreamOnFileEx(path,STGM_READ|STGM_SHARE_DENY_NONE,FILE_ATTRIBUTE_NORMAL,FALSE,NULL,&src));
    PDF_TRY(wrap(src,0,&streamId,(void**)&in));
    PDF_TRY(f->lpVtbl->LoadFromStreamAsync(f,in,&load));
    PDF_TRY(pdfWait((IUnknown*)load));
    PDF_TRY(load->lpVtbl->GetResults(load,&doc));
    PDF_TRY(doc->lpVtbl->get_PageCount(doc,pageCount));
    if(pageIndex>=*pageCount){hr=E_BOUNDS;goto cleanup;}
    PDF_TRY(doc->lpVtbl->GetPage(doc,pageIndex,&page));
    PDF_TRY(page->lpVtbl->get_Size(page,&size));
    if(!(size.Width>0&&size.Height>0&&size.Width<1e8&&size.Height<1e8)){hr=E_INVALIDARG;goto cleanup;}
    double fit=min((double)min(*width,2400)/size.Width,(double)min(*height,2400)/size.Height);
    UINT w=max(1,(UINT)(size.Width*fit+0.5)),h=max(1,(UINT)(size.Height*fit+0.5));
    PDF_TRY(activate(optStr,&obj));
    PDF_TRY(obj->lpVtbl->QueryInterface(obj,&optionsId,(void**)&opts));
    PDF_TRY(opts->lpVtbl->put_DestinationWidth(opts,w));
    PDF_TRY(opts->lpVtbl->put_DestinationHeight(opts,h));
    PDF_TRY(CreateStreamOnHGlobal(NULL,TRUE,&dest));
    PDF_TRY(wrap(dest,0,&streamId,(void**)&out));
    PDF_TRY(page->lpVtbl->RenderWithOptionsToStreamAsync(page,out,opts,&render));
    PDF_TRY(pdfWait((IUnknown*)render));
    PDF_TRY(render->lpVtbl->GetResults(render));
    PDF_TRY(pdfPixels(dest,width,height,pixels));
cleanup:
    PDF_DROP(render);PDF_DROP(opts);PDF_DROP(obj);PDF_DROP(page);PDF_DROP(doc);
    PDF_DROP(load);PDF_DROP(out);PDF_DROP(in);PDF_DROP(dest);PDF_DROP(src);PDF_DROP(f);
    if(initialized)uninit();
    if(sh)FreeLibrary(sh);
    if(base)FreeLibrary(base);
    return hr;
}
#undef PDF_TRY
#undef PDF_DROP
