/* popupdesk: a window (green) with two owned popups that a window manager doesn't manage: a red tool window without a title bar,
 * and a blue one that belongs to the red one. Both must go and come back with the window when the user changes to another virtual
 * desktop, although the program isn't minimized. A third popup (yellow) is hidden by the program while it is away: it has to stay
 * hidden after the way back. Look at the screen: this program can't see what the desktop shows.
 *   popupdesk.exe [SECONDS]     prints READY, and what Windows says about the windows each second
 * Build: x86_64-w64-mingw32-gcc -O2 -o popupdesk.exe popupdesk.c -luser32 -lgdi32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static LRESULT CALLBACK proc( HWND w, UINT m, WPARAM wp, LPARAM lp )
{
    if (m == WM_PAINT)
    {
        PAINTSTRUCT ps; RECT r; HDC dc = BeginPaint( w, &ps ); HBRUSH b = CreateSolidBrush( (COLORREF)GetWindowLongPtrA( w, GWLP_USERDATA ) );
        GetClientRect( w, &r ); FillRect( dc, &r, b ); DeleteObject( b ); EndPaint( w, &ps );
        return 0;
    }
    if (m == WM_SIZE && wp == SIZE_MINIMIZED) printf( "  WM_SIZE: minimized\n" );
    return DefWindowProcA( w, m, wp, lp );
}
static HWND make( const char *title, DWORD ex, DWORD style, int x, int y, int cx, int cy, HWND owner, COLORREF c )
{
    HWND w = CreateWindowExA( ex, "popupdesk", title, style, x, y, cx, cy, owner, 0, 0, 0 );
    SetWindowLongPtrA( w, GWLP_USERDATA, c ); ShowWindow( w, owner ? SW_SHOWNA : SW_SHOW ); UpdateWindow( w );
    return w;
}
int main( int argc, char **argv )
{
    WNDCLASSA wc = { 0, proc }; HWND top, red, blue, yellow; MSG msg; int secs = argc > 1 ? atoi( argv[1] ) : 8, i; DWORD end;
    wc.lpszClassName = "popupdesk"; wc.hCursor = LoadCursorA( 0, (LPCSTR)IDC_ARROW ); RegisterClassA( &wc ); setvbuf( stdout, 0, _IONBF, 0 );
    top = make( "popupdesk", 0, WS_OVERLAPPEDWINDOW, 200, 150, 600, 400, 0, RGB(0,160,0) );
    red = make( "", WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, WS_POPUP, 260, 260, 120, 100, top, RGB(200,0,0) );
    blue = make( "", WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, WS_POPUP, 320, 320, 120, 100, red, RGB(0,0,200) );
    yellow = make( "", WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, WS_POPUP, 560, 260, 120, 100, top, RGB(220,200,0) );
    for (i = 0; i < secs; i++)
    {
        for (end = GetTickCount() + 1000; GetTickCount() < end; Sleep( 5 )) while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg );
        if (!i) printf( "READY\n" );
        if (i == 3) { ShowWindow( yellow, SW_HIDE ); printf( "  yellow hidden by the program\n" ); }
        printf( "%d s: main %s%s, red %s, blue %s, yellow %s\n", i + 1, IsWindowVisible( top ) ? "visible" : "hidden", IsIconic( top ) ? ", MINIMIZED" : "",
                IsWindowVisible( red ) ? "visible" : "hidden", IsWindowVisible( blue ) ? "visible" : "hidden", IsWindowVisible( yellow ) ? "visible" : "hidden" );
    }
    return 0;
}
