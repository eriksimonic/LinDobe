/* A layered popup drawn with UpdateLayeredWindow before it is shown, as Lightroom's filmstrip shadows are.
 * It must appear at its place in the owner (local patch 0303, winewayland). Red on blue, for a screenshot:
 *   phase 1: drawn hidden at 300,200, then shown     phase 2: hidden and shown again     phase 3: moved to 100,300
 *   phase 4: drawn again while shown, then hidden and shown (COSMIC kept the old picture, at 0,0 of the owner)
 * usage: layeredshow.exe PHASE SECONDS   (stays on screen in the state of that phase)
 * build: x86_64-w64-mingw32-gcc -O2 layeredshow.c -o layeredshow.exe -lgdi32 -mwindows */
#include <windows.h>
#include <stdlib.h>

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_ERASEBKGND)
    {
        RECT rect;
        HBRUSH brush = CreateSolidBrush( RGB(0,0,255) );
        GetClientRect( hwnd, &rect );
        FillRect( (HDC)wp, &rect, brush );
        DeleteObject( brush );
        return 1;
    }
    return DefWindowProcA( hwnd, msg, wp, lp );
}

static void run( HWND owner, DWORD ms )
{
    DWORD end = GetTickCount() + ms, next = 0;
    MSG msg;
    while ((int)(end - GetTickCount()) > 0)
    {
        while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg );
        if ((int)(GetTickCount() - next) >= 0) { InvalidateRect( owner, NULL, TRUE ); next = GetTickCount() + 200; }
        Sleep( 10 );
    }
}

int main( int argc, char **argv )
{
    int phase = argc > 1 ? atoi( argv[1] ) : 1, secs = argc > 2 ? atoi( argv[2] ) : 5, i;
    WNDCLASSA wc = { .lpfnWndProc = proc, .lpszClassName = "layeredshow", .hInstance = GetModuleHandleA( NULL ) };
    BITMAPINFO bmi = { { sizeof(bmi.bmiHeader), 50, -118, 1, 32 } };
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    SIZE size = { 50, 118 };
    POINT src = { 0, 0 }, pos;
    HWND owner, popup;
    HDC hdc = CreateCompatibleDC( 0 );
    DWORD *bits;
    RECT rect;

    SelectObject( hdc, CreateDIBSection( 0, &bmi, DIB_RGB_COLORS, (void **)&bits, NULL, 0 ));
    for (i = 0; i < 50 * 118; i++) bits[i] = 0xffff0000;

    RegisterClassA( &wc );
    owner = CreateWindowExA( 0, "layeredshow", "layeredshow", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE,
                             100, 100, 700, 600, 0, 0, wc.hInstance, NULL );
    run( owner, 1000 );
    GetWindowRect( owner, &rect );
    popup = CreateWindowExA( WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE, "layeredshow", "", WS_POPUP,
                             0, 0, 50, 118, owner, 0, wc.hInstance, NULL );
    pos.x = rect.left + 300; pos.y = rect.top + 200;
    UpdateLayeredWindow( popup, 0, &pos, &size, hdc, &src, 0, &blend, ULW_ALPHA );
    run( owner, 300 );
    ShowWindow( popup, SW_SHOWNOACTIVATE );
    run( owner, 700 );
    if (phase == 4)
    {
        UpdateLayeredWindow( popup, 0, &pos, &size, hdc, &src, 0, &blend, ULW_ALPHA );
        run( owner, 500 );
    }
    if (phase >= 2)
    {
        ShowWindow( popup, SW_HIDE );
        run( owner, 500 );
        ShowWindow( popup, SW_SHOWNOACTIVATE );
        run( owner, 700 );
    }
    if (phase == 3) SetWindowPos( popup, 0, rect.left + 100, rect.top + 300, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE );
    run( owner, secs * 1000 );
    return 0;
}
