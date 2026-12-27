/* Does every single frame of a child window show up, also the last one before a pause?
 *
 * Usage: lateframes.exe [same|busy] [frames [ms [vsync [burst]]]]
 *        lateframes.exe load SECONDS                 keeps the graphics card busy, as a second program beside the test
 *
 * This process makes the window and runs its message loop. A second process presents one coloured frame every ms with
 * Direct3D 11 (after "burst" quick ones in other colours) and never looks at window messages, as Chromium's graphics
 * process does. "same" draws in this process, from a thread without a message loop. "busy" does that too, while the
 * window's own thread looks at no messages. Each frame's colour is printed when it was presented;
 * tests/misc/lateframes.py reads the screen. LATEFRAMES=NAME gives the window another title, for several tests at once.
 *
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -o lateframes.exe lateframes.c -ld3d11 -ldxgi -lgdi32 -luser32 -ldxguid
 */
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <stdio.h>
#include <stdlib.h>

static const DWORD colors[6] = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffff00, 0xff00ffff, 0xffff00ff};
static DWORD pixels[300 * 200];
static int frames = 12, ms = 400, vsync = 1, burst = 0;

static HRESULT show( IDXGISwapChain *swapchain, ID3D11DeviceContext *context, DWORD color )
{
    ID3D11Texture2D *buffer;
    HRESULT hr;
    for (int k = 0; k < 300 * 200; k++) pixels[k] = color;
    IDXGISwapChain_GetBuffer( swapchain, 0, &IID_ID3D11Texture2D, (void **)&buffer );
    ID3D11DeviceContext_UpdateSubresource( context, (ID3D11Resource *)buffer, 0, NULL, pixels, 300 * 4, 0 );
    hr = IDXGISwapChain_Present( swapchain, vsync, 0 );
    ID3D11Texture2D_Release( buffer );
    return hr;
}

/* keeps the graphics card busy, without a window */
static int load( int seconds )
{
    D3D11_TEXTURE2D_DESC desc = {8192, 8192, 1, 1, DXGI_FORMAT_R16G16B16A16_FLOAT, {1, 0}, D3D11_USAGE_DEFAULT,
                                 D3D11_BIND_SHADER_RESOURCE};
    D3D11_QUERY_DESC query_desc = {D3D11_QUERY_EVENT};
    ID3D11Texture2D *a, *b;
    ID3D11Query *query[3];
    ID3D11Device *device;
    ID3D11DeviceContext *context;
    DWORD start = GetTickCount(), rounds = 0;
    BOOL done;
    if (FAILED(D3D11CreateDevice( NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &device, NULL, &context )) ||
        FAILED(ID3D11Device_CreateTexture2D( device, &desc, NULL, &a )) ||
        FAILED(ID3D11Device_CreateTexture2D( device, &desc, NULL, &b )))
        return 1;
    for (int i = 0; i < 3; i++) ID3D11Device_CreateQuery( device, &query_desc, &query[i] );
    while (GetTickCount() - start < seconds * 1000)
    {
        for (int i = 0; i < 20; i++)
            ID3D11DeviceContext_CopyResource( context, (ID3D11Resource *)(i & 1 ? a : b), (ID3D11Resource *)(i & 1 ? b : a) );
        ID3D11DeviceContext_End( context, (ID3D11Asynchronous *)query[rounds % 3] );
        ID3D11DeviceContext_Flush( context );
        if (++rounds < 3) continue;
        while (ID3D11DeviceContext_GetData( context, (ID3D11Asynchronous *)query[rounds % 3], &done, sizeof(done), 0 ) == S_FALSE)
            Sleep( 1 );
    }
    printf( "%lu rounds of 20 copies, %lu ms each\n", rounds, (GetTickCount() - start) / max( rounds, 1 ) );
    return 0;
}

static DWORD WINAPI draw( void *arg )
{
    HWND hwnd = arg;
    DXGI_SWAP_CHAIN_DESC desc = {{300, 200, {0, 0}, DXGI_FORMAT_B8G8R8A8_UNORM}, {1, 0}, DXGI_USAGE_RENDER_TARGET_OUTPUT, 2,
                                 hwnd, TRUE, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL};
    IDXGISwapChain *swapchain;
    ID3D11Device *device;
    ID3D11DeviceContext *context;
    HRESULT hr = D3D11CreateDeviceAndSwapChain( NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0,
                                                D3D11_SDK_VERSION, &desc, &swapchain, &device, NULL, &context );
    if (FAILED(hr)) { printf( "no swapchain %08lx\n", hr ); fflush( stdout ); return 1; }
    for (int i = 0; i < frames; i++)
    {
        for (int b = 0; b < burst; b++)
        {
            show( swapchain, context, 0xff000000 | (b * 0x203040 & 0xffffff) );
            Sleep( 12 );
        }
        hr = show( swapchain, context, colors[i % 6] );
        printf( "frame %d %06lx %08lx\n", i, colors[i % 6] & 0xffffff, hr );
        fflush( stdout );
        Sleep( ms );
    }
    return 0;
}

static void look_at_messages(void)
{
    MSG msg;

    while (PeekMessageA( &msg, NULL, 0, 0, PM_REMOVE )) DispatchMessageA( &msg );
}

int main( int argc, char **argv )
{
    BOOL busy = argc > 1 && !strcmp( argv[1], "busy" ), same = busy || (argc > 1 && !strcmp( argv[1], "same" ));
    BOOL child = argc > 2 && !strcmp( argv[1], "child" );
    const char *title = getenv( "LATEFRAMES" ) ? getenv( "LATEFRAMES" ) : "lateframes";
    WNDCLASSA cls = {.lpfnWndProc = DefWindowProcA, .hbrBackground = GetStockObject( WHITE_BRUSH ), .lpszClassName = "lateframes"};
    int a = 1 + same + 2 * child;
    HWND top, win;
    HANDLE wait;

    if (argc > 2 && !strcmp( argv[1], "load" )) return load( atoi( argv[2] ) );
    if (argc > a) frames = atoi( argv[a] );
    if (argc > a + 1) ms = atoi( argv[a + 1] );
    if (argc > a + 2) vsync = atoi( argv[a + 2] );
    if (argc > a + 3) burst = atoi( argv[a + 3] );
    if (child) return draw( (HWND)(ULONG_PTR)strtoul( argv[2], NULL, 0 ) );

    RegisterClassA( &cls );
    top = CreateWindowA( "lateframes", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 60, 60, 500, 400,
                         NULL, NULL, NULL, NULL );
    win = CreateWindowA( "lateframes", "", WS_CHILD | WS_VISIBLE, 40, 40, 300, 200, top, NULL, NULL, NULL );
    UpdateWindow( top );
    if (same) wait = CreateThread( NULL, 0, draw, win, 0, NULL );
    else
    {
        STARTUPINFOA si = {sizeof(si)};
        PROCESS_INFORMATION pi;
        char cmd[MAX_PATH + 60], exe[MAX_PATH];

        GetModuleFileNameA( NULL, exe, sizeof(exe) );
        sprintf( cmd, "\"%s\" child 0x%lx %d %d %d %d", exe, (DWORD)(ULONG_PTR)win, frames, ms, vsync, burst );
        if (!CreateProcessA( NULL, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi )) return 1;
        wait = pi.hProcess;
    }
    if (busy)  /* the window's thread computes something and looks at no message until the frames are over */
    {
        for (DWORD start = GetTickCount(); GetTickCount() - start < 300; Sleep( 1 )) look_at_messages();
        WaitForSingleObject( wait, INFINITE );
    }
    while (MsgWaitForMultipleObjects( 1, &wait, FALSE, INFINITE, QS_ALLINPUT ) == WAIT_OBJECT_0 + 1) look_at_messages();
    return 0;
}
