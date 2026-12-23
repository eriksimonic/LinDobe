/* Several threads of one multithreaded Direct2D factory, each with its own device context on one device: draw, clear,
 * upload and copy at once, as Lightroom's thumbnail threads do. A crash or a wrong pixel fails.
 * x86_64-w64-mingw32-g++ -O2 -o d2dthreads.exe d2dthreads.cpp -static -ld2d1 -ld3d11 -ldxguid -luuid */
#define INITGUID
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d2d1_1.h>
#include <stdio.h>
#include <stdlib.h>
#define N 6
#define S 256
static ID2D1Device *dev; static LONG bad, loops; static DWORD end;
static DWORD WINAPI work(void *arg)
{
    unsigned int id = (UINT_PTR)arg, *px = (unsigned int *)malloc(S * S * 4), i, k;
    ID2D1DeviceContext *dc; ID2D1Bitmap1 *target, *read; ID2D1Bitmap *src; ID2D1SolidColorBrush *br;
    D2D1_BITMAP_PROPERTIES1 p = {{DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}, 96, 96, D2D1_BITMAP_OPTIONS_TARGET};
    D2D1_BITMAP_PROPERTIES q = {{DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED}, 96, 96};
    D2D1_SIZE_U sz = {S, S}; D2D1_MAPPED_RECT m; HRESULT hr;
    if (FAILED(dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc))) { bad++; return 1; }
    dc->CreateBitmap(sz, NULL, 0, &p, &target);
    p.bitmapOptions = (D2D1_BITMAP_OPTIONS)(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW);
    dc->CreateBitmap(sz, NULL, 0, &p, &read);
    if (!target || !read) { printf("no bitmaps\n"); bad++; return 1; }
    dc->SetTarget(target);
    for (k = 0; GetTickCount() < end; k++)
    {
        unsigned int c = 0xff000000 | (id * 40 + 20) << 16 | (k * 7 & 0xff) << 8 | (k & 0xff);
        D2D1_COLOR_F clear = {id / 8.0f, 0, 0, 1}, red = {1, 0, 0, 1};
        D2D1_RECT_F r = {0, 0, S / 2, S}, e = {S / 2 + 20, 20, S - 20, S - 20}; D2D1_RECT_U ru = {0, 0, S, S};
        for (i = 0; i < S * S; i++) px[i] = c;
        dc->CreateBitmap(sz, NULL, 0, &q, &src);
        src->CopyFromMemory(&ru, px, S * 4);
        dc->CreateSolidColorBrush(&red, NULL, &br);
        dc->BeginDraw();
        dc->Clear(&clear);
        for (i = 0; i < 8; i++) dc->DrawBitmap(src, &r, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL);
        dc->FillRectangle(&e, br);
        hr = dc->EndDraw(NULL, NULL);
        if (FAILED(hr)) { printf("EndDraw %#lx\n", hr); InterlockedIncrement(&bad); }
        read->CopyFromBitmap(NULL, target, NULL);
        if (SUCCEEDED(read->Map(D2D1_MAP_OPTIONS_READ, &m)))
        {
            unsigned int a = *(unsigned int *)(m.bits + 100 * m.pitch + 40 * 4), b = *(unsigned int *)(m.bits + 100 * m.pitch + 190 * 4);
            if (a != c || b != 0xffff0000) { if (InterlockedIncrement(&bad) < 6) printf("thread %u loop %u: %08x want %08x, %08x want ffff0000\n", id, k, a, c, b); }
            read->Unmap();
        }
        else InterlockedIncrement(&bad);
        src->Release(); br->Release(); InterlockedIncrement(&loops);
    }
    return 0;
}
int main(int argc, char **argv)
{
    ID3D11Device *d3d; IDXGIDevice *dxgi; ID2D1Factory1 *f; HANDLE t[N]; UINT_PTR i; HRESULT hr;
    setvbuf(stdout, NULL, _IONBF, 0);
    hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &d3d, NULL, NULL);
    if (FAILED(hr)) { printf("no device %#lx\n", hr); return 2; }
    d3d->QueryInterface(IID_IDXGIDevice, (void **)&dxgi);
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, IID_ID2D1Factory1, NULL, (void **)&f)) || FAILED(f->CreateDevice(dxgi, &dev))) { printf("no d2d\n"); return 2; }
    end = GetTickCount() + (argc > 1 ? atoi(argv[1]) : 10) * 1000;
    for (i = 0; i < N; i++) t[i] = CreateThread(NULL, 0, work, (void *)i, 0, NULL);
    if (WaitForMultipleObjects(N, t, TRUE, end - GetTickCount() + 20000) == WAIT_TIMEOUT) { printf("HANG\n"); ExitProcess(3); }
    printf("%ld loops, %ld failures\n", loops, bad); return bad != 0;
}
