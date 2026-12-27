/* A panel changes its size in both directions at once: is its picture still drawn to its edges?
 *
 * Usage: swapsize.exe [changes [milliseconds [busy]]]
 *
 * A child window with a Direct3D 11 swap chain (flip model, not scaled) changes between wide and low and
 * narrow and high. After each change the program makes the buffers fit and presents one picture: one colour with
 * a white right and lower edge. It prints the size and the colour; tests/misc/swapsize.py reads the screen.
 * A swap chain that kept the old width shows the picture squeezed, with a black strip beside it. With "busy"
 * another thread paints a large window all the time, so that the display server has much to do.
 *
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -o swapsize.exe swapsize.c -ld3d11 -ldxgi -lgdi32 -luser32 -ldxguid
 */
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <stdio.h>
#include <stdlib.h>

static ID3D11Device *device;
static ID3D11DeviceContext *context;
static IDXGISwapChain1 *chain;
static HWND top, child;

static LRESULT WINAPI proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_ERASEBKGND && hwnd == child) return 1;
    if (msg == WM_DESTROY && hwnd == top) PostQuitMessage( 0 );
    return DefWindowProcA( hwnd, msg, wp, lp );
}

static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms;
    MSG msg;

    do
    {
        while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg );
        MsgWaitForMultipleObjects( 0, NULL, FALSE, 5, QS_ALLINPUT );
    } while ((int)(end - GetTickCount()) > 0);
}

/* paints a large window of its own without a pause */
static DWORD WINAPI painter( void *arg )
{
    HWND hwnd = CreateWindowExA( WS_EX_NOACTIVATE, "swapsize", "painter", WS_POPUP | WS_VISIBLE, 1100, 60, 1600, 1500, 0, 0, 0, 0 );
    HBRUSH brushes[2] = { CreateSolidBrush( RGB( 40, 40, 40 ) ), CreateSolidBrush( RGB( 60, 60, 60 ) ) };
    RECT rect = { 0, 0, 1600, 1500 };
    MSG msg;
    int i;

    for (i = 0;; i++)
    {
        HDC hdc = GetDC( hwnd );

        FillRect( hdc, &rect, brushes[i & 1] );
        ReleaseDC( hwnd, hdc );
        GdiFlush();
        while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg );
    }
    return 0;
}

/* one colour, last column and last row white */
static void draw( int cx, int cy, DWORD color )
{
    ID3D11Texture2D *buffer;
    DWORD *bits = malloc( cx * cy * 4 );
    int x, y;

    for (y = 0; y < cy; y++) for (x = 0; x < cx; x++)
        bits[y * cx + x] = (x >= cx - 8 || y >= cy - 8) ? 0xffffffff : color;
    IDXGISwapChain1_GetBuffer( chain, 0, &IID_ID3D11Texture2D, (void **)&buffer );
    ID3D11DeviceContext_UpdateSubresource( context, (ID3D11Resource *)buffer, 0, NULL, bits, cx * 4, 0 );
    ID3D11Texture2D_Release( buffer );
    free( bits );
    IDXGISwapChain1_Present( chain, 1, 0 );
}

int main( int argc, char **argv )
{
    static const SIZE sizes[] = {{ 900, 160 }, { 420, 460 }, { 800, 300 }, { 300, 520 }};
    static const DWORD colors[] = { 0xff2060c0, 0xffc06020, 0xff20a040, 0xffa020a0 };
    int changes = argc > 1 ? atoi( argv[1] ) : 40, wait = argc > 2 ? atoi( argv[2] ) : 400, i;
    WNDCLASSA wc = { .lpfnWndProc = proc, .lpszClassName = "swapsize", .hbrBackground = GetStockObject( GRAY_BRUSH ) };
    DXGI_SWAP_CHAIN_DESC1 desc = { 0 };
    IDXGIFactory2 *factory;
    IDXGIAdapter *adapter;
    IDXGIDevice *dxgi;
    HRESULT hr;

    setvbuf( stdout, NULL, _IONBF, 0 );
    SetProcessDPIAware();
    RegisterClassA( &wc );
    top = CreateWindowExA( WS_EX_TOPMOST, "swapsize", "swapsize", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN,
                           60, 60, 960, 620, 0, 0, 0, 0 );
    child = CreateWindowExA( 0, "swapsize", NULL, WS_CHILD | WS_VISIBLE, 8, 8, sizes[0].cx, sizes[0].cy, top, 0, 0, 0 );
    if (argc > 3) CloseHandle( CreateThread( NULL, 0, painter, NULL, 0, NULL ) );
    pump( 500 );

    hr = D3D11CreateDevice( NULL, D3D_DRIVER_TYPE_HARDWARE, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0,
                            D3D11_SDK_VERSION, &device, NULL, &context );
    if (hr) return printf( "no Direct3D 11 device: %#lx\n", hr ), 2;
    ID3D11Device_QueryInterface( device, &IID_IDXGIDevice, (void **)&dxgi );
    IDXGIDevice_GetAdapter( dxgi, &adapter );
    IDXGIAdapter_GetParent( adapter, &IID_IDXGIFactory2, (void **)&factory );
    desc.Width = sizes[0].cx;
    desc.Height = sizes[0].cy;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_NONE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    hr = IDXGIFactory2_CreateSwapChainForHwnd( factory, (IUnknown *)device, child, &desc, NULL, NULL, &chain );
    if (hr) return printf( "no swap chain: %#lx\n", hr ), 2;
    draw( sizes[0].cx, sizes[0].cy, colors[0] );
    pump( wait );

    for (i = 1; i <= changes; i++)
    {
        const SIZE *size = &sizes[i % ARRAYSIZE(sizes)];

        SetWindowPos( child, 0, 0, 0, size->cx, size->cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE );
        hr = IDXGISwapChain1_ResizeBuffers( chain, 0, size->cx, size->cy, DXGI_FORMAT_UNKNOWN, 0 );
        if (hr) return printf( "ResizeBuffers failed: %#lx\n", hr ), 2;
        draw( size->cx, size->cy, colors[i % 4] );
        printf( "change %d %ld %ld %06lx\n", i, size->cx, size->cy, colors[i % 4] & 0xffffff );
        pump( wait );
    }
    DestroyWindow( top );
    return 0;
}
