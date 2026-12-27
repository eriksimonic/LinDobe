/* What a group box paints: the frame, its title and the small margin around the title. A program that erases the inside
 * of its group boxes itself leaves the title and its margin to the control (Lightroom Classic's Preferences); what the
 * control doesn't paint there keeps the picture of the page shown before (patch 0354).
 * x86_64-w64-mingw32-gcc -O2 -o groupbox.exe groupbox.c -lcomctl32 -lgdi32 -luser32
 * usage: groupbox.exe [print]   print: only the places, no verdict (for a comparison with Windows) */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

#define BLUE  RGB(0,0,255)      /* what the parent draws behind its controls */
#define GREEN RGB(0,200,0)      /* what the parent gives a title as background (WM_CTLCOLORSTATIC) */
#define NONE  RGB(255,0,255)    /* nothing was drawn */
#define W 400
#define H 90

static int failures, only_print;
static HRESULT (WINAPI *pSetWindowTheme)( HWND, const WCHAR *, const WCHAR * );

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    static HBRUSH blue, green;
    if (!blue) { blue = CreateSolidBrush( BLUE ); green = CreateSolidBrush( GREEN ); }
    if (msg == WM_ERASEBKGND || msg == WM_PRINTCLIENT) { RECT r = { -50, -50, 2000, 2000 }; FillRect( (HDC)wp, &r, blue ); return 1; }
    if (msg == WM_CTLCOLORSTATIC) { SetTextColor( (HDC)wp, RGB(255,0,0) ); SetBkColor( (HDC)wp, GREEN ); return (LRESULT)green; }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

static void add( RECT *r, int x, int y )
{
    if (r->left > x) r->left = x;
    if (r->top > y) r->top = y;
    if (r->right < x + 1) r->right = x + 1;
    if (r->bottom < y + 1) r->bottom = y + 1;
}

static void check( HWND parent, BOOL themed, const char *face, int size, DWORD align, const char *text )
{
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), W, -H, 1, 32 } }; DWORD *bits; HDC dc = CreateCompatibleDC( 0 ); HBITMAP bmp = CreateDIBSection( 0, &bi, 0, (void **)&bits, 0, 0 );
    HFONT font = CreateFontA( -size, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, face ); TEXTMETRICA tm; SIZE s;
    HWND box = CreateWindowA( "Button", text, WS_CHILD | WS_VISIBLE | BS_GROUPBOX | align, 0, 0, W, H, parent, 0, 0, 0 ); int x, y, dpi = GetDpiForWindow( box ), row, missing = 0, side = MulDiv( 7, dpi, 96 );
    RECT back = { 9999, 9999, 0, 0 }, letters = back, own; char gap[100] = "";

    if (!themed) pSetWindowTheme( box, L" ", L" " );
    SendMessageA( box, WM_SETFONT, (WPARAM)font, 0 ); SelectObject( dc, bmp ); SelectObject( dc, font ); GetTextMetricsA( dc, &tm ); GetTextExtentPoint32A( dc, text, strlen( text ), &s );
    for (x = 0; x < W * H; x++) bits[x] = 0xff00ff;
    SendMessageA( box, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT ); GdiFlush();
#define PIX(x,y) (bits[(y) * W + (x)] & 0xffffff)
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) if (PIX(x,y) == 0x00c800) add( &back, x, y );
    for (y = back.top; y < back.bottom; y++) for (x = back.left; x < back.right; x++) if (PIX(x,y) != 0x00c800 && PIX(x,y) != 0xff00ff) add( &letters, x, y );
    row = tm.tmHeight / 2 - 1; while (row < H - 1 && (PIX(3,row) == 0xff00ff || PIX(3,row) == 0x0000ff)) row++;     /* the frame's upper line */
    for (x = 3, y = 0; x < W && strlen( gap ) < 80; x++) { BOOL line = PIX(x,row) == PIX(3,row); if (line == y) { sprintf( gap + strlen( gap ), " %d", x ); y = !y; } }
    /* the title and its margin: 2 pixels on both sides, 2 rows below */
    own.left = align == BS_RIGHT ? W - side - s.cx - 4 : align == BS_CENTER ? (W - s.cx) / 2 - 2 : side; if (!themed && align == BS_RIGHT) own.left += 2; own.right = own.left + s.cx + 4; own.top = 0; own.bottom = tm.tmHeight + 2;
    for (y = own.top; y < own.bottom; y++) for (x = own.left; x < own.right; x++) if (PIX(x,y) == 0xff00ff) missing++;
    printf( "%s dpi %d %s %d %s '%s': text %ldx%ld, background %ld,%ld-%ld,%ld, letters %ld,%ld-%ld,%ld, upper line in row %d changes at%s; %d pixels missing of %ld,%ld-%ld,%ld%s\n", themed ? "theme  " : "classic",
            dpi, face, size, align == BS_RIGHT ? "right" : align == BS_CENTER ? "centre" : "left", text, s.cx, tm.tmHeight, back.left, back.top, back.right, back.bottom, letters.left, letters.top, letters.right, letters.bottom,
            row, gap, missing, own.left, own.top, own.right, own.bottom, missing && !only_print ? "  WRONG" : "" );
    if (missing) failures++;
    DestroyWindow( box ); DeleteDC( dc ); DeleteObject( bmp ); DeleteObject( font );
}

int main( int argc, char **argv )
{
    static const struct { const char *face; int size; } fonts[] = { { "Tahoma", 11 }, { "Tahoma", 14 }, { "Tahoma", 16 }, { "Tahoma", 22 }, { "Segoe UI", 12 }, { "Segoe UI", 18 } };
    WNDCLASSW wc = { 0, proc, 0, 0, 0, 0, 0, 0, 0, L"groupbox" }; ACTCTXW act = { sizeof(act) }; ULONG_PTR cookie; WCHAR dir[MAX_PATH], path[MAX_PATH]; FILE *f; HWND parent; int i, aware;

    setvbuf( stdout, NULL, _IONBF, 0 ); only_print = argc > 1;
    GetTempPathW( MAX_PATH, dir ); wsprintfW( path, L"%sgroupbox.manifest", dir );
    if ((f = _wfopen( path, L"w" )))
    {
        fputs( "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\"><dependency><dependentAssembly>"
               "<assemblyIdentity type=\"win32\" name=\"Microsoft.Windows.Common-Controls\" version=\"6.0.0.0\" "
               "processorArchitecture=\"*\" publicKeyToken=\"6595b64144ccf1df\" language=\"*\"/>"
               "</dependentAssembly></dependency></assembly>", f );
        fclose( f );
    }
    act.lpSource = path; ActivateActCtx( CreateActCtxW( &act ), &cookie );
    LoadLibraryA( "comctl32.dll" ); InitCommonControls(); pSetWindowTheme = (void *)GetProcAddress( LoadLibraryA( "uxtheme.dll" ), "SetWindowTheme" );
    RegisterClassW( &wc );
    for (aware = 0; aware < 2; aware++)
    {
        SetThreadDpiAwarenessContext( aware ? DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 : DPI_AWARENESS_CONTEXT_UNAWARE );
        parent = CreateWindowW( L"groupbox", L"groupbox", WS_POPUP, 50, 50, W, H, 0, 0, 0, 0 );
        if (aware && GetDpiForWindow( parent ) == 96) break;
        for (i = 0; i < 6; i++) check( parent, TRUE, fonts[i].face, fonts[i].size, 0, "Camera Raw" );
        check( parent, TRUE, "Tahoma", 14, 0, "Edit Externally File Naming" ); check( parent, TRUE, "Tahoma", 14, BS_CENTER, "Camera Raw" ); check( parent, TRUE, "Tahoma", 14, BS_RIGHT, "Camera Raw" );
        check( parent, FALSE, "Tahoma", 11, 0, "Camera Raw" ); check( parent, FALSE, "Tahoma", 14, 0, "Camera Raw" ); check( parent, FALSE, "Tahoma", 14, BS_RIGHT, "Camera Raw" );
        DestroyWindow( parent );
    }
    printf( "%d failures\n", failures );
    return failures != 0;
}
