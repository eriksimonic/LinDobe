/* caption: does the drawn title bar follow a change made while redrawing is off (WM_SETREDRAW, or WS_VISIBLE taken away)?
 * Lightroom Classic changes its title that way at every change of module; Wine kept the old name in the title bar.
 * Each case compares the title bar's pixels before the change, after it, and after a forced repaint of the frame.
 * Build: x86_64-w64-mingw32-gcc -O2 -o caption.exe caption.c -luser32 -lgdi32 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int wine, logging;
static LRESULT CALLBACK proc( HWND w, UINT m, WPARAM wp, LPARAM lp )
{
    if (logging && (m == WM_NCPAINT || m == WM_ERASEBKGND || m == WM_PAINT || m == WM_NCACTIVATE || m == WM_SYNCPAINT))
        printf( " %s", m == WM_NCPAINT ? "WM_NCPAINT" : m == WM_ERASEBKGND ? "WM_ERASEBKGND" : m == WM_PAINT ? "WM_PAINT" : m == WM_SYNCPAINT ? "WM_SYNCPAINT" : "WM_NCACTIVATE" );
    return DefWindowProcA( w, m, wp, lp );
}
static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms; MSG msg;
    do { while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg ); Sleep( 5 ); } while (GetTickCount() < end);
}
#define CX 420
#define CY 26
static void grab( HWND w, DWORD *px )
{
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), CX, -CY, 1, 32, BI_RGB } }; void *bits; RECT r;
    HDC src = wine ? GetWindowDC( w ) : GetDC( 0 ), dc = CreateCompatibleDC( src ); HBITMAP b = CreateDIBSection( src, &bi, DIB_RGB_COLORS, &bits, 0, 0 );
    GetWindowRect( w, &r ); if (wine) r.left = r.top = 0;
    SelectObject( dc, b ); BitBlt( dc, 0, 0, CX, CY, src, r.left + 8, r.top + 2, SRCCOPY ); GdiFlush();
    memcpy( px, bits, CX * CY * 4 ); DeleteDC( dc ); DeleteObject( b ); ReleaseDC( wine ? w : 0, src );
}
static int diff( DWORD *a, DWORD *b ) { int i, n = 0; for (i = 0; i < CX * CY; i++) n += (a[i] & 0xffffff) != (b[i] & 0xffffff); return n; }

static void run( int how, const char *title )
{
    static DWORD a[CX * CY], b[CX * CY], c[CX * CY];
    HWND w = CreateWindowA( "caption", "Library", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 200, 700, 300, 0, 0, 0, 0 ), o = 0;
    SetForegroundWindow( w ); pump( 700 ); grab( w, a );
    printf( "%-62s", title ); logging = 1;
    if (how == 6 || how == 7) SetWindowLongA( w, GWL_STYLE, GetWindowLongA( w, GWL_STYLE ) & ~WS_VISIBLE );
    else if (how >= 1) SendMessageA( w, WM_SETREDRAW, FALSE, 0 );
    if (how <= 2 || how == 5 || how == 6 || how == 8) SetWindowTextA( w, "Develop and more" );
    if (how == 3 || how == 7) SendMessageA( w, WM_SETICON, ICON_SMALL, (LPARAM)LoadIconA( 0, (LPCSTR)IDI_ERROR ) );
    if (how == 4) { o = CreateWindowA( "caption", "other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 560, 300, 100, 0, 0, 0, 0 ); SetForegroundWindow( o ); }
    if (how == 5) SetWindowTextA( w, "Library" );   /* there and back: nothing to repaint */
    if (how == 8) DefWindowProcA( w, WM_NCPAINT, 1, 0 );   /* nothing to see while redrawing is off */
    if (how == 6 || how == 7) SetWindowLongA( w, GWL_STYLE, GetWindowLongA( w, GWL_STYLE ) | WS_VISIBLE );
    else if (how >= 1) SendMessageA( w, WM_SETREDRAW, TRUE, 0 );
    if (how == 2) RedrawWindow( w, 0, 0, RDW_INVALIDATE | RDW_ALLCHILDREN );
    pump( 400 ); logging = 0; grab( w, b );
    SetWindowPos( w, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED ); pump( 300 ); grab( w, c );
    printf( "\n    changed %d pixels, missing %d: %s\n", diff( a, b ), diff( b, c ), diff( b, c ) ? "the title bar is OLD" : "ok" );
    DestroyWindow( w ); if (o) DestroyWindow( o ); pump( 150 );
}
int main(void)
{
    WNDCLASSA wc = { 0 };
    wine = GetProcAddress( GetModuleHandleA( "ntdll.dll" ), "wine_get_version" ) != NULL;
    wc.lpfnWndProc = proc; wc.lpszClassName = "caption"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA( &wc );
    run( 0, "0 a new text:" ); run( 1, "1 redraw off, a new text, redraw on:" ); run( 2, "2 the same, then the client area is redrawn:" );
    run( 3, "3 redraw off, a new icon, redraw on:" ); run( 4, "4 redraw off, another window is activated, redraw on:" ); run( 5, "5 redraw off, a new text and the old one again, redraw on:" );
    run( 6, "6 WS_VISIBLE off, a new text, on (Lightroom Classic):" ); run( 7, "7 WS_VISIBLE off, a new icon, on:" ); run( 8, "8 redraw off, a new text, the frame painted, redraw on:" );
    return 0;
}
