/* scrollpaint.c: a program subclasses a scroll bar control, paints it itself in WM_PAINT and hands everything else to the
 * original window procedure, as Photoshop does. Which messages make the original procedure draw over that, and which only
 * invalidate the control? (Photoshop: the picture's scroll bar turned white when the mouse left it.)
 * x86_64-w64-mingw32-gcc -O1 -o scrollpaint.exe scrollpaint.c -lgdi32 -luser32
 * With the argument "v6" it uses comctl32 version 6. Run it on Windows and in Wine and compare. */
#define _WIN32_WINNT 0x0a00
#include <windows.h>
#include <stdio.h>
#include <string.h>

static WNDPROC orig; static int paints, ncpaints, erases; static HWND bar, top; static int own = 1; static HBRUSH red;
static LRESULT CALLBACK sub( HWND h, UINT m, WPARAM w, LPARAM l )
{
    if (m == WM_NCPAINT) ncpaints++;
    if (m == WM_ERASEBKGND) erases++;
    if (m == WM_PAINT)
    {
        paints++;
        if (own) { PAINTSTRUCT ps; HDC dc = BeginPaint( h, &ps ); RECT r; GetClientRect( h, &r ); FillRect( dc, &r, red ); EndPaint( h, &ps ); return 0; }
    }
    return CallWindowProcW( orig, h, m, w, l );
}
static LRESULT CALLBACK topproc( HWND h, UINT m, WPARAM w, LPARAM l ) { return DefWindowProcW( h, m, w, l ); }
static void pump( void ) { MSG m; while (PeekMessageW( &m, 0, WM_PAINT, WM_PAINT, PM_REMOVE )) DispatchMessageW( &m ); }
/* how many of the control's pixels are not red, in percent */
static int foreign( void )
{
    HDC dc = GetDC( bar ), mem = CreateCompatibleDC( dc ); RECT r; int x, y, n = 0; GetClientRect( bar, &r );
    { HBITMAP b = CreateCompatibleBitmap( dc, r.right, r.bottom ); HGDIOBJ o = SelectObject( mem, b ); BitBlt( mem, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY );
      for (y = 0; y < r.bottom; y++) for (x = 0; x < r.right; x++) if (GetPixel( mem, x, y ) != RGB( 255, 0, 0 )) n++; SelectObject( mem, o ); DeleteObject( b ); }
    DeleteDC( mem ); ReleaseDC( bar, dc ); return n * 100 / (r.right * r.bottom);
}
static void step( const char *name, UINT m, WPARAM w, LPARAM l )
{
    int a, inv; RECT u;
    InvalidateRect( bar, NULL, TRUE ); UpdateWindow( bar ); GdiFlush(); if (foreign()) printf( "(not red before) " );
    paints = ncpaints = erases = 0;
    SendMessageW( bar, m, w, l ); GdiFlush(); a = foreign(); inv = GetUpdateRect( bar, &u, FALSE );
    printf( "%-34s drawn over %3d%%, invalid %d", name, a, inv ); if (inv) printf( " (%ld,%ld-%ld,%ld)", u.left, u.top, u.right, u.bottom );
    printf( ", painted at once %d", paints ); pump(); printf( ", later %d, foreign after that %d%%, erase %d nc %d\n", paints, foreign(), erases, ncpaints );
}
static void all( const char *what, DWORD style, int w, int h )
{
    SCROLLINFO si = { sizeof(si), SIF_ALL, 0, 100, 10, 20, 0 }; RECT r;
    printf( "%s\n", what );
    bar = CreateWindowExW( 0, L"ScrollBar", NULL, WS_CHILD | WS_VISIBLE | style, 10, 10, w, h, top, (HMENU)1, 0, NULL );
    SetScrollInfo( bar, SB_CTL, &si, FALSE ); orig = (WNDPROC)SetWindowLongPtrW( bar, GWLP_WNDPROC, (LONG_PTR)sub ); GetClientRect( bar, &r );
    step( "WM_MOUSEMOVE on the track", WM_MOUSEMOVE, 0, MAKELPARAM( r.right / 2, r.bottom - 25 ) ); step( "WM_MOUSEMOVE again", WM_MOUSEMOVE, 0, MAKELPARAM( r.right / 2, r.bottom - 25 ) );
    step( "WM_MOUSEMOVE on the arrow", WM_MOUSEMOVE, 0, MAKELPARAM( 3, 3 ) ); step( "WM_MOUSELEAVE", WM_MOUSELEAVE, 0, 0 ); step( "WM_MOUSELEAVE again", WM_MOUSELEAVE, 0, 0 );
    step( "SBM_SETPOS 30, no redraw", SBM_SETPOS, 30, FALSE ); step( "SBM_SETPOS 40, redraw", SBM_SETPOS, 40, TRUE );
    si.nPos = 50; step( "SBM_SETSCROLLINFO, no redraw", SBM_SETSCROLLINFO, FALSE, (LPARAM)&si ); si.nPos = 60; step( "SBM_SETSCROLLINFO, redraw", SBM_SETSCROLLINFO, TRUE, (LPARAM)&si ); step( "SBM_SETSCROLLINFO, the same", SBM_SETSCROLLINFO, TRUE, (LPARAM)&si );
    step( "SBM_SETRANGE", SBM_SETRANGE, 0, 90 ); step( "SBM_SETRANGEREDRAW", SBM_SETRANGEREDRAW, 0, 80 ); step( "SBM_ENABLE_ARROWS, off", SBM_ENABLE_ARROWS, ESB_DISABLE_BOTH, 0 ); step( "SBM_ENABLE_ARROWS, on", SBM_ENABLE_ARROWS, ESB_ENABLE_BOTH, 0 );
    step( "WM_ENABLE, off", WM_ENABLE, FALSE, 0 ); step( "WM_ENABLE, on", WM_ENABLE, TRUE, 0 ); step( "WM_SETFOCUS", WM_SETFOCUS, 0, 0 ); step( "WM_KILLFOCUS", WM_KILLFOCUS, 0, 0 );
    step( "WM_ERASEBKGND", WM_ERASEBKGND, 0, 0 ); step( "WM_THEMECHANGED", 0x31a, 0, 0 ); step( "WM_SYSCOLORCHANGE", WM_SYSCOLORCHANGE, 0, 0 ); step( "WM_SETTINGCHANGE", WM_SETTINGCHANGE, 0, 0 ); step( "WM_NCPAINT", WM_NCPAINT, 1, 0 ); step( "WM_PRINTCLIENT is not a message to test here", WM_NULL, 0, 0 );
    DestroyWindow( bar );
}
int main( int c, char **v )
{
    WNDCLASSW wc = { 0, topproc, 0, 0, 0, 0, 0, (HBRUSH)(COLOR_WINDOW + 1), 0, L"scrollpaint" }; ACTCTXA ctx = { sizeof(ctx) }; ULONG_PTR ck; char dir[MAX_PATH], file[MAX_PATH]; HMODULE cc;
    if (c > 1 && !strcmp( v[1], "v6" ))
    {
        static const char man[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\"><dependency><dependentAssembly><assemblyIdentity type=\"win32\" name=\"Microsoft.Windows.Common-Controls\" version=\"6.0.0.0\" processorArchitecture=\"*\" publicKeyToken=\"6595b64144ccf1df\" language=\"*\"/></dependentAssembly></dependency></assembly>";
        DWORD n; HANDLE f; GetTempPathA( MAX_PATH, dir ); GetTempFileNameA( dir, "man", 0, file ); f = CreateFileA( file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, 0 ); WriteFile( f, man, sizeof(man) - 1, &n, NULL ); CloseHandle( f );
        ctx.lpSource = file; { HANDLE h = CreateActCtxA( &ctx ); if (h == INVALID_HANDLE_VALUE || !ActivateActCtx( h, &ck )) printf( "no activation context: %lu\n", GetLastError() ); } DeleteFileA( file );
        cc = LoadLibraryA( "comctl32.dll" ); { char p[MAX_PATH] = ""; GetModuleFileNameA( cc, p, MAX_PATH ); printf( "%s\n", strstr( p, "6595b64144ccf1df_6" ) ? "comctl32 version 6" : "comctl32 version 5" ); }
    }
    red = CreateSolidBrush( RGB( 255, 0, 0 ) ); RegisterClassW( &wc );
    /* practically invisible and never active, so that it does not disturb anybody */
    top = CreateWindowExW( WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"scrollpaint", L"", WS_POPUP, 40, 40, 300, 300, 0, 0, 0, NULL );
    SetLayeredWindowAttributes( top, 0, 1, LWA_ALPHA ); ShowWindow( top, SW_SHOWNOACTIVATE ); UpdateWindow( top );
    all( "vertical", SBS_VERT, 20, 200 ); all( "horizontal", SBS_HORZ, 200, 20 );
    { BOOL th = FALSE; HMODULE ux = LoadLibraryA( "uxtheme.dll" ); BOOL (WINAPI *p)(void) = (void *)GetProcAddress( ux, "IsAppThemed" ); if (p) th = p(); printf( "themed %d\n", th ); }
    return 0;
}
