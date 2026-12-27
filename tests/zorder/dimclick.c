/* dimclick: a click beside a modal dialog, on the disabled window that dims the program behind it.
 * Lightroom's "What's New": main window (disabled), a disabled layered popup over it (the dimmer), and the dialog above,
 * both owned by the main window. A window manager raises the clicked dimmer, and the dialog lies under it: it looks dark
 * and can't be reached any more. On Windows a disabled window takes no click.
 *   dimclick.exe click            clicks by itself with SendInput (on Windows, that is a real click)
 *   dimclick.exe wait [SECONDS]   prints "CLICK x y" and waits for a click from outside (Wine: it must go through the
 *                                 window manager, e.g. tools/uin.py)
 * For each case: the order from the top, the active, focus and foreground window, before and after the click.
 * Build: x86_64-w64-mingw32-gcc -O2 -o dimclick.exe dimclick.c -luser32 -lgdi32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static HWND top, dim, dlg, dlg2, other;
static int logging, self_click, secs = 12, clicked;

static const char *name( HWND w )
{
    return !w ? "none" : w == top ? "main" : w == dim ? "dimmer" : w == dlg ? "dialog" : w == dlg2 ? "dialog2" : w == other ? "other" : "?";
}

static LRESULT CALLBACK proc( HWND w, UINT m, WPARAM wp, LPARAM lp )
{
    if (logging && m == WM_SETCURSOR && HIWORD(lp) != WM_MOUSEMOVE)
    {
        printf( "    %s: WM_SETCURSOR for %s, hit %d, mouse message %x\n", name( w ), name( (HWND)wp ), (short)LOWORD(lp), HIWORD(lp) );
        clicked = 1;
    }
    if (logging && (m == WM_MOUSEACTIVATE || m == WM_LBUTTONDOWN || m == WM_ACTIVATE || m == WM_NCACTIVATE))
        printf( "    %s: %s %x\n", name( w ), m == WM_MOUSEACTIVATE ? "WM_MOUSEACTIVATE" : m == WM_ACTIVATE ? "WM_ACTIVATE" :
                m == WM_NCACTIVATE ? "WM_NCACTIVATE" : "WM_LBUTTONDOWN", (int)LOWORD(wp) );
    if (logging && m == WM_LBUTTONDOWN) clicked = 1;
    if (m == WM_PAINT)
    {
        PAINTSTRUCT ps; RECT r; HDC dc = BeginPaint( w, &ps ); HBRUSH b = CreateSolidBrush( (COLORREF)GetWindowLongPtrA( w, GWLP_USERDATA ) );
        GetClientRect( w, &r ); FillRect( dc, &r, b ); DeleteObject( b ); EndPaint( w, &ps );
        return 0;
    }
    return DefWindowProcA( w, m, wp, lp );
}

static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms; MSG msg;
    while (GetTickCount() < end) { while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) { TranslateMessage( &msg ); DispatchMessageA( &msg ); } Sleep( 5 ); }
}

static HWND make( HWND owner, DWORD style, DWORD ex, int x, int y, int cx, int cy, COLORREF c, int alpha, const char *title )
{
    HWND w = CreateWindowExA( ex, "dimclick", title, style, x, y, cx, cy, owner, 0, 0, 0 );
    SetWindowLongPtrA( w, GWLP_USERDATA, c );
    if (ex & WS_EX_LAYERED) SetLayeredWindowAttributes( w, 0, alpha, LWA_ALPHA );
    return w;
}

static void state( const char *when )
{
    GUITHREADINFO gi = { sizeof(gi) }; HWND w; POINT pt; RECT r;
    printf( "  %-7s", when );
    for (w = GetTopWindow( 0 ); w; w = GetWindow( w, GW_HWNDNEXT ))
        if (IsWindowVisible( w ) && strcmp( name( w ), "?" )) printf( " %s", name( w ) );
    GetWindowRect( dlg, &r ); pt.x = (r.left + r.right) / 2; pt.y = (r.top + r.bottom) / 2;
    GetGUIThreadInfo( 0, &gi );
    printf( " | active %s, focus %s, foreground %s | in the dialog's middle: %s\n", name( GetActiveWindow() ), name( GetFocus() ),
            name( GetForegroundWindow() ), name( WindowFromPoint( pt ) ) );
    fflush( stdout );
}

static void click( int x, int y )
{
    DWORD end;
    clicked = 0; logging = 1;
    if (self_click)
    {
        INPUT in[3] = { { INPUT_MOUSE }, { INPUT_MOUSE }, { INPUT_MOUSE } };
        in[0].mi.dx = (x * 65536 + 32768) / GetSystemMetrics( SM_CXSCREEN ); in[0].mi.dy = (y * 65536 + 32768) / GetSystemMetrics( SM_CYSCREEN );
        in[0].mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE; in[1].mi.dwFlags = MOUSEEVENTF_LEFTDOWN; in[2].mi.dwFlags = MOUSEEVENTF_LEFTUP;
        SendInput( 3, in, sizeof(INPUT) );
        pump( 500 );
    }
    else
    {
        printf( "CLICK %d %d\n", x, y ); fflush( stdout );
        for (end = GetTickCount() + secs * 1000; !clicked && GetTickCount() < end;) pump( 50 );
        if (!clicked) printf( "    no click seen\n" );
        pump( 1200 );
    }
    logging = 0;
}

/* how: 0 the dialog is active; 1 it is shown without activation, as Lightroom's; 2 as 1, and another program's window
 * (here: of another thread) is active; 3 as 0 with a second dialog, owned by the first; 4 the dimmer comes after the dialog,
 * put below it; 5 as 0, the dimmer goes away and comes back below the dialog before the click; 6 as 1, the dimmer is shown with
 * SW_SHOW, as Lightroom's; 7 and 8 as 0, the dimmer is hidden or destroyed and the dialog stays: the click is on the main window */
static void run( int how, const char *title )
{
    int x = 200, y = 150;
    RECT r;
    printf( "%s\n", title );
    top = make( 0, WS_OVERLAPPEDWINDOW, 0, x, y, 900, 600, RGB(40,90,200), 255, "dimclick main" );
    ShowWindow( top, SW_SHOW ); SetForegroundWindow( top ); pump( 700 );
    GetWindowRect( top, &r ); x = r.left; y = r.top;   /* GNOME's window manager puts it elsewhere */
    dim = make( top, WS_POPUP | WS_DISABLED, WS_EX_LAYERED | WS_EX_TOOLWINDOW, x + 5, y + 30, 890, 560, RGB(0,0,0), 153, "dimmer" );
    dlg = make( top, WS_POPUP, WS_EX_LAYERED | WS_EX_TOOLWINDOW, x + 250, y + 150, 400, 300, RGB(250,220,0), 255, "dialog" );
    if (how != 4) ShowWindow( dim, how == 6 ? SW_SHOW : SW_SHOWNOACTIVATE );
    EnableWindow( top, FALSE );
    ShowWindow( dlg, how == 1 || how == 2 || how == 6 ? SW_SHOWNOACTIVATE : SW_SHOW );
    if (how == 4) SetWindowPos( dim, dlg, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW );
    if (how == 5) { pump( 300 ); ShowWindow( dim, SW_HIDE ); pump( 300 ); SetWindowPos( dim, dlg, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW ); }
    if (how == 7 || how == 8) pump( 300 );
    if (how == 7) ShowWindow( dim, SW_HIDE );
    if (how == 8) { DestroyWindow( dim ); dim = 0; }
    if (how == 3)
    {
        dlg2 = make( dlg, WS_POPUP, WS_EX_LAYERED | WS_EX_TOOLWINDOW, x + 350, y + 350, 300, 150, RGB(0,220,120), 255, "dialog2" );
        ShowWindow( dlg2, SW_SHOW );
    }
    if (how == 2)
    {
        STARTUPINFOA si = { sizeof(si) }; PROCESS_INFORMATION pi; char cmd[MAX_PATH + 20], exe[MAX_PATH]; int i;
        GetModuleFileNameA( 0, exe, MAX_PATH ); sprintf( cmd, "\"%s\" other", exe );
        if (CreateProcessA( 0, cmd, 0, 0, FALSE, 0, 0, 0, &si, &pi )) { CloseHandle( pi.hThread ); CloseHandle( pi.hProcess ); }
        for (i = 0; i < 60 && !(other = FindWindowA( "dimclick", "dimclick other" )); i++) pump( 50 );
        pump( 700 );
    }
    pump( 700 );
    state( "before" );
    click( x + 100, y + 500 );
    state( "after" );
    click( x + 450, y + 200 );   /* and now into the dialog */
    state( "then" );
    if (other) { PostMessageA( other, WM_CLOSE, 0, 0 ); other = 0; }
    EnableWindow( top, TRUE );
    if (dlg2) DestroyWindow( dlg2 );
    DestroyWindow( dlg ); if (dim) DestroyWindow( dim ); DestroyWindow( top ); dlg2 = dlg = dim = top = 0;
    pump( 300 );
}

int main( int argc, char **argv )
{
    static const char *names[] = { "0 the dialog is active", "1 the dialog is shown without activation (Lightroom)", "2 like 1, another program is active",
                                   "3 like 0, with a second dialog owned by the first", "4 the dimmer comes last and goes below the dialog",
                                   "5 like 0, the dimmer was hidden and came back", "6 like 1, the dimmer is shown with SW_SHOW (Lightroom)",
                                   "7 like 0, the dimmer was hidden, the click is on the main window", "8 like 7, the dimmer was destroyed" };
    WNDCLASSA wc = { 0 }; int i, only = -1;
    wc.lpfnWndProc = proc; wc.lpszClassName = "dimclick"; wc.hCursor = LoadCursorA( 0, (LPCSTR)IDC_ARROW ); RegisterClassA( &wc );
    if (argc > 1 && !strcmp( argv[1], "other" ))
    {
        MSG msg; HWND w = make( 0, WS_OVERLAPPEDWINDOW, 0, 1200, 200, 300, 300, RGB(120,120,120), 255, "dimclick other" );
        DWORD end = GetTickCount() + 60000;
        ShowWindow( w, SW_SHOW ); SetForegroundWindow( w );
        SetTimer( w, 1, 500, NULL );
        while (IsWindow( w ) && GetTickCount() < end && GetMessageA( &msg, 0, 0, 0 )) DispatchMessageA( &msg );
        return 0;
    }
    self_click = argc < 2 || strcmp( argv[1], "wait" );
    if (argc > 2) only = atoi( argv[2] );
    for (i = 0; i < (int)(sizeof(names) / sizeof(names[0])); i++) if (only < 0 || only == i) run( i, names[i] );
    return 0;
}
