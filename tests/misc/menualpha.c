/* Pictures with transparency in menus: Windows blends 32-bit DIB sections with premultiplied alpha into the menu, as an
 * item's picture (hbmpItem) and as its own marks (hbmpChecked, hbmpUnchecked), see "Visual Style Menus" in Microsoft's
 * documentation. InDesign marks its new functions that way. Prints FAIL lines and a count.
 * x86_64-w64-mingw32-gcc -O2 -o menualpha.exe menualpha.c -lgdi32 -luser32
 * usage: menualpha.exe [SECONDS]   SECONDS: how long the menu stays open for a look (default: closes at once) */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define DOT RGB(37,140,240)   /* a disc of this colour, everything around it is transparent (black, alpha 0) */

enum kind { UNCHECKED, CHECKED, PICTURE };
enum look { BLENDED, OPAQUE_BLACK, REPORT };

static const struct item
{
    const char *name;
    enum kind kind;
    int width, height;     /* 0: the size of a check mark */
    BOOL section, alpha;
    UINT state;
    enum look want;
}
items[] =
{
    { "mark, not checked",             UNCHECKED, 0, 0,   TRUE,  TRUE,  0,          BLENDED },
    { "mark, checked",                 CHECKED,   0, 0,   TRUE,  TRUE,  0,          BLENDED },
    { "mark, highlighted",             UNCHECKED, 0, 0,   TRUE,  TRUE,  MF_HILITE,  BLENDED },
    { "mark, greyed",                  UNCHECKED, 0, 0,   TRUE,  TRUE,  MF_GRAYED,  REPORT },
    { "picture",                       PICTURE,   16, 16, TRUE,  TRUE,  0,          BLENDED },
    { "picture, greyed",               PICTURE,   16, 16, TRUE,  TRUE,  MF_GRAYED,  REPORT },
    { "picture without alpha",         PICTURE,   16, 16, TRUE,  FALSE, 0,          REPORT },
    { "mark without alpha",            UNCHECKED, 0, 0,   TRUE,  FALSE, 0,          REPORT },
    { "mark, no DIB section",          UNCHECKED, 0, 0,   FALSE, TRUE,  0,          REPORT },
    { "mark, narrow and high",         UNCHECKED, 12, 28, TRUE,  TRUE,  0,          REPORT },
    { "mark, small",                   UNCHECKED, 8, 8,   TRUE,  TRUE,  0,          REPORT },
    { "mark, large",                   UNCHECKED, 40, 40, TRUE,  TRUE,  0,          REPORT },
};

static HMENU menu;
static HWND win;
static int failures, seconds, check_width, check_height;

static HBITMAP make_bitmap( int width, int height, BOOL section, BOOL alpha )
{
    BITMAPINFO info = {{ sizeof(info.bmiHeader), width, -height, 1, 32, BI_RGB }};
    int x, y, size = min( width, height );
    DWORD *bits;
    HBITMAP ret = CreateDIBSection( 0, &info, DIB_RGB_COLORS, (void **)&bits, NULL, 0 );

    for (y = 0; y < height; y++)
        for (x = 0; x < width; x++)
        {
            int dx = 2 * x + 1 - width, dy = 2 * y + 1 - height;
            BOOL inside = dx * dx + dy * dy <= (size - 2) * (size - 2);
            bits[y * width + x] = !inside ? 0 : (alpha ? 0xff000000 : 0) | (GetRValue(DOT) << 16) | (GetGValue(DOT) << 8) | GetBValue(DOT);
        }
    if (!section)
    {
        HDC hdc = GetDC( 0 );
        HBITMAP ddb = CreateDIBitmap( hdc, &info.bmiHeader, CBM_INIT, bits, &info, DIB_RGB_COLORS );
        ReleaseDC( 0, hdc );
        DeleteObject( ret );
        ret = ddb;
    }
    return ret;
}

static BOOL near_color( COLORREF a, COLORREF b )
{
    return abs( GetRValue(a) - GetRValue(b) ) < 24 && abs( GetGValue(a) - GetGValue(b) ) < 24 &&
           abs( GetBValue(a) - GetBValue(b) ) < 24;
}

static HWND find_menu( void )
{
    HWND hwnd = 0;
    DWORD pid;
    while ((hwnd = FindWindowExW( 0, hwnd, L"#32768", NULL )))
        if (GetWindowThreadProcessId( hwnd, &pid ) == GetCurrentThreadId() && IsWindowVisible( hwnd )) return hwnd;
    return 0;
}

static void check_menu(void)
{
    HWND hwnd = find_menu();
    RECT wnd, r;
    HBITMAP bitmap;
    HDC hdc, mem;
    int i, x, y;

    if (!hwnd) { printf( "FAIL: no menu window\n" ); failures++; return; }
    GetWindowRect( hwnd, &wnd );
    hdc = GetWindowDC( hwnd );
    mem = CreateCompatibleDC( hdc );
    bitmap = CreateCompatibleBitmap( hdc, wnd.right - wnd.left, wnd.bottom - wnd.top );
    SelectObject( mem, bitmap );
    BitBlt( mem, 0, 0, wnd.right - wnd.left, wnd.bottom - wnd.top, hdc, 0, 0, SRCCOPY );
    ReleaseDC( hwnd, hdc );

    for (i = 0; i < ARRAYSIZE(items); i++)
    {
        int width = items[i].width ? items[i].width : check_width, height = items[i].height ? items[i].height : check_height;
        int left = 9999, top = 9999, right = -1, bottom = -1, black = 0;
        COLORREF back;

        if (!GetMenuItemRect( 0, menu, i, &r )) { printf( "FAIL: %s: no rectangle\n", items[i].name ); failures++; continue; }
        OffsetRect( &r, -wnd.left, -wnd.top );
        back = GetPixel( mem, (r.left + r.right) / 2, r.top + 2 );
        for (y = r.top; y < r.bottom; y++)
            for (x = r.left; x < r.left + (r.right - r.left) / 3; x++)
                if (near_color( GetPixel( mem, x, y ), DOT ))
                {
                    left = min( left, x ); right = max( right, x + 1 );
                    top = min( top, y ); bottom = max( bottom, y + 1 );
                }
        /* the picture reaches one pixel beyond the disc */
        for (y = top - 1; y < bottom + 1; y++)
            for (x = left - 1; x < right + 1; x++) if (!GetPixel( mem, x, y )) black++;
        printf( "%-24s %dx%d in item %ldx%ld: ", items[i].name, width, height, r.right - r.left, r.bottom - r.top );
        if (right < 0) printf( "no disc" );
        else printf( "disc %d,%d %dx%d", left - (int)r.left, top - (int)r.top, right - left, bottom - top );
        printf( ", %d black pixels, background %06lx\n", black, back );
        if (items[i].want == BLENDED && (right < 0 || black > 2))
        {
            printf( "FAIL: %s: %s\n", items[i].name, right < 0 ? "the disc is missing" : "black where it is transparent" );
            failures++;
        }
    }
    DeleteDC( mem );
    DeleteObject( bitmap );
}

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_TIMER)
    {
        KillTimer( hwnd, wp );
        if (wp == 1) { check_menu(); SetTimer( hwnd, 2, seconds * 1000 + 10, NULL ); }
        else EndMenu();
        return 0;
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

int main( int argc, char **argv )
{
    WNDCLASSW wc = { .lpfnWndProc = proc, .lpszClassName = L"menualpha", .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1) };
    WCHAR text[80];
    int i;

    seconds = argc > 1 ? atoi( argv[1] ) : 0;
    SetProcessDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );
    check_width = GetSystemMetrics( SM_CXMENUCHECK );
    check_height = GetSystemMetrics( SM_CYMENUCHECK );
    printf( "a check mark is %dx%d\n", check_width, check_height );
    RegisterClassW( &wc );
    win = CreateWindowW( L"menualpha", L"Pictures in menus", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 700, 600, 0, 0, 0, 0 );
    SetForegroundWindow( win );

    menu = CreatePopupMenu();
    for (i = 0; i < ARRAYSIZE(items); i++)
    {
        MENUITEMINFOW info = { sizeof(info), MIIM_STRING | MIIM_ID | MIIM_STATE };
        int width = items[i].width ? items[i].width : check_width, height = items[i].height ? items[i].height : check_height;
        HBITMAP bitmap = make_bitmap( width, height, items[i].section, items[i].alpha );

        MultiByteToWideChar( CP_ACP, 0, items[i].name, -1, text, 80 );
        info.dwTypeData = text;
        info.wID = 100 + i;
        info.fState = items[i].state | (items[i].kind == CHECKED ? MFS_CHECKED : 0);
        if (items[i].kind == PICTURE) { info.fMask |= MIIM_BITMAP; info.hbmpItem = bitmap; }
        else
        {
            info.fMask |= MIIM_CHECKMARKS;
            if (items[i].kind == CHECKED) info.hbmpChecked = bitmap; else info.hbmpUnchecked = bitmap;
        }
        InsertMenuItemW( menu, i, TRUE, &info );
    }
    SetTimer( win, 1, 700, NULL );
    TrackPopupMenu( menu, TPM_LEFTALIGN | TPM_TOPALIGN, 160, 160, 0, win, NULL );
    DestroyWindow( win );
    printf( "%d failures\n", failures );
    return failures;
}
