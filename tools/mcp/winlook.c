/* winlook.exe: what a person would see and press in a Windows program, for LinDobe's MCP server.
 *   winlook list EXE              the program's visible windows, one per line, tab separated:
 *                                 handle, kind (main|dialog|panel), x,y,w,h, class, title, then its child texts and buttons
 *   winlook shot HANDLE FILE.bmp  a picture of one window
 *   winlook press HANDLE "TEXT"   click the button with this text (without &); prints pressed | not found
 *   winlook click HANDLE X,Y      click at this point of the window's picture (Adobe draws most of its buttons itself)
 *   winlook key HANDLE esc        send Esc to a window (no other key: Enter could accept something unread)
 *   winlook close EXE             close the program's main window like its own X does */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>

static DWORD pids[64];
static int npids;
static WCHAR want[256];
static HWND found;

static void utf8(const WCHAR *w)
{
    char b[4096], *p;
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, b, sizeof(b), NULL, NULL)) return;
    for (p = b; *p; p++) if (*p == '\t' || *p == '\n' || *p == '\r') *p = ' ';
    fputs(b, stdout);
}
static void plain(WCHAR *t) { WCHAR *d = t; for (; *t; t++) if (*t != '&') *d++ = *t; *d = 0; }

static BOOL CALLBACK child(HWND h, LPARAM lp)
{
    WCHAR t[1024] = {0}, c[64];
    DWORD_PTR n;
    if (!IsWindowVisible(h)) return TRUE;
    GetClassNameW(h, c, 64);
    SendMessageTimeoutW(h, WM_GETTEXT, 1023, (LPARAM)t, SMTO_ABORTIFHUNG, 300, &n);
    if (!t[0]) return TRUE;
    plain(t);
    printf("\t%s:", !lstrcmpiW(c, L"Button") ? "button" : "text");
    utf8(t);
    return TRUE;
}
static BOOL CALLBACK top(HWND h, LPARAM close)
{
    DWORD pid; int i; WCHAR t[512] = {0}, c[128]; RECT r; HWND owner = GetWindow(h, GW_OWNER);
    LONG style = GetWindowLongW(h, GWL_STYLE);
    GetWindowThreadProcessId(h, &pid);
    for (i = 0; i < npids && pids[i] != pid; i++) ;
    if (i == npids || !IsWindowVisible(h)) return TRUE;
    GetWindowRect(h, &r);
    if (close)
    {
        if (!owner) PostMessageW(h, WM_SYSCOMMAND, SC_CLOSE, 0);
        return TRUE;
    }
    if (r.right - r.left < 8 || r.bottom - r.top < 8) return TRUE;
    GetClassNameW(h, c, 128); GetWindowTextW(h, t, 512);
    /* a dialog: a system dialog, or an owned caption window whose owner is disabled while it is open */
    printf("%p\t%s\t%ld,%ld,%ld,%ld\t", (void *)h, !lstrcmpW(c, L"#32770") || (owner && !IsWindowEnabled(owner)) ? "dialog" :
           owner || !(style & WS_CAPTION) ? "panel" : "main", r.left, r.top, r.right - r.left, r.bottom - r.top);
    utf8(c); putchar('\t'); utf8(t);
    EnumChildWindows(h, child, 0);
    putchar('\n');
    return TRUE;
}
static BOOL CALLBACK button(HWND h, LPARAM lp)
{
    WCHAR t[256] = {0}, c[64];
    GetClassNameW(h, c, 64); GetWindowTextW(h, t, 256); plain(t);
    if (IsWindowVisible(h) && IsWindowEnabled(h) && !lstrcmpiW(c, L"Button") && !lstrcmpiW(t, want)) { found = h; return FALSE; }
    return TRUE;
}
static int shot(HWND h, const WCHAR *file)
{
    RECT r; HDC dc = GetDC(NULL), mem = CreateCompatibleDC(dc); HBITMAP bm; FILE *f; void *bits;
    BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER)}}; BITMAPFILEHEADER fh = {0x4d42}; int w, ht;
    if (!GetWindowRect(h, &r)) return 1;
    w = r.right - r.left; ht = r.bottom - r.top;
    bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -ht; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    if (!(bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0))) return 1;
    SelectObject(mem, bm);
    if (!PrintWindow(h, mem, 2 /* PW_RENDERFULLCONTENT */)) BitBlt(mem, 0, 0, w, ht, GetWindowDC(h), 0, 0, SRCCOPY);
    GdiFlush();
    if (!(f = _wfopen(file, L"wb"))) return 1;
    fh.bfOffBits = sizeof(fh) + sizeof(bi.bmiHeader); fh.bfSize = fh.bfOffBits + w * ht * 4;
    fwrite(&fh, sizeof(fh), 1, f); fwrite(&bi.bmiHeader, sizeof(bi.bmiHeader), 1, f); fwrite(bits, 4, w * ht, f); fclose(f);
    printf("%d %d\n", w, ht);
    return 0;
}
int wmain(int argc, WCHAR **argv)
{
    HWND h = NULL; void *p;
    SetProcessDPIAware();   /* real pixels: positions and pictures match the screen */
    if (argc < 3) return 2;
    if (!lstrcmpiW(argv[1], L"list") || !lstrcmpiW(argv[1], L"close"))
    {
        PROCESSENTRY32W pe = {sizeof(pe)}; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (Process32FirstW(s, &pe)) do if (!lstrcmpiW(pe.szExeFile, argv[2]) && npids < 64) pids[npids++] = pe.th32ProcessID; while (Process32NextW(s, &pe));
        printf("#%d\n", npids);
        EnumWindows(top, !lstrcmpiW(argv[1], L"close"));
        return 0;
    }
    if (swscanf(argv[2], L"%p", &p) != 1 || !IsWindow(h = p) || argc < 4) { puts("no such window"); return 1; }
    if (!lstrcmpiW(argv[1], L"shot")) return shot(h, argv[3]);
    if (!lstrcmpiW(argv[1], L"key") && !lstrcmpiW(argv[3], L"esc")) { PostMessageW(h, WM_KEYDOWN, VK_ESCAPE, 0x10001); PostMessageW(h, WM_KEYUP, VK_ESCAPE, 0xc0010001); puts("sent"); return 0; }
    if (!lstrcmpiW(argv[1], L"click"))
    {
        int x, y; RECT r; POINT p; HWND c = h, next; LPARAM at;
        if (swscanf(argv[3], L"%d,%d", &x, &y) != 2 || !GetWindowRect(h, &r) || x < 0 || y < 0 || x >= r.right - r.left || y >= r.bottom - r.top) { puts("outside the window"); return 1; }
        p.x = r.left + x; p.y = r.top + y;
        for (;;)   /* the innermost visible child there */
        {
            POINT q = p; ScreenToClient(c, &q);
            next = ChildWindowFromPointEx(c, q, CWP_SKIPINVISIBLE | CWP_SKIPDISABLED | CWP_SKIPTRANSPARENT);
            if (!next || next == c) break;
            c = next;
        }
        ScreenToClient(c, &p); at = MAKELPARAM(p.x, p.y);
        PostMessageW(c, WM_MOUSEMOVE, 0, at); PostMessageW(c, WM_LBUTTONDOWN, MK_LBUTTON, at); Sleep(60); PostMessageW(c, WM_LBUTTONUP, 0, at);
        puts("clicked"); return 0;
    }
    if (!lstrcmpiW(argv[1], L"press"))
    {
        lstrcpynW(want, argv[3], 256); EnumChildWindows(h, button, 0);
        if (!found) { puts("not found"); return 1; }
        PostMessageW(found, BM_CLICK, 0, 0); puts("pressed"); return 0;
    }
    return 2;
}
