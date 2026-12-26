/* trayicon.c [seconds] (patches 0920, 0921): adds a tray icon and prints what the panel sends to it. After 3 s the icon and the tip change,
 * after 5 s it is hidden, after 7 s shown again with a balloon. A right click shows a menu, whose entry ends the test.
 * x86_64-w64-mingw32-gcc -O1 -o trayicon.exe trayicon.c -lgdi32 -lshell32 */
#define _WIN32_WINNT 0x0600
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>

static NOTIFYICONDATAW nid;

static HICON make_icon(BYTE r, BYTE g, BYTE b)
{
    BITMAPINFO info = {{ sizeof(info.bmiHeader), 32, -32, 1, 32, BI_RGB }};
    ICONINFO ii = { TRUE };
    DWORD *bits;
    int x, y;

    ii.hbmColor = CreateDIBSection(0, &info, DIB_RGB_COLORS, (void **)&bits, 0, 0);
    ii.hbmMask = CreateBitmap(32, 32, 1, 1, NULL);
    for (y = 0; y < 32; y++) for (x = 0; x < 32; x++)
        bits[y * 32 + x] = (x - 16) * (x - 16) + (y - 16) * (y - 16) < 200 ? 0xff000000 | r << 16 | g << 8 | b : 0;
    return CreateIconIndirect(&ii);
}

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    static int step;

    if (msg == WM_APP)
    {
        printf("callback %#x id %d\n", LOWORD(lp), HIWORD(lp)); fflush(stdout);
        if (LOWORD(lp) == WM_CONTEXTMENU)
        {
            HMENU menu = CreatePopupMenu();
            POINT pt;
            AppendMenuW(menu, MF_STRING, 1, L"First entry");
            AppendMenuW(menu, MF_STRING, 2, L"Quit the test");
            GetCursorPos(&pt);
            SetForegroundWindow(hwnd);
            if (TrackPopupMenu(menu, TPM_RETURNCMD, pt.x, pt.y, 0, hwnd, NULL) == 2) PostQuitMessage(0);
            DestroyMenu(menu);
        }
        return 0;
    }
    if (msg == WM_TIMER)
    {
        BOOL ret = TRUE;
        if (wp == 2) PostQuitMessage(0);
        else if (++step == 3)
        {
            nid.uFlags = NIF_ICON | NIF_TIP; nid.hIcon = make_icon(40, 200, 80);
            lstrcpyW(nid.szTip, L"Changed \x010d <&>"); ret = Shell_NotifyIconW(NIM_MODIFY, &nid); printf("changed %d\n", ret);
        }
        else if (step == 5)
        {
            nid.uFlags = NIF_STATE; nid.dwState = nid.dwStateMask = NIS_HIDDEN; ret = Shell_NotifyIconW(NIM_MODIFY, &nid); printf("hidden %d\n", ret);
        }
        else if (step == 7)
        {
            nid.uFlags = NIF_STATE | NIF_INFO; nid.dwState = 0;
            lstrcpyW(nid.szInfo, L"Text with <b> & more"); lstrcpyW(nid.szInfoTitle, L"Balloon");
            ret = Shell_NotifyIconW(NIM_MODIFY, &nid); printf("shown %d\n", ret);
        }
        fflush(stdout);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int main(int argc, char **argv)
{
    WNDCLASSW wc = { 0, wndproc, 0, 0, GetModuleHandleW(NULL), 0, 0, 0, NULL, L"LinDobeTrayTest" };
    MSG msg;

    RegisterClassW(&wc);
    nid.cbSize = sizeof(nid);
    nid.hWnd = CreateWindowW(wc.lpszClassName, L"tray test", WS_POPUP, 0, 0, 10, 10, 0, 0, wc.hInstance, NULL);
    nid.uID = 7;
    nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    nid.uCallbackMessage = WM_APP;
    nid.hIcon = make_icon(220, 40, 40);
    lstrcpyW(nid.szTip, L"Tray test");
    printf("added %d\n", Shell_NotifyIconW(NIM_ADD, &nid));
    nid.uVersion = NOTIFYICON_VERSION_4;
    printf("version %d\n", Shell_NotifyIconW(NIM_SETVERSION, &nid)); fflush(stdout);
    SetTimer(nid.hWnd, 1, 1000, NULL);
    SetTimer(nid.hWnd, 2, (argc > 1 ? atoi(argv[1]) : 20) * 1000, NULL);
    while (GetMessageW(&msg, 0, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    printf("deleted %d\n", Shell_NotifyIconW(NIM_DELETE, &nid));
    return 0;
}
