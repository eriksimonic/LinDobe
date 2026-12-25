/* A list view that cannot scroll passes WM_MOUSEWHEEL to its parent once and returns 0.
 * x86_64-w64-mingw32-gcc -O2 -o lvwheel.exe lvwheel.c -lcomctl32 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

static int parent_hits;

static LRESULT CALLBACK parent_proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_MOUSEWHEEL) { parent_hits++; return 1; }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

static void check( const char *what, HWND list, int delta, int expect )
{
    int before = parent_hits;
    LRESULT ret = SendMessageW( list, WM_MOUSEWHEEL, MAKEWPARAM( 0, delta ), MAKELPARAM( 10, 10 ) );
    printf( "%-28s ret %d, parent got %d (expected 0, %d)\n", what, (int)ret, parent_hits - before, expect );
}

int main(void)
{
    WNDCLASSW wc = { .lpfnWndProc = parent_proc, .lpszClassName = L"lvwheel" };
    LVCOLUMNW col = { .mask = LVCF_WIDTH, .cx = 100 };
    LVITEMW item = { .mask = LVIF_TEXT, .pszText = (WCHAR *)L"item" };
    HWND parent, list;
    int i;

    InitCommonControls();
    RegisterClassW( &wc );
    parent = CreateWindowW( L"lvwheel", NULL, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 300, 300, 0, 0, 0, 0 );
    list = CreateWindowW( WC_LISTVIEWW, NULL, WS_CHILD | WS_VISIBLE | LVS_REPORT, 0, 0, 200, 200, parent, 0, 0, 0 );
    SendMessageW( list, LVM_INSERTCOLUMNW, 0, (LPARAM)&col );
    SendMessageW( list, LVM_INSERTITEMW, 0, (LPARAM)&item );

    check( "short list", list, -120, 1 );
    check( "same message again", list, -120, 0 );
    check( "third time", list, -120, 1 );
    check( "other direction", list, 120, 1 );
    for (i = 0; i < 100; i++) SendMessageW( list, LVM_INSERTITEMW, 0, (LPARAM)&item );
    check( "list with a scroll bar", list, -120, 0 );
    return 0;
}
