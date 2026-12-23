/* wicmt THREADS ROUNDS files...: decode JPEGs through WIC on several threads and compare each result with a
 * single-threaded one. Use progressive JPEGs of 1000x1000 or more. Needs a folder "out" for the single-threaded results.
 * x86_64-w64-mingw32-gcc -municode -O2 -o wicmt.exe wicmt.c -lole32 -lwindowscodecs -luuid */
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include <stdio.h>
#include <stdlib.h>
static WCHAR files[64][MAX_PATH]; static int nf, rounds; static unsigned ref[64]; static LONG bad, fail, total, badf[64];
static unsigned decode(int i, const char *dump)
{
    IWICImagingFactory *f; IWICBitmapDecoder *d; IWICBitmapFrameDecode *fr; UINT w,h; unsigned c=0; BYTE *b; HRESULT hr;
    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&f))) return 0;
    hr=IWICImagingFactory_CreateDecoderFromFilename(f,files[i],NULL,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d);
    if (SUCCEEDED(hr)) {
        hr=IWICBitmapDecoder_GetFrame(d,0,&fr);
        if (SUCCEEDED(hr)) {
            IWICBitmapFrameDecode_GetSize(fr,&w,&h); b=malloc(w*h*3);
            hr=IWICBitmapFrameDecode_CopyPixels(fr,NULL,w*3,w*h*3,b);
            if (SUCCEEDED(hr)) { UINT k; c=2166136261u; for(k=0;k<w*h*3;k++) c=(c^b[k])*16777619u; }
            if (dump) { FILE *o=fopen(dump,"wb"); UINT k; fprintf(o,"P6\n%u %u\n255\n",w,h); for(k=0;k<w*h;k++){ BYTE t[3]={b[k*3+2],b[k*3+1],b[k*3]}; fwrite(t,1,3,o);} fclose(o); }
            free(b); IWICBitmapFrameDecode_Release(fr); }
        IWICBitmapDecoder_Release(d); }
    IWICImagingFactory_Release(f); return c;
}
static DWORD WINAPI th(void *a)
{
    int r,i; CoInitializeEx(NULL,COINIT_MULTITHREADED);
    for(r=0;r<rounds;r++) for(i=0;i<nf;i++){ int k=(i+(int)(INT_PTR)a*5)%nf; unsigned c=decode(k,NULL); InterlockedIncrement(&total); if(!c) InterlockedIncrement(&fail); else if(c!=ref[k]) { InterlockedIncrement(&bad); InterlockedIncrement(&badf[k]); } }
    return 0;
}
int wmain(int c, WCHAR **v)
{
    int n=_wtoi(v[1]),i; HANDLE h[64]; char o[64]; rounds=_wtoi(v[2]); CoInitializeEx(NULL,COINIT_MULTITHREADED);
    for(i=3;i<c;i++) lstrcpyW(files[nf++],v[i]);
    for(i=0;i<nf;i++){ sprintf(o,"out/%02d.ppm",i); ref[i]=decode(i,o); }
    for(i=0;i<n;i++) h[i]=CreateThread(NULL,0,th,(void*)(INT_PTR)i,0,NULL);
    WaitForMultipleObjects(n,h,TRUE,INFINITE);
    printf("threads %d: %ld decodes, %ld failed, %ld wrong\n",n,total,fail,bad); return 0;
}
