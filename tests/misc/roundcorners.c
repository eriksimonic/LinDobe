/* Round corners of fields and lists in a window that leaves out the places of its controls when it draws its
 * background, also when a control asks for what is behind it (Lightroom Classic's export window). A new window is white
 * where nothing was drawn yet, and that white must not stay in the corners (patch 0351): they have to look as in a
 * window that draws its whole background.
 * x86_64-w64-mingw32-gcc -O2 -o roundcorners.exe roundcorners.c -lcomctl32 -lgdi32 -luser32
 * usage: roundcorners.exe [dark|light] [SECONDS]   SECONDS: how long the window stays open for a look */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>

#define BACK_DARK   RGB(54,54,56)
#define BACK_LIGHT  RGB(214,219,233)
#define MAX_SIZE    16

static BOOL dark, leave_out;
static HWND win, controls[20];
static const char *names[20];
static int count, failures;
static COLORREF shots[4][20 * 4 * MAX_SIZE * MAX_SIZE];

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_CTLCOLORBTN)  /* what a push button's corners get, as on Windows */
    {
        static HBRUSH brush;
        if (!brush) brush = CreateSolidBrush( dark ? BACK_DARK : BACK_LIGHT );
        return (LRESULT)brush;
    }
    if (msg == WM_ERASEBKGND)
    {
        HBRUSH brush = CreateSolidBrush( dark ? BACK_DARK : BACK_LIGHT );
        HDC hdc = (HDC)wp;
        int i, saved = SaveDC( hdc );
        RECT rect;

        for (i = 0; leave_out && i < count; i++)
        {
            GetWindowRect( controls[i], &rect );
            MapWindowPoints( 0, hwnd, (POINT *)&rect, 2 );
            ExcludeClipRect( hdc, rect.left, rect.top, rect.right, rect.bottom );
        }
        GetClientRect( hwnd, &rect );
        FillRect( hdc, &rect, brush );
        RestoreDC( hdc, saved );
        DeleteObject( brush );
        return 1;
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms;
    MSG msg;
    while ((int)(end - GetTickCount()) > 0)
    {
        while (PeekMessageW( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageW( &msg );
        Sleep( 5 );
    }
}

static HWND add( const char *name, const WCHAR *class, const WCHAR *text, DWORD style, DWORD ex, int width, int height )
{
    int dpi = GetDpiForWindow( win ), n = count;
    HWND hwnd = CreateWindowExW( ex, class, text, WS_CHILD | style, MulDiv( n % 2 ? 230 : 20, dpi, 96 ),
                                 MulDiv( 20 + n / 2 * 44, dpi, 96 ), MulDiv( width, dpi, 96 ),
                                 MulDiv( height, dpi, 96 ), win, 0, 0, 0 );
    if (!hwnd) { printf( "FAIL: no %s\n", name ); failures++; return 0; }
    names[count] = name;
    controls[count++] = hwnd;
    if (!wcscmp( class, WC_COMBOBOXEXW ))
    {
        COMBOBOXEXITEMW item = { CBEIF_TEXT, -1, (WCHAR *)L"First choice" };
        SendMessageW( hwnd, CBEM_INSERTITEMW, 0, (LPARAM)&item );
        SendMessageW( hwnd, CB_SETCURSEL, 0, 0 );
    }
    if (!wcscmp( class, WC_COMBOBOXW ))
    {
        SendMessageW( hwnd, CB_ADDSTRING, 0, (LPARAM)L"First choice" );
        SendMessageW( hwnd, CB_ADDSTRING, 0, (LPARAM)L"Second choice" );
        SendMessageW( hwnd, CB_SETCURSEL, 0, 0 );
    }
    return hwnd;
}

/* the pixels in the corners of all controls */
static void shoot( COLORREF *pixels )
{
    int i, c, x, y, size = MulDiv( 4, GetDpiForWindow( win ), 96 );
    HDC hdc = GetDCEx( win, 0, DCX_CACHE );
    RECT r;

    for (i = 0; i < count; i++)
    {
        GetWindowRect( controls[i], &r );
        MapWindowPoints( 0, win, (POINT *)&r, 2 );
        for (c = 0; c < 4; c++)
            for (y = 0; y < size; y++)
                for (x = 0; x < size; x++)
                    pixels[((i * 4 + c) * MAX_SIZE + y) * MAX_SIZE + x] =
                        GetPixel( hdc, c & 1 ? r.right - 1 - x : r.left + x, c & 2 ? r.bottom - 1 - y : r.top + y );
    }
    ReleaseDC( win, hdc );
}

static BOOL is_between( BYTE value, BYTE a, BYTE b, BYTE c )
{
    return value >= min( a, min( b, c )) && value <= max( a, max( b, c ));
}

/* the outermost pixel of a corner is a part of the border, the colour beside the control, or a mix of the two; in the
 * light palette the lists are pictures of the theme with corners of their own */
static void check_outside( const char *when )
{
    HDC hdc = GetDCEx( win, 0, DCX_CACHE );
    RECT r;
    int i, c;

    for (i = 0; i < count; i++)
    {
        GetWindowRect( controls[i], &r );
        MapWindowPoints( 0, win, (POINT *)&r, 2 );
        for (c = 0; c < 4; c++)
        {
            int x = c & 1 ? r.right - 1 : r.left, y = c & 2 ? r.bottom - 1 : r.top;
            COLORREF corner = GetPixel( hdc, x, y ), beside = GetPixel( hdc, c & 1 ? x + 1 : x - 1, c & 2 ? y + 1 : y - 1 );

            COLORREF a = GetPixel( hdc, (r.left + r.right) / 2, y ), b = GetPixel( hdc, x, (r.top + r.bottom) / 2 );

            if (is_between( GetRValue(corner), GetRValue(beside), GetRValue(a), GetRValue(b) ) &&
                is_between( GetGValue(corner), GetGValue(beside), GetGValue(a), GetGValue(b) ) &&
                is_between( GetBValue(corner), GetBValue(beside), GetBValue(a), GetBValue(b) )) continue;
            printf( "FAIL: %s, %s, %s %s corner is %06lx, beside it is %06lx\n", when, names[i],
                    c & 2 ? "lower" : "upper", c & 1 ? "right" : "left", corner, beside );
            failures++;
        }
    }
    ReleaseDC( win, hdc );
}

/* shows all controls for the first time, on something that doesn't belong there or on the window's background */
static void draw( BOOL leave_out_places, COLORREF *first, COLORREF *focus )
{
    RECT r;
    HDC hdc;
    int i;

    leave_out = FALSE;
    for (i = 0; i < count; i++) ShowWindow( controls[i], SW_HIDE );
    SetFocus( win );
    RedrawWindow( win, NULL, 0, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW );
    leave_out = leave_out_places;
    for (i = 0; i < count; i++)
    {
        if (leave_out)
        {
            GetWindowRect( controls[i], &r );
            MapWindowPoints( 0, win, (POINT *)&r, 2 );
            hdc = GetDCEx( win, 0, DCX_CACHE );
            PatBlt( hdc, r.left, r.top, r.right - r.left, r.bottom - r.top, dark ? WHITENESS : BLACKNESS );
            ReleaseDC( win, hdc );
        }
        ShowWindow( controls[i], SW_SHOWNA );
        UpdateWindow( controls[i] );
    }
    pump( 200 );
    shoot( first );
    if (dark) check_outside( leave_out ? "places left out" : "whole background" );
    SetFocus( controls[0] );
    pump( 200 );
    SetFocus( controls[6] );
    pump( 200 );
    shoot( focus );
}

static void compare( const char *when, const COLORREF *want, const COLORREF *got )
{
    int i, c, k, wrong, bad = 0;

    for (i = 0; i < count; i++)
        for (c = 0; c < 4; c++)
        {
            for (k = wrong = 0; k < MAX_SIZE * MAX_SIZE; k++)
                if (want[(i * 4 + c) * MAX_SIZE * MAX_SIZE + k] != got[(i * 4 + c) * MAX_SIZE * MAX_SIZE + k])
                {
                    if (!wrong++) bad = k;
                }
            if (!wrong) continue;
            k = (i * 4 + c) * MAX_SIZE * MAX_SIZE + bad;
            printf( "FAIL: %s, %s, %s %s corner: %d pixels, the first is %06lx instead of %06lx\n", when, names[i],
                    c & 2 ? "lower" : "upper", c & 1 ? "right" : "left", wrong, got[k], want[k] );
            failures++;
        }
}

int main( int argc, char **argv )
{
    static const int ids[] = { COLOR_WINDOW, COLOR_WINDOWTEXT, COLOR_BTNFACE, COLOR_BTNTEXT, COLOR_GRAYTEXT,
                               COLOR_HIGHLIGHT, COLOR_HIGHLIGHTTEXT };
    static const COLORREF dark_colors[] = { RGB(35,35,37), RGB(240,240,240), RGB(45,45,47), RGB(240,240,240),
                                            RGB(128,128,128), RGB(38,112,187), RGB(255,255,255) };
    static const COLORREF light_colors[] = { RGB(255,255,255), RGB(0,0,0), RGB(240,240,240), RGB(0,0,0),
                                             RGB(131,131,131), RGB(0,120,215), RGB(255,255,255) };
    INITCOMMONCONTROLSEX icc = { sizeof(icc), 0xffff };
    WNDCLASSW wc = { .lpfnWndProc = proc, .lpszClassName = L"roundcorners" };
    COLORREF old[ARRAYSIZE(ids)];
    WCHAR dir[MAX_PATH], path[MAX_PATH];
    ACTCTXW act = { sizeof(act) };
    ULONG_PTR cookie;
    int i, seconds = argc > 2 ? atoi( argv[2] ) : 0;
    FILE *f;

    dark = argc < 2 || strcmp( argv[1], "light" );
    SetProcessDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );
    GetTempPathW( MAX_PATH, dir );
    wsprintfW( path, L"%sroundcorners.manifest", dir );
    if ((f = _wfopen( path, L"w" )))
    {
        fputs( "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\"><dependency><dependentAssembly>"
               "<assemblyIdentity type=\"win32\" name=\"Microsoft.Windows.Common-Controls\" version=\"6.0.0.0\" "
               "processorArchitecture=\"*\" publicKeyToken=\"6595b64144ccf1df\" language=\"*\"/></dependentAssembly>"
               "</dependency></assembly>", f );
        fclose( f );
    }
    act.lpSource = path;
    ActivateActCtx( CreateActCtxW( &act ), &cookie );
    DeleteFileW( path );
    InitCommonControlsEx( &icc );

    for (i = 0; i < ARRAYSIZE(ids); i++) old[i] = GetSysColor( ids[i] );
    SetSysColors( ARRAYSIZE(ids), ids, dark ? dark_colors : light_colors );
    pump( 200 );

    wc.hCursor = LoadCursorW( 0, (WCHAR *)IDC_ARROW );
    RegisterClassW( &wc );
    win = CreateWindowW( L"roundcorners", L"Round corners", WS_OVERLAPPEDWINDOW, 60, 60, 100, 100, 0, 0, 0, 0 );
    SetWindowPos( win, 0, 0, 0, MulDiv( 470, GetDpiForWindow( win ), 96 ), MulDiv( 440, GetDpiForWindow( win ), 96 ),
                  SWP_NOMOVE | SWP_NOZORDER );
    ShowWindow( win, SW_SHOWNORMAL );
    pump( 200 );

    add( "list", WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 0, 180, 200 );
    add( "disabled list", WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_DISABLED, 0, 180, 200 );
    add( "list with a text field", WC_COMBOBOXW, L"", CBS_DROPDOWN | WS_VSCROLL, 0, 180, 200 );
    add( "disabled list with a text field", WC_COMBOBOXW, L"", CBS_DROPDOWN | WS_VSCROLL | WS_DISABLED, 0, 180, 200 );
    add( "list in a frame window", WC_COMBOBOXEXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL, 0, 180, 200 );
    add( "disabled list in a frame window", WC_COMBOBOXEXW, L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_DISABLED, 0, 180, 200 );
    add( "text field", WC_EDITW, L"Text", ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 180, 26 );
    add( "disabled text field", WC_EDITW, L"Text", WS_DISABLED, WS_EX_CLIENTEDGE, 180, 26 );
    add( "several lines", WC_EDITW, L"One\r\ntwo\r\nthree", ES_MULTILINE | WS_VSCROLL, WS_EX_CLIENTEDGE, 180, 36 );
    add( "IP address", WC_IPADDRESSW, L"", 0, WS_EX_CLIENTEDGE, 180, 26 );
    add( "button", WC_BUTTONW, L"Button", 0, 0, 120, 30 );
    add( "default button", WC_BUTTONW, L"Default", BS_DEFPUSHBUTTON, 0, 120, 30 );
    draw( FALSE, shots[0], shots[1] );
    draw( TRUE, shots[2], shots[3] );
    compare( "first drawing", shots[0], shots[2] );
    compare( "after a change of the focus", shots[1], shots[3] );

    if (seconds) pump( seconds * 1000 );
    DestroyWindow( win );
    SetSysColors( ARRAYSIZE(ids), ids, old );
    printf( "%s: %d failures\n", dark ? "dark" : "light", failures );
    return failures;
}
