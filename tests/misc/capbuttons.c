/* The buttons in a title bar that Wine draws itself (LinDobe sets "Decorated" to N): with the modern look their signs have
 * the colour of the title's text, so they can be seen in light and dark palettes and are dimmed in an inactive window
 * (patch 0353). A pressed button gets a shade between the title bar and its text, close is red with a white sign.
 * With the classic look the colours are only listed. Sets the system colours of the session for a moment.
 * x86_64-w64-mingw32-gcc -O2 -Wall -o capbuttons.exe capbuttons.c -lgdi32 -luser32 -ladvapi32
 * usage: capbuttons.exe [SECONDS]   SECONDS: how long each palette stays for a look. The exit code is the number of failures. */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static const int ids[] = { COLOR_ACTIVECAPTION, COLOR_GRADIENTACTIVECAPTION, COLOR_CAPTIONTEXT,
                           COLOR_INACTIVECAPTION, COLOR_GRADIENTINACTIVECAPTION, COLOR_INACTIVECAPTIONTEXT };
static const struct { const char *name; COLORREF bar, text, inactive_bar, inactive_text; } palettes[] =
{
    { "light", RGB(243,243,243), RGB(0,0,0),       RGB(243,243,243), RGB(140,140,140) },
    { "dark",  RGB(45,45,45),    RGB(225,225,225), RGB(32,32,32),    RGB(130,130,130) },
    { "blue",  RGB(0,0,128),     RGB(255,255,255), RGB(128,128,128), RGB(212,208,200) },
};
static const struct { const char *name; int hit; } buttons[] =
    { { "minimize", HTMINBUTTON }, { "maximize", HTMAXBUTTON }, { "close", HTCLOSE } };

static HWND win;
static int failures, seconds;
static BOOL modern;

static void check( BOOL ok, const char *palette, const char *state, const char *button, COLORREF back, COLORREF sign )
{
    printf( "%s %s, %s, %s: %02x%02x%02x on %02x%02x%02x\n", !modern ? "    " : ok ? "ok  " : "FAIL", palette, state, button,
            GetRValue(sign), GetGValue(sign), GetBValue(sign), GetRValue(back), GetGValue(back), GetBValue(back) );
    if (modern && !ok) failures++;
}

/* where a button is on the screen, from the answers to WM_NCHITTEST: first along the title bar, then up and down */
static RECT find_button( int hit )
{
    RECT outer, ret = { 0 };
    int x, y;

    GetWindowRect( win, &outer );
    y = outer.top + GetSystemMetrics( SM_CYSIZEFRAME ) + GetSystemMetrics( SM_CXPADDEDBORDER ) + GetSystemMetrics( SM_CYCAPTION ) / 2;
    for (x = outer.right; x > outer.left; x--)
        if (SendMessageA( win, WM_NCHITTEST, 0, MAKELPARAM( x, y )) == hit)
        {
            if (!ret.right) ret.right = x + 1;
            ret.left = x;
        }
    x = (ret.left + ret.right) / 2;
    for (y = outer.top; y < outer.top + 3 * GetSystemMetrics( SM_CYCAPTION ); y++)
        if (SendMessageA( win, WM_NCHITTEST, 0, MAKELPARAM( x, y )) == hit)
        {
            if (!ret.top) ret.top = y;
            ret.bottom = y + 1;
        }
    return ret;
}

/* the most frequent colours in the middle of a button: what is behind the sign, and the sign. A pressed button is smaller
 * than the area that takes clicks, so the title bar can be there too: then 'wanted' counts if it is there at all */
static void read_button( RECT rect, COLORREF wanted, COLORREF *back, COLORREF *sign )
{
    int counts[64], count = 0, first = -1, second = -1, x, y, i, half = (rect.bottom - rect.top) / 5;
    int center_x = (rect.left + rect.right) / 2, center_y = (rect.top + rect.bottom) / 2;
    COLORREF seen[64];
    HDC hdc = GetWindowDC( win );
    RECT outer;

    GetWindowRect( win, &outer );
    for (y = center_y - half - outer.top; y <= center_y + half - outer.top; y++)
        for (x = center_x - half - outer.left; x <= center_x + half - outer.left; x++)
        {
            COLORREF pixel = GetPixel( hdc, x, y );
            for (i = 0; i < count && seen[i] != pixel; i++) ;
            if (i == count && count < ARRAYSIZE(seen)) { seen[count] = pixel; counts[count++] = 0; }
            if (i < count) counts[i]++;
        }
    for (i = 0; i < count; i++) if (first < 0 || counts[i] > counts[first]) first = i;
    for (i = 0; i < count; i++) if (i != first && (second < 0 || counts[i] > counts[second])) second = i;
    for (i = 0; i < count; i++) if (i != first && seen[i] == wanted) second = i;
    *back = seen[first];
    *sign = second < 0 ? seen[first] : seen[second];
    ReleaseDC( win, hdc );
}

static int brightness( COLORREF c ) { return (GetRValue(c) * 299 + GetGValue(c) * 587 + GetBValue(c) * 114) / 1000; }

struct press { RECT rect; COLORREF wanted, back, sign; };

static DWORD WINAPI release_thread( void *arg )  /* DefWindowProc waits in its own loop while the button is down */
{
    struct press *press = arg;
    Sleep( 150 + seconds * 1000 );
    read_button( press->rect, press->wanted, &press->back, &press->sign );
    PostMessageA( win, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 200, 200 ));  /* away from it, so nothing happens */
    PostMessageA( win, WM_LBUTTONUP, 0, MAKELPARAM( 200, 200 ));
    return 0;
}

static BOOL near_color( COLORREF a, COLORREF b )
{
    return abs( GetRValue(a) - GetRValue(b) ) < 3 && abs( GetGValue(a) - GetGValue(b) ) < 3 && abs( GetBValue(a) - GetBValue(b) ) < 3;
}

static void drain_messages( DWORD time )
{
    DWORD end = GetTickCount() + time;
    MSG msg;

    for (; GetTickCount() < end; Sleep( 5 ))
        while (PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageA( &msg );
}

int main( int argc, char **argv )
{
    WNDCLASSA wc = { 0, DefWindowProcA, 0, 0, GetModuleHandleA( NULL ), 0, LoadCursorA( 0, (char *)IDC_ARROW ),
                     (HBRUSH)(COLOR_WINDOW + 1), 0, "capbuttons" };
    int i, j, active;
    COLORREF old[ARRAYSIZE(ids)], back, sign;
    char value[8] = "";
    DWORD size = sizeof(value);

    RegGetValueA( HKEY_CURRENT_USER, "Software\\Wine\\LinDobe", "ModernLook", RRF_RT_REG_SZ, NULL, value, &size );
    modern = value[0] == 'Y' || value[0] == 'y';
    seconds = argc > 1 ? atoi( argv[1] ) : 0;
    printf( "%s look\n", modern ? "modern" : "classic" );
    for (i = 0; i < ARRAYSIZE(ids); i++) old[i] = GetSysColor( ids[i] );
    RegisterClassA( &wc );
    for (i = 0; i < ARRAYSIZE(palettes); i++)
    {
        const COLORREF colors[] = { palettes[i].bar, palettes[i].bar, palettes[i].text,
                                    palettes[i].inactive_bar, palettes[i].inactive_bar, palettes[i].inactive_text };

        SetSysColors( ARRAYSIZE(ids), ids, colors );
        win = CreateWindowA( "capbuttons", "Buttons in the title bar", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 640, 400, 0, 0,
                             wc.hInstance, 0 );
        SetForegroundWindow( win );
        drain_messages( 300 + seconds * 1000 );

        for (active = 1; active >= 0; active--)
        {
            COLORREF bar = active ? palettes[i].bar : palettes[i].inactive_bar;
            COLORREF text = active ? palettes[i].text : palettes[i].inactive_text;

            SendMessageA( win, WM_NCACTIVATE, active, 0 );
            for (j = 0; j < ARRAYSIZE(buttons); j++)
            {
                read_button( find_button( buttons[j].hit ), CLR_INVALID, &back, &sign );
                check( back == bar && sign == text, palettes[i].name, active ? "active" : "inactive", buttons[j].name, back, sign );
            }
        }
        SendMessageA( win, WM_NCACTIVATE, TRUE, 0 );
        for (j = 0; modern && j < ARRAYSIZE(buttons); j++)
        {
            struct press press = { find_button( buttons[j].hit ),
                                   buttons[j].hit == HTCLOSE ? RGB(255,255,255) : palettes[i].text };
            RECT rect = press.rect;
            HANDLE thread;

            drain_messages( 100 );  /* a mouse message that is still waiting would end the press */
            thread = CreateThread( NULL, 0, release_thread, &press, 0, NULL );
            SendMessageA( win, WM_NCLBUTTONDOWN, buttons[j].hit,
                          MAKELPARAM( (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2 ));
            WaitForSingleObject( thread, 5000 );
            CloseHandle( thread );
            check( buttons[j].hit == HTCLOSE ? near_color( press.back, RGB(196,43,28) ) && press.sign == RGB(255,255,255)
                                             : press.back != palettes[i].bar && press.sign == palettes[i].text &&
                                               abs( brightness( press.back ) - brightness( press.sign )) > 100,
                   palettes[i].name, "pressed", buttons[j].name, press.back, press.sign );
        }
        DestroyWindow( win );
    }
    SetSysColors( ARRAYSIZE(ids), ids, old );
    printf( "%d failures\n", failures );
    return failures;
}
