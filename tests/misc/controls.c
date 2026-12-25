/* The common controls in one window, for screenshots of a light and a dark palette (local patches 0913, 0916 to 0918).
 * Also checks that a scroll bar keeps the direction it was created with when its style changes, as on Windows:
 * Lightroom Classic clears SBS_VERT. Prints FAIL lines and a count.
 * x86_64-w64-mingw32-gcc -O2 -o controls.exe controls.c -lcomctl32 -lgdi32 -luser32
 * usage: controls.exe [SECONDS] */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>

static HWND win;
static HFONT font;
static int vscroll, hscroll;

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_VSCROLL) vscroll++;
    if (msg == WM_HSCROLL) hscroll++;
    if (msg == WM_DESTROY) PostQuitMessage( 0 );
    return DefWindowProcW( hwnd, msg, wp, lp );
}

static HWND add( const WCHAR *class, const WCHAR *text, DWORD style, DWORD ex, int x, int y, int w, int h )
{
    HWND ret = CreateWindowExW( ex, class, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, win, 0, 0, 0 );
    SendMessageW( ret, WM_SETFONT, (WPARAM)font, 0 );
    return ret;
}

static HWND add_combo( DWORD style, int x, int y, int w )
{
    HWND ret = add( WC_COMBOBOXW, L"", style | WS_VSCROLL, 0, x, y, w, 200 );
    SendMessageW( ret, CB_ADDSTRING, 0, (LPARAM)L"First choice" );
    SendMessageW( ret, CB_ADDSTRING, 0, (LPARAM)L"Second choice" );
    SendMessageW( ret, CB_SETCURSEL, 0, 0 );
    return ret;
}

int main( int argc, char **argv )
{
    static WCHAR lines[] = L"one\r\ntwo\r\nthree\r\nfour\r\nfive\r\nsix\r\nseven\r\neight";
    INITCOMMONCONTROLSEX icc = { sizeof(icc), 0xffff };
    WNDCLASSW wc = { .lpfnWndProc = proc, .lpszClassName = L"controls", .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1) };
    WCHAR dir[MAX_PATH], path[MAX_PATH];
    HWND bar, list, tree, tab, wnd, focus;
    ACTCTXW act = { sizeof(act) };
    ULONG_PTR cookie;
    int i, failures = 0;
    MSG msg;
    FILE *f;

    GetTempPathW( MAX_PATH, dir );
    wsprintfW( path, L"%scontrols.manifest", dir );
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

    font = CreateFontW( -15, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe UI" );
    wc.hCursor = LoadCursorW( 0, (WCHAR *)IDC_ARROW );
    RegisterClassW( &wc );
    win = CreateWindowW( L"controls", L"Controls", WS_OVERLAPPEDWINDOW, 40, 40, 900, 600, 0, 0, 0, 0 );

    add( WC_BUTTONW, L"Button", 0, 0, 20, 20, 120, 34 );
    add( WC_BUTTONW, L"Default", BS_DEFPUSHBUTTON, 0, 150, 20, 120, 34 );
    add( WC_BUTTONW, L"Disabled", WS_DISABLED, 0, 280, 20, 120, 34 );
    focus = add_combo( CBS_DROPDOWNLIST, 20, 70, 180 );
    add_combo( CBS_DROPDOWNLIST, 210, 70, 180 );
    add_combo( CBS_DROPDOWNLIST | WS_DISABLED, 20, 110, 180 );
    add_combo( CBS_DROPDOWN, 210, 110, 180 );
    add( WC_EDITW, L"Edit", ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 20, 150, 180, 28 );
    add( WC_EDITW, L"Disabled", WS_DISABLED, WS_EX_CLIENTEDGE, 210, 150, 180, 28 );
    add( WC_EDITW, lines, ES_MULTILINE | WS_VSCROLL, WS_EX_CLIENTEDGE, 20, 190, 180, 100 );
    add( WC_BUTTONW, L"Group", BS_GROUPBOX, WS_EX_TRANSPARENT, 210, 185, 180, 105 );
    wnd = add( WC_BUTTONW, L"Check box", BS_AUTOCHECKBOX, 0, 225, 205, 150, 22 );
    SendMessageW( wnd, BM_SETCHECK, BST_CHECKED, 0 );
    add( WC_BUTTONW, L"Check box 2", BS_AUTOCHECKBOX, 0, 225, 230, 150, 22 );
    wnd = add( WC_BUTTONW, L"Radio button", BS_AUTORADIOBUTTON, 0, 225, 257, 150, 22 );
    SendMessageW( wnd, BM_SETCHECK, BST_CHECKED, 0 );
    wnd = add( TRACKBAR_CLASSW, L"", 0, 0, 20, 300, 180, 30 );
    SendMessageW( wnd, TBM_SETPOS, TRUE, 40 );
    wnd = add( PROGRESS_CLASSW, L"", 0, 0, 210, 305, 180, 18 );
    SendMessageW( wnd, PBM_SETPOS, 60, 0 );
    wnd = add( WC_EDITW, L"5", 0, WS_EX_CLIENTEDGE, 20, 340, 80, 28 );
    add( UPDOWN_CLASSW, L"", UDS_ALIGNRIGHT | UDS_AUTOBUDDY, 0, 0, 0, 0, 0 );
    add( WC_SCROLLBARW, L"", SBS_HORZ, 0, 120, 345, 270, 18 );

    list = add( WC_LISTVIEWW, L"", LVS_REPORT, WS_EX_CLIENTEDGE, 420, 20, 240, 160 );
    SendMessageW( list, LVM_SETEXTENDEDLISTVIEWSTYLE, LVS_EX_CHECKBOXES, LVS_EX_CHECKBOXES );
    for (i = 0; i < 2; i++)
    {
        LVCOLUMNW col = { LVCF_WIDTH | LVCF_TEXT, 0, 105, i ? (WCHAR *)L"Size" : (WCHAR *)L"Name" };
        SendMessageW( list, LVM_INSERTCOLUMNW, i, (LPARAM)&col );
    }
    for (i = 0; i < 12; i++)
    {
        LVITEMW item = { LVIF_TEXT, i, 0, 0, 0, (WCHAR *)L"Item" };
        SendMessageW( list, LVM_INSERTITEMW, 0, (LPARAM)&item );
    }
    tree = add( WC_TREEVIEWW, L"", TVS_HASBUTTONS | TVS_LINESATROOT, WS_EX_CLIENTEDGE, 420, 190, 240, 120 );
    for (i = 0; i < 3; i++)
    {
        TVINSERTSTRUCTW ins = { TVI_ROOT, TVI_LAST };
        ins.item.mask = TVIF_TEXT;
        ins.item.pszText = (WCHAR *)L"Branch";
        ins.hParent = (HTREEITEM)SendMessageW( tree, TVM_INSERTITEMW, 0, (LPARAM)&ins );
        ins.item.pszText = (WCHAR *)L"Leaf";
        SendMessageW( tree, TVM_INSERTITEMW, 0, (LPARAM)&ins );
        if (!i) SendMessageW( tree, TVM_EXPAND, TVE_EXPAND, (LPARAM)ins.hParent );
    }
    tab = add( WC_TABCONTROLW, L"", 0, 0, 420, 325, 240, 80 );
    for (i = 0; i < 3; i++)
    {
        TCITEMW item = { TCIF_TEXT, 0, 0, (WCHAR *)L"Tab" };
        SendMessageW( tab, TCM_INSERTITEMW, i, (LPARAM)&item );
    }

    bar = add( WC_SCROLLBARW, L"", SBS_VERT, 0, 690, 20, 24, 380 );
    SetScrollRange( bar, SB_CTL, 0, 100, FALSE );
    SetWindowLongW( bar, GWL_STYLE, GetWindowLongW( bar, GWL_STYLE ) & ~SBS_VERT );
    wnd = add( WC_SCROLLBARW, L"", SBS_VERT | WS_DISABLED, 0, 730, 20, 24, 380 );

    ShowWindow( win, SW_SHOW );
    SetFocus( focus );
    UpdateWindow( win );

    SendMessageW( bar, WM_KEYDOWN, VK_DOWN, 0 );
    if (vscroll != 1 || hscroll) { printf( "FAIL: the bar sent %d WM_VSCROLL and %d WM_HSCROLL\n", vscroll, hscroll ); failures++; }
    {
        SCROLLBARINFO info = { sizeof(info) };
        GetScrollBarInfo( bar, OBJID_CLIENT, &info );
        if (info.dxyLineButton > 40 || info.xyThumbBottom <= info.xyThumbTop)
        {
            printf( "FAIL: arrow size %d, thumb %d to %d\n", info.dxyLineButton, info.xyThumbTop, info.xyThumbBottom );
            failures++;
        }
    }
    printf( "%d failures\n", failures );
    fflush( stdout );
    SetTimer( win, 1, 1000 * (argc > 1 ? atoi( argv[1] ) : 0) + 1, NULL );
    while (GetMessageW( &msg, 0, 0, 0 ) > 0)
    {
        if (msg.message == WM_TIMER && msg.hwnd == win && msg.wParam == 1) break;
        TranslateMessage( &msg );
        DispatchMessageW( &msg );
    }
    return failures;
}
