/* showmax: a window that is shown and maximised right after, before the first message is read (Bridge, Audition).
 * Prints for each sequence what the window is after two seconds. It must be what was asked for last.
 * showmax N [TIMES [PAUSE]]: only the Nth sequence (0: all), several times, with PAUSE ms between the steps.
 * Four or more programs at once show what depends on timing.
 * Build: x86_64-w64-mingw32-gcc -O2 -o showmax.exe showmax.c -luser32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms; MSG msg;
    while (GetTickCount() < end) { while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg ); Sleep( 5 ); }
}
static const char *what( HWND w ) { return IsIconic( w ) ? "minimised" : IsZoomed( w ) ? "maximised" : IsWindowVisible( w ) ? "normal" : "hidden"; }

static int only, count, pause_ms;
static void run( const char *title, int cx, int cy, int c1, int c2, int c3, const char *want )
{
    HWND w; RECT r, c;
    if (++count != only && only) return;
    w = CreateWindowA( "showmax", "showmax", WS_OVERLAPPEDWINDOW, 10, 0, cx, cy, 0, 0, 0, 0 );
    ShowWindow( w, c1 );
    if (c2 >= 0) { pump( pause_ms ); ShowWindow( w, c2 ); }
    if (c3 >= 0) { pump( pause_ms ); ShowWindow( w, c3 ); }
    pump( 1500 ); GetWindowRect( w, &r ); GetClientRect( w, &c );
    printf( "%-46s %-10s %s  window (%ld,%ld) %ldx%ld client %ldx%ld\n", title, what( w ), strcmp( what( w ), want ) ? "WRONG" : "ok   ",
            r.left, r.top, r.right - r.left, r.bottom - r.top, c.right, c.bottom );
    DestroyWindow( w ); pump( 200 );
}
int main( int argc, char **argv )
{
    WNDCLASSA wc = { 0 }; RECT wa; int cx, cy, times = argc > 2 ? atoi( argv[2] ) : 1;
    only = argc > 1 ? atoi( argv[1] ) : 0; pause_ms = argc > 3 ? atoi( argv[3] ) : 0;
    wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "showmax"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA( &wc );
    SystemParametersInfoA( SPI_GETWORKAREA, 0, &wa, 0 ); cx = wa.right - wa.left - 20; cy = wa.bottom - wa.top;
    printf( "work area (%ld,%ld) %ldx%ld\n", wa.left, wa.top, wa.right - wa.left, wa.bottom - wa.top );
    for (; times > 0; times--)
    {
        count = 0;
        run( "small window, maximised at once", 600, 400, SW_SHOWMAXIMIZED, -1, -1, "maximised" );
        run( "small window, shown, maximised", 600, 400, SW_SHOWNORMAL, SW_SHOWMAXIMIZED, -1, "maximised" );
        run( "full-height window, shown, maximised (Bridge)", cx, cy, SW_SHOWNORMAL, SW_SHOWMAXIMIZED, -1, "maximised" );
        run( "shown, maximised, restored", 600, 400, SW_SHOWNORMAL, SW_SHOWMAXIMIZED, SW_RESTORE, "normal" );
        run( "maximised, restored", 600, 400, SW_SHOWMAXIMIZED, SW_RESTORE, -1, "normal" );
        run( "shown, minimised", 600, 400, SW_SHOWNORMAL, SW_MINIMIZE, -1, "minimised" );
        run( "maximised, minimised, restored", 600, 400, SW_SHOWMAXIMIZED, SW_MINIMIZE, SW_RESTORE, "maximised" );
        run( "shown, hidden, shown maximised", 600, 400, SW_SHOWNORMAL, SW_HIDE, SW_SHOWMAXIMIZED, "maximised" );
    }
    return 0;
}
