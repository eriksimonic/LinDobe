/* A popup menu whose items the program draws itself, with check marks and submenu arrows of its own, as Photoshop does:
 * DrawFrameControl into a black and white bitmap, copied with SRCAND; then the arrow's place is taken out of the clip
 * region, so that the system adds no second one. On a dark menu these marks have to get the colour of the item's text;
 * everything else has to stay as the program drew it (patch 0349, win32u).
 * usage: ownmarks.exe [dark|light] [SECONDS]   SECONDS: how long the menu stays open for a look (default: closes at once)
 * The exit code is the number of failures. While the menu is open, xshape.py DISPLAY lists the shape of its X window: with
 * the modern look it has round corners, so more than one rectangle (patch 0350, winex11).
 * build: x86_64-w64-mingw32-gcc -O2 -Wall ownmarks.c -o ownmarks.exe -lgdi32 -luser32 -ladvapi32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OWN_CHECK   1   /* draws its own check mark */
#define OWN_ARROW   2   /* draws its own arrow */
#define CLIP_OUT    4   /* takes the arrow's place out of the clip region */
#define LIGHT       8   /* light background of its own */
#define TEXT_END   16   /* something else reaches into the marks' places */
#define BLACK_BACK 32   /* black background of its own */

enum mark { NONE, COLORED, BLACK, SYSTEM };  /* no mark, the program's in the text's colour, in black, the system's */
static const char * const mark_names[] = { "none", "text colour", "black", "the system's" };

static const struct
{
    const char *name;
    UINT flags, draw;
    struct { enum mark check, arrow; } dark, light, modern;  /* modern: where the modern look differs in both */
}
items[] =
{
    { "own arrow, clipped out",       MF_POPUP,             OWN_ARROW | CLIP_OUT,             { NONE, COLORED },    { NONE, BLACK } },
    { "highlighted",                  MF_POPUP | MF_HILITE, OWN_ARROW | CLIP_OUT | OWN_CHECK, { COLORED, COLORED }, { BLACK, BLACK } },
    { "greyed out, no submenu",       MF_GRAYED,            OWN_ARROW | CLIP_OUT | OWN_CHECK, { COLORED, COLORED }, { BLACK, BLACK } },
    { "no submenu, nothing clipped",  0,                    OWN_ARROW,                        { NONE, COLORED },    { NONE, BLACK } },
    { "own check mark",               MF_CHECKED,           OWN_CHECK,                        { COLORED, NONE },    { BLACK, NONE } },
    { "light item of its own",        MF_POPUP,             OWN_ARROW | CLIP_OUT | OWN_CHECK | LIGHT, { BLACK, BLACK }, { BLACK, BLACK } },
    { "something beside the marks",   MF_POPUP,             OWN_ARROW | CLIP_OUT | OWN_CHECK | TEXT_END,
                                                                            { BLACK, BLACK }, { BLACK, BLACK }, { BLACK, SYSTEM } },
    { "black item of its own",        0,                    BLACK_BACK,                       { NONE, NONE },       { NONE, NONE } },
    { "no marks",                     0,                    0,                                { NONE, NONE },       { NONE, NONE } },
    { "arrow left to the system",     MF_POPUP,             OWN_CHECK,                        { COLORED, SYSTEM },  { BLACK, SYSTEM } },
};

static int failures, modern, seconds;
static int check_size, arrow_size;   /* black pixels in DrawFrameControl's marks */
static BOOL dark;
static HMENU menu;
static RECT drawn[ARRAYSIZE(items)];  /* in the menu's client area */

static BOOL is_modern(void)
{
    char value[8] = "";
    DWORD size = sizeof(value);
    BOOL flat = FALSE;

    RegGetValueA( HKEY_CURRENT_USER, "Software\\Wine\\LinDobe", "ModernLook", RRF_RT_REG_SZ, NULL, value, &size );
    SystemParametersInfoA( SPI_GETFLATMENU, 0, &flat, 0 );
    return value[0] == 'Y' && flat;
}

static COLORREF item_back( int i, UINT state )
{
    if (items[i].draw & LIGHT) return RGB(240,240,240);
    if (items[i].draw & BLACK_BACK) return RGB(0,0,0);
    return GetSysColor( state & ODS_SELECTED ? COLOR_HIGHLIGHT : COLOR_MENU );
}

static COLORREF item_text( UINT state )
{
    return GetSysColor( state & ODS_GRAYED ? COLOR_GRAYTEXT : state & ODS_SELECTED ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT );
}

/* returns the number of black pixels */
static int draw_mark( HDC hdc, int x, int y, int size, UINT type )
{
    HDC mem = CreateCompatibleDC( hdc );
    HBITMAP bitmap = CreateBitmap( size, size, 1, 1, NULL ), prev = SelectObject( mem, bitmap );
    RECT box = { 0, 0, size, size };
    int i, count = 0;

    DrawFrameControl( mem, &box, DFC_MENU, type );
    for (i = 0; i < size * size; i++) if (!GetPixel( mem, i % size, i / size )) count++;
    SetTextColor( hdc, RGB(0,0,0) );
    SetBkColor( hdc, RGB(255,255,255) );
    BitBlt( hdc, x, y, size, size, mem, 0, 0, SRCAND );
    SelectObject( mem, prev );
    DeleteObject( bitmap );
    DeleteDC( mem );
    return count;
}

static void draw_item( const DRAWITEMSTRUCT *dis )
{
    int i = dis->itemData, size = GetSystemMetrics( SM_CXMENUCHECK );
    HBRUSH brush = CreateSolidBrush( item_back( i, dis->itemState ));
    RECT rect = dis->rcItem;
    int y = (rect.top + rect.bottom - size) / 2;

    drawn[i] = rect;
    FillRect( dis->hDC, &rect, brush );
    DeleteObject( brush );
    SetBkMode( dis->hDC, TRANSPARENT );
    SetTextColor( dis->hDC, items[i].draw & LIGHT ? RGB(0,0,0) : item_text( dis->itemState ));
    TextOutA( dis->hDC, rect.left + size + 2, rect.top + 2, items[i].name, strlen( items[i].name ));
    if (items[i].draw & OWN_CHECK) check_size = draw_mark( dis->hDC, rect.left, y, size, DFCS_MENUCHECK );
    if (items[i].draw & OWN_ARROW) arrow_size = draw_mark( dis->hDC, rect.right - size, y, size, DFCS_MENUARROW );
    if (items[i].draw & TEXT_END)
    {
        SetPixel( dis->hDC, rect.left + 1, rect.top + 3, RGB(90,120,150) );
        SetPixel( dis->hDC, rect.right - 2, rect.top + 3, RGB(90,120,150) );
    }
    if (items[i].draw & CLIP_OUT) ExcludeClipRect( dis->hDC, rect.right - size, y, rect.right, y + size );
}

static enum mark find_mark( HDC dc, int left, const RECT *item, COLORREF back, COLORREF text, int own_size )
{
    int x, y, black = 0, colored = 0, size = GetSystemMetrics( SM_CXMENUCHECK );

    for (y = item->top; y < item->bottom; y++)
    {
        for (x = left; x < left + size; x++)
        {
            COLORREF pixel = GetPixel( dc, x, y );
            if (pixel == back) continue;
            if (pixel == RGB(0,0,0)) black++;
            else if (pixel == text) colored++;
        }
    }
    if (!black && !colored) return NONE;
    if (black == own_size && !colored) return BLACK;
    if (colored == own_size && !black) return COLORED;
    return SYSTEM;
}

static void check_items(void)
{
    HWND hwnd = FindWindowA( "#32768", NULL );
    int i;
    HDC dc;

    if (!hwnd) { printf( "FAIL: no menu window\n" ); failures++; return; }
    dc = GetDC( hwnd );
    for (i = 0; i < ARRAYSIZE(items); i++)
    {
        UINT state = (items[i].flags & MF_GRAYED ? ODS_GRAYED : 0) | (items[i].flags & MF_HILITE ? ODS_SELECTED : 0);
        COLORREF back = item_back( i, state ), text = item_text( state );
        enum mark check, arrow, want_check, want_arrow;
        BOOL ok;

        want_check = dark ? items[i].dark.check : items[i].light.check;
        want_arrow = dark ? items[i].dark.arrow : items[i].light.arrow;
        if (modern && (items[i].modern.check || items[i].modern.arrow))
        {
            want_check = items[i].modern.check;
            want_arrow = items[i].modern.arrow;
        }
        check = find_mark( dc, drawn[i].left, &drawn[i], back, text, check_size );
        arrow = find_mark( dc, drawn[i].right - GetSystemMetrics( SM_CXMENUCHECK ), &drawn[i], back, text, arrow_size );
        ok = check == want_check && arrow == want_arrow;
        if (!ok) failures++;
        printf( "%s: %-28s check mark: %s, arrow: %s", ok ? "ok  " : "FAIL", items[i].name, mark_names[check], mark_names[arrow] );
        if (!ok) printf( ", expected: %s, %s", mark_names[want_check], mark_names[want_arrow] );
        printf( "\n" );
    }
    ReleaseDC( hwnd, dc );
}

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    switch (msg)
    {
    case WM_MEASUREITEM:
        ((MEASUREITEMSTRUCT *)lp)->itemWidth = 260;
        ((MEASUREITEMSTRUCT *)lp)->itemHeight = GetSystemMetrics( SM_CYMENUCHECK ) + 6;
        return TRUE;
    case WM_DRAWITEM:
        draw_item( (DRAWITEMSTRUCT *)lp );
        return TRUE;
    case WM_TIMER:
        KillTimer( hwnd, wp );
        if (wp == 1)
        {
            /* the second item gets highlighted */
            PostMessageA( hwnd, WM_KEYDOWN, VK_DOWN, 0 );
            PostMessageA( hwnd, WM_KEYDOWN, VK_DOWN, 0 );
            SetTimer( hwnd, 2, 300, NULL );
        }
        else if (wp == 2)
        {
            check_items();
            SetTimer( hwnd, 3, seconds * 1000 + 1, NULL );
        }
        else EndMenu();
        return 0;
    }
    return DefWindowProcA( hwnd, msg, wp, lp );
}

int main( int argc, char **argv )
{
    static const INT ids[] = { COLOR_MENU, COLOR_MENUTEXT, COLOR_HIGHLIGHT, COLOR_HIGHLIGHTTEXT, COLOR_GRAYTEXT };
    static const COLORREF dark_colors[] = { RGB(45,45,45), RGB(240,240,240), RGB(38,112,187), RGB(255,255,255), RGB(128,128,128) };
    static const COLORREF light_colors[] = { RGB(249,249,249), RGB(0,0,0), RGB(144,200,246), RGB(0,0,0), RGB(131,131,131) };
    WNDCLASSA wc = { 0, proc, 0, 0, GetModuleHandleA( NULL ), 0, LoadCursorA( 0, (char *)IDC_ARROW ),
                     (HBRUSH)(COLOR_WINDOW + 1), 0, "ownmarks" };
    COLORREF old[ARRAYSIZE(ids)];
    HMENU sub = CreatePopupMenu();
    HWND hwnd;
    int i;

    dark = argc < 2 || strcmp( argv[1], "light" );
    seconds = argc > 2 ? atoi( argv[2] ) : 0;
    modern = is_modern();
    for (i = 0; i < ARRAYSIZE(ids); i++) old[i] = GetSysColor( ids[i] );
    SetSysColors( ARRAYSIZE(ids), ids, dark ? dark_colors : light_colors );
    RegisterClassA( &wc );
    hwnd = CreateWindowA( "ownmarks", "ownmarks", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 600, 480, 0, 0, wc.hInstance, 0 );
    AppendMenuA( sub, MF_STRING, 100, "Entry" );
    menu = CreatePopupMenu();
    for (i = 0; i < ARRAYSIZE(items); i++)
        AppendMenuA( menu, MF_OWNERDRAW | (items[i].flags & ~MF_HILITE),
                     items[i].flags & MF_POPUP ? (UINT_PTR)sub : i + 1, (char *)(INT_PTR)i );
    SetForegroundWindow( hwnd );
    SetTimer( hwnd, 1, 700, NULL );
    printf( "%s menu, %s look\n", dark ? "dark" : "light", modern ? "modern" : "classic" );
    TrackPopupMenu( menu, TPM_RETURNCMD, 160, 160, 0, hwnd, NULL );
    SetSysColors( ARRAYSIZE(ids), ids, old );
    printf( "%d failures\n", failures );
    return failures;
}
