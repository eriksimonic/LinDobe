/* What an etched line (SS_ETCHEDHORZ, SS_ETCHEDVERT) paints when the program makes it larger than its two edges: a
 * program that leaves out the places of its controls when it erases a page relies on the control for its inside
 * (Lightroom Classic's Preferences; patch 0355).
 * x86_64-w64-mingw32-gcc -O2 -o etched.exe etched.c -lcomctl32 -lgdi32 -luser32
 * usage: etched.exe [print]   print: only what was painted, no verdict (for a comparison with Windows) */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

#define W 120
#define H 60
static int failures, asked;

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    static HBRUSH blue, green;
    if (!blue) { blue = CreateSolidBrush( RGB(0,0,255) ); green = CreateSolidBrush( RGB(0,200,0) ); }
    if (msg == WM_ERASEBKGND || msg == WM_PRINTCLIENT) { RECT r = { -50, -50, 2000, 2000 }; FillRect( (HDC)wp, &r, blue ); return 1; }
    if (msg == WM_CTLCOLORSTATIC) { asked++; return (LRESULT)green; }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

static void check( HWND parent, const char *lib, DWORD style, int size, int only_print )
{
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), W, -H, 1, 32 } }; DWORD *bits; HDC dc = CreateCompatibleDC( 0 ); HBITMAP bmp = CreateDIBSection( 0, &bi, 0, (void **)&bits, 0, 0 );
    HWND line = CreateWindowW( L"Static", L"", WS_CHILD | WS_VISIBLE | style, 0, 0, W, H, parent, 0, 0, 0 ); RECT rc; int i, n, count[4] = {0}; LPARAM flags;

    SetWindowPos( line, 0, 0, 0, style == SS_ETCHEDHORZ ? W : size, style == SS_ETCHEDHORZ ? size : H, SWP_NOMOVE | SWP_NOZORDER ); GetClientRect( line, &rc ); SelectObject( dc, bmp );
    for (n = 0; n < 2; n++)
    {
        for (i = 0; i < W * H; i++) bits[i] = 0xff00ff;
        asked = 0; memset( count, 0, sizeof(count) ); flags = n ? PRF_CLIENT | PRF_ERASEBKGND : PRF_CLIENT; SendMessageW( line, n ? WM_PRINT : WM_PRINTCLIENT, (WPARAM)dc, flags ); GdiFlush();
        for (i = 0; i < W * H; i++) if (i % W < rc.right && i / W < rc.bottom)
            count[(bits[i] & 0xffffff) == 0xff00ff ? 0 : (bits[i] & 0xffffff) == 0x00c800 ? 1 : (bits[i] & 0xffffff) == 0x0000ff ? 2 : 3]++;
        printf( "%s %s size %d, inside %ldx%ld, %s: not painted %d, brush of the parent %d, the parent itself %d, other %d, asked for a brush %d times%s\n", lib, style == SS_ETCHEDHORZ ? "horizontal" : "vertical  ", size,
                rc.right, rc.bottom, n ? "WM_PRINT with background" : "WM_PRINTCLIENT", count[0], count[1], count[2], count[3], asked, count[0] && !only_print ? "  WRONG" : "" );
        if (count[0]) failures++;
    }
    DestroyWindow( line ); DeleteDC( dc ); DeleteObject( bmp );
}

int main( int argc, char **argv )
{
    WNDCLASSW wc = { 0, proc, 0, 0, 0, 0, 0, 0, 0, L"etched" }; ACTCTXW act = { sizeof(act) }; ULONG_PTR cookie; WCHAR dir[MAX_PATH], path[MAX_PATH]; FILE *f; HWND parent; int i, v6; static const int sizes[] = { 2, 3, 6, 20 };

    setvbuf( stdout, NULL, _IONBF, 0 ); GetTempPathW( MAX_PATH, dir ); wsprintfW( path, L"%setched.manifest", dir );
    if ((f = _wfopen( path, L"w" )))
    {
        fputs( "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\"><dependency><dependentAssembly><assemblyIdentity type=\"win32\" name=\"Microsoft.Windows.Common-Controls\" version=\"6.0.0.0\" "
               "processorArchitecture=\"*\" publicKeyToken=\"6595b64144ccf1df\" language=\"*\"/></dependentAssembly></dependency></assembly>", f );
        fclose( f );
    }
    act.lpSource = path; RegisterClassW( &wc ); SetProcessDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );
    for (v6 = 0; v6 < 2; v6++)
    {
        if (v6) { ActivateActCtx( CreateActCtxW( &act ), &cookie ); LoadLibraryA( "comctl32.dll" ); InitCommonControls(); }
        parent = CreateWindowW( L"etched", L"etched", WS_POPUP, 50, 50, 200, 200, 0, 0, 0, 0 );
        for (i = 0; i < 4; i++) { check( parent, v6 ? "comctl32" : "user32  ", SS_ETCHEDHORZ, sizes[i], argc > 1 ); check( parent, v6 ? "comctl32" : "user32  ", SS_ETCHEDVERT, sizes[i], argc > 1 ); }
        DestroyWindow( parent );
    }
    printf( "%d failures\n", failures );
    return failures != 0;
}
