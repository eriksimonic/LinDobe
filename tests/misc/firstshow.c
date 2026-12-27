/* firstshow: what is a window told while it's shown for the first time, when it changes to full screen without a title bar and
 * back, and while the user goes to another virtual desktop and back? On Windows it is never minimised in between.
 * firstshow.exe [max] [moved] [caption] [style] [min] [hide] [stay SECONDS]
 *   moved    waits 2 s after saying MOVE: move the window from outside then, as a user does
 *   caption  takes the title bar away and puts it back
 *   style    full screen without a title bar and back
 *   min      minimises and restores itself, then says OUTSIDE and waits 4 s: minimise and restore it from outside then
 *   hide     hides itself and comes back, first after a second, then at once
 *   stay     waits after saying STAY: change the virtual desktop then
 * x86_64-w64-mingw32-gcc -O2 -Wall -o firstshow.exe firstshow.c -luser32 -lgdi32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static DWORD start;
static int logging, minimised;

static LRESULT CALLBACK proc( HWND w, UINT m, WPARAM wp, LPARAM lp )
{
    if (logging) switch (m)
    {
    case WM_SIZE:
        printf( "  %4lu WM_SIZE %s %dx%d\n", GetTickCount() - start, wp == SIZE_MINIMIZED ? "MINIMIZED" : wp == SIZE_MAXIMIZED ? "MAXIMIZED" : "RESTORED", LOWORD(lp), HIWORD(lp) );
        if (wp == SIZE_MINIMIZED) minimised++;
        break;
    case WM_ACTIVATE: printf( "  %4lu WM_ACTIVATE %d%s\n", GetTickCount() - start, LOWORD(wp), HIWORD(wp) ? " (minimised)" : "" ); break;
    case WM_SETFOCUS: printf( "  %4lu WM_SETFOCUS\n", GetTickCount() - start ); break;
    case WM_KILLFOCUS: printf( "  %4lu WM_KILLFOCUS\n", GetTickCount() - start ); break;
    case WM_SHOWWINDOW: printf( "  %4lu WM_SHOWWINDOW %d %d\n", GetTickCount() - start, (int)wp, (int)lp ); break;
    case WM_MOVE: printf( "  %4lu WM_MOVE %d,%d\n", GetTickCount() - start, (short)LOWORD(lp), (short)HIWORD(lp) ); break;
    case WM_SYSCOMMAND: printf( "  %4lu WM_SYSCOMMAND %x\n", GetTickCount() - start, (int)wp ); break;
    }
    if (m == WM_PAINT) { PAINTSTRUCT ps; BeginPaint( w, &ps ); EndPaint( w, &ps ); return 0; }
    return DefWindowProcA( w, m, wp, lp );
}

static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms; MSG msg;
    for (; GetTickCount() < end; Sleep( 5 ))
        while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) { TranslateMessage( &msg ); DispatchMessageA( &msg ); }
}

int main( int argc, char **argv )
{
    WNDCLASSA wc = { 0 }; HWND w; RECT r;
    int i, max = 0, style = 0, stay = 0, moved = 0, caption = 0, min = 0, hide = 0, bad = 0;
    RECT before;

    for (i = 1; i < argc; i++)
    {
        if (!strcmp( argv[i], "max" )) max = 1;
        else if (!strcmp( argv[i], "style" )) style = 1;
        else if (!strcmp( argv[i], "moved" )) moved = 1;
        else if (!strcmp( argv[i], "caption" )) caption = 1;
        else if (!strcmp( argv[i], "min" )) min = 1;
        else if (!strcmp( argv[i], "hide" )) hide = 1;
        else if (!strcmp( argv[i], "stay" ) && i + 1 < argc) stay = atoi( argv[++i] );
    }
    setvbuf( stdout, NULL, _IONBF, 0 );

    wc.lpfnWndProc = proc; wc.lpszClassName = "firstshow"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursorA( 0, (LPCSTR)IDC_ARROW );
    RegisterClassA( &wc );
    w = CreateWindowExA( 0, "firstshow", "firstshow", WS_OVERLAPPEDWINDOW, 200, 150, 900, 600, 0, 0, 0, 0 );
    start = GetTickCount(); logging = 1;
    ShowWindow( w, max ? SW_SHOWMAXIMIZED : SW_SHOW ); UpdateWindow( w );
    pump( 1500 );
    if (moved) { printf( "MOVE\n" ); pump( 2000 ); }
    GetWindowRect( w, &before );
    if (caption)
    {
        printf( "no title bar\n" );
        SetWindowLongA( w, GWL_STYLE, WS_POPUP | WS_VISIBLE | (GetWindowLongA( w, GWL_STYLE ) & WS_MAXIMIZE) );
        SetWindowPos( w, 0, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED );
        pump( 1500 );
        printf( "and back\n" );
        SetWindowLongA( w, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE | (GetWindowLongA( w, GWL_STYLE ) & WS_MAXIMIZE) );
        SetWindowPos( w, 0, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED );
        pump( 1500 );
    }
    if (style)
    {
        GetWindowRect( w, &r );
        printf( "full screen without a title bar\n" );
        SetWindowLongA( w, GWL_STYLE, WS_POPUP | WS_VISIBLE | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU );
        SetWindowPos( w, 0, 0, 0, GetSystemMetrics( SM_CXSCREEN ), GetSystemMetrics( SM_CYSCREEN ), SWP_NOZORDER | SWP_FRAMECHANGED );
        pump( 1500 );
        printf( "and back\n" );
        SetWindowLongA( w, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE );
        SetWindowPos( w, 0, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_FRAMECHANGED );
        pump( 1500 );
    }
    if (min)
    {
        int expect = minimised;
        printf( "minimised by the program\n" );
        ShowWindow( w, SW_MINIMIZE ); pump( 1200 ); expect++;
        if (minimised != expect || !IsIconic( w )) { printf( "WRONG: it's not minimised\n" ); bad++; }
        printf( "restored by the program\n" );
        ShowWindow( w, SW_RESTORE ); SetForegroundWindow( w ); pump( 1200 );
        if (minimised != expect || IsIconic( w )) { printf( "WRONG: it's not restored\n" ); bad++; }
        printf( "OUTSIDE\n" );
        for (i = 0; i < 40 && !IsIconic( w ); i++) pump( 100 );
        if (!IsIconic( w )) { printf( "WRONG: minimising from outside didn't arrive\n" ); bad++; }
        for (i = 0; i < 40 && IsIconic( w ); i++) pump( 100 );
        if (IsIconic( w )) { printf( "WRONG: restoring from outside didn't arrive\n" ); bad++; }
        pump( 1000 );
        minimised = 0;
    }
    if (hide)
    {
        printf( "hidden and shown again\n" );
        ShowWindow( w, SW_HIDE ); pump( 1000 ); ShowWindow( w, SW_SHOW ); pump( 1000 );
        GetWindowRect( w, &r ); printf( "  now at %ld,%ld %ldx%ld\n", r.left, r.top, r.right - r.left, r.bottom - r.top );
        printf( "the same at once\n" );
        ShowWindow( w, SW_HIDE ); ShowWindow( w, SW_SHOW ); pump( 1000 );
    }
    if (stay) { printf( "STAY\n" ); pump( stay * 1000 ); }
    logging = 0;
    GetWindowRect( w, &r );
    if (!max && !EqualRect( &r, &before )) { printf( "WRONG: it was at %ld,%ld %ldx%ld\n", before.left, before.top, before.right - before.left, before.bottom - before.top ); bad++; }
    printf( "at the end: %ld,%ld %ldx%ld%s%s%s\n", r.left, r.top, r.right - r.left, r.bottom - r.top, IsIconic( w ) ? " minimised" : "", IsZoomed( w ) ? " maximised" : "",
            GetForegroundWindow() == w ? " foreground" : "" );
    printf( "%s\n", minimised ? "WRONG: it was minimised in between" : bad ? "not ok" : "ok" );
    DestroyWindow( w );
    return minimised || bad;
}
