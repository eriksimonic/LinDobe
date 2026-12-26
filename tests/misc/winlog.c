/* winlog.c : a window that prints what happens to it: state, position and size, activation. For tests in which the desktop does something.
 * winlog.exe [X Y CX CY [normal|max|min [seconds]]]
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -o winlog.exe winlog.c -luser32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static DWORD t0;

static void line( const char *what )
{
    printf( "%6lu %s\n", GetTickCount() - t0, what ); fflush( stdout );
}

static LRESULT CALLBACK proc( HWND w, UINT m, WPARAM wp, LPARAM lp )
{
    char buf[100];
    if (m == WM_SYSCOMMAND) { sprintf( buf, "WM_SYSCOMMAND %#x", (UINT)wp ); line( buf ); }
    if (m == WM_ACTIVATE) line( LOWORD(wp) ? "active" : "not active" );
    if (m == WM_CLOSE) PostQuitMessage( 0 );
    return DefWindowProcA( w, m, wp, lp );
}

int main( int argc, char **argv )
{
    WNDCLASSA wc = { 0, proc, 0, 0, GetModuleHandleA( NULL ), 0, LoadCursorA( 0, (LPCSTR)IDC_ARROW ), (HBRUSH)(COLOR_HIGHLIGHT + 1), 0, "winlog" };
    int x = argc > 4 ? atoi( argv[1] ) : 200, y = argc > 4 ? atoi( argv[2] ) : 150;
    int cx = argc > 4 ? atoi( argv[3] ) : 700, cy = argc > 4 ? atoi( argv[4] ) : 450;
    const char *state = argc > 5 ? argv[5] : "normal";
    DWORD end = argc > 6 ? atoi( argv[6] ) * 1000 : 20000;
    char last[200] = "", now[200];
    RECT r;
    HWND w;
    MSG msg;

    t0 = GetTickCount();
    RegisterClassA( &wc );
    w = CreateWindowA( "winlog", "winlog", WS_OVERLAPPEDWINDOW, x, y, cx, cy, 0, 0, wc.hInstance, NULL );
    ShowWindow( w, !strcmp( state, "max" ) ? SW_SHOWMAXIMIZED : !strcmp( state, "min" ) ? SW_SHOWMINIMIZED : SW_SHOWNORMAL );
    while (GetTickCount() - t0 < end)
    {
        while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) { if (msg.message == WM_QUIT) return 0; DispatchMessageA( &msg ); }
        GetWindowRect( w, &r );
        sprintf( now, "%s (%ld,%ld) %ldx%ld", IsIconic( w ) ? "minimised" : IsZoomed( w ) ? "maximised" : "normal", r.left, r.top, r.right - r.left, r.bottom - r.top );
        if (strcmp( now, last )) line( strcpy( last, now ) );
        MsgWaitForMultipleObjects( 0, NULL, FALSE, 20, QS_ALLINPUT );
    }
    return 0;
}
