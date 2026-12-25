/* A menu with a submenu, a combo box list and a tooltip that reach outside their window.
 * They must not be cut off at the window's edge (local patch 0908, winewayland; COSMIC clips windows).
 * usage: edgemenu.exe menu|combo|tip SECONDS [TIMES]   (the menu is opened TIMES times, each writes the chosen
 * command to stdout, 0: none)
 * build: x86_64-w64-mingw32-gcc -O2 edgemenu.c -o edgemenu.exe -lgdi32 -lcomctl32 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_TIMER)
    {
        if (wp == 1) { EndMenu(); ExitProcess( 0 ); }
        /* open the submenu (last item) with the keyboard */
        KillTimer( hwnd, wp );
        PostMessageA( hwnd, WM_KEYDOWN, VK_UP, 0 );
        PostMessageA( hwnd, WM_KEYDOWN, VK_RIGHT, 0 );
        return 0;
    }
    return DefWindowProcA( hwnd, msg, wp, lp );
}

int main( int argc, char **argv )
{
    WNDCLASSA wc = { 0, proc, 0, 0, GetModuleHandleA( NULL ), 0, LoadCursorA( 0, (char *)IDC_ARROW ),
                     CreateSolidBrush( RGB(0,0,255) ), 0, "edgemenu" };
    const char *what = argc > 1 ? argv[1] : "menu";
    HWND hwnd;
    POINT pt;
    MSG msg;
    int i;

    InitCommonControls();
    RegisterClassA( &wc );
    hwnd = CreateWindowA( "edgemenu", "edgemenu", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 100, 100, 420, 300,
                          0, 0, wc.hInstance, 0 );
    if (!hwnd) return 1;
    for (i = 0; i < 20; i++)
    {
        while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg );
        Sleep( 50 );
    }
    SetTimer( hwnd, 1, (argc > 2 ? atoi( argv[2] ) : 5) * 1000, NULL );

    if (!strcmp( what, "menu" ))
    {
        HMENU menu = CreatePopupMenu(), sub = CreatePopupMenu();
        char text[32];

        for (i = 1; i <= 14; i++) { sprintf( text, "Menu item number %d", i ); AppendMenuA( menu, 0, i, text ); }
        for (i = 21; i <= 26; i++) { sprintf( text, "Submenu item %d", i ); AppendMenuA( sub, 0, i, text ); }
        AppendMenuA( menu, MF_POPUP, (UINT_PTR)sub, "Submenu" );
        pt.x = 330; pt.y = 200;
        ClientToScreen( hwnd, &pt );
        SetForegroundWindow( hwnd );
        for (i = argc > 3 ? atoi( argv[3] ) : 1; i > 0; i--)
        {
            SetTimer( hwnd, 2, 400, NULL );
            printf( "%d\n", (int)TrackPopupMenu( menu, TPM_RETURNCMD, pt.x, pt.y, 0, hwnd, NULL ) );
            fflush( stdout );
            /* a click outside the menu stays in the queue */
            while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg );
        }
        return 0;
    }
    else if (!strcmp( what, "combo" ))
    {
        HWND combo = CreateWindowA( "COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST, 150, 210, 240, 300, hwnd, 0, 0, 0 );
        for (i = 0; i < 12; i++) SendMessageA( combo, CB_ADDSTRING, 0, (LPARAM)"Entry of the list" );
        SendMessageA( combo, CB_SHOWDROPDOWN, TRUE, 0 );
    }
    else
    {
        HWND tip = CreateWindowExA( WS_EX_TOPMOST, TOOLTIPS_CLASSA, "", WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                                    0, 0, 0, 0, hwnd, 0, 0, 0 );
        TTTOOLINFOA ti = { TTTOOLINFOA_V1_SIZE, TTF_TRACK | TTF_ABSOLUTE, hwnd, 1 };
        ti.lpszText = (char *)"A tooltip that is longer than the space that is left in its window";
        SendMessageA( tip, TTM_ADDTOOLA, 0, (LPARAM)&ti );
        pt.x = 250; pt.y = 200;
        ClientToScreen( hwnd, &pt );
        SendMessageA( tip, TTM_TRACKPOSITION, 0, MAKELPARAM( pt.x, pt.y ) );
        SendMessageA( tip, TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti );
    }
    while (GetMessageA( &msg, 0, 0, 0 ) > 0) { TranslateMessage( &msg ); DispatchMessageA( &msg ); }
    return 0;
}
