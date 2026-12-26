/* minstart.c : a window that starts minimized (start), or one that minimizes itself after 2 s and changes its frame whenever it is
 * activated, as Lightroom Classic does (frame). Prints its messages with the time. It has to stay minimized until the desktop
 * brings it back, and then stay on the screen. On a desktop without minimized windows (Sway) it has to come back at once.
 * minstart.exe start|frame [seconds]
 * x86_64-w64-mingw32-gcc -O2 -Wall -o minstart.exe minstart.c -luser32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static DWORD t0; static BOOL frame;
#define P(...) do { printf( "%6lu ", GetTickCount() - t0 ); printf( __VA_ARGS__ ); printf( "\n" ); fflush( stdout ); } while (0)
static LRESULT CALLBACK proc( HWND w, UINT m, WPARAM wp, LPARAM lp )
{
    if (m == WM_SIZE) P( "WM_SIZE %u %ux%u", (UINT)wp, LOWORD(lp), HIWORD(lp) );
    if (m == WM_SYSCOMMAND) P( "WM_SYSCOMMAND %#x", (UINT)wp );
    if (m == WM_ACTIVATE) P( "WM_ACTIVATE %#x", (UINT)wp );
    if (m == WM_NCACTIVATE && frame) SetWindowPos( w, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED );
    if (m == WM_CLOSE) PostQuitMessage( 0 );
    return DefWindowProcA( w, m, wp, lp );
}
int main( int argc, char **argv )
{
    WNDCLASSA wc = { 0, proc, 0, 0, GetModuleHandleA( NULL ), 0, LoadCursorA( 0, (LPCSTR)IDC_ARROW ), (HBRUSH)(COLOR_HIGHLIGHT + 1), 0, "minstart" };
    HWND w; MSG m; DWORD end; int start = argc > 1 && !strcmp( argv[1], "start" ), icon = -1;
    frame = argc > 1 && !strcmp( argv[1], "frame" ); t0 = GetTickCount(); end = t0 + (argc > 2 ? atoi( argv[2] ) : 10) * 1000;
    RegisterClassA( &wc ); w = CreateWindowA( "minstart", "MinStart", WS_OVERLAPPEDWINDOW, 200, 200, 700, 450, 0, 0, wc.hInstance, NULL );
    ShowWindow( w, start ? SW_SHOWMINIMIZED : SW_SHOWNORMAL );
    while ((int)(end - GetTickCount()) > 0)
    {
        while (PeekMessageA( &m, 0, 0, 0, PM_REMOVE )) { if (m.message == WM_QUIT) return 0; DispatchMessageA( &m ); }
        if (IsIconic( w ) != icon) { icon = IsIconic( w ); P( "%s", icon ? "minimized" : "not minimized" ); }
        if (!start && GetTickCount() - t0 > 2000) { start = 1; SendMessageA( w, WM_SYSCOMMAND, SC_MINIMIZE, 0 ); }
        MsgWaitForMultipleObjects( 0, NULL, FALSE, 20, QS_ALLINPUT );
    }
    P( "end: iconic %d foreground %d", IsIconic( w ), GetForegroundWindow() == w ); return 0;
}
