/* minmax.c : maximizes a window, minimizes it and prints whether it stays minimized (a compositor may answer the
 * minimize request with a configure event, which is no restore). Then waits, to be restored from the panel.
 * minmax.exe [max|normal] [seconds]
 * x86_64-w64-mingw32-gcc -O1 -o minmax.exe minmax.c -lgdi32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static DWORD start;

static LRESULT CALLBACK wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_SIZE) { printf("%5lu WM_SIZE %u %ux%u\n", GetTickCount() - start, (UINT)wp, LOWORD(lp), HIWORD(lp)); fflush(stdout); }
    if (msg == WM_SYSCOMMAND) { printf("%5lu WM_SYSCOMMAND %#x\n", GetTickCount() - start, (UINT)wp); fflush(stdout); }
    if (msg == WM_ACTIVATE) { printf("%5lu WM_ACTIVATE %#x\n", GetTickCount() - start, (UINT)wp); fflush(stdout); }
    if (msg == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static void pump(DWORD ms)
{
    DWORD end = GetTickCount() + ms;
    MSG msg;
    while ((int)(end - GetTickCount()) > 0)
    {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
    }
}

int main(int argc, char **argv)
{
    BOOL max = argc < 2 || strcmp(argv[1], "normal");
    int secs = argc > 2 ? atoi(argv[2]) : 3, round, bad = 0;
    WNDCLASSA wc = {0, wndproc, 0, 0, GetModuleHandleA(NULL), 0, LoadCursorA(0, (LPCSTR)IDC_ARROW), (HBRUSH)(COLOR_WINDOW + 1), 0, "minmax"};
    HWND hwnd;

    start = GetTickCount();
    RegisterClassA(&wc);
    hwnd = CreateWindowA("minmax", "MinMax", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 600, 400, 0, 0, wc.hInstance, NULL);
    pump(1500);
    if (max) { SendMessageA(hwnd, WM_SYSCOMMAND, SC_MAXIMIZE, 0); pump(1500); }
    for (round = 1; round <= 3; round++)
    {
        SendMessageA(hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);
        pump(2000);
        printf("round %d: %s%s\n", round, IsIconic(hwnd) ? "stays minimized" : "CAME BACK", max && IsZoomed(hwnd) ? " maximized" : "");
        if (!IsIconic(hwnd)) bad++;
        if (round < 3)
        {
            SendMessageA(hwnd, WM_SYSCOMMAND, SC_RESTORE, 0);
            pump(1500);
            printf("restored: iconic %d zoomed %d\n", IsIconic(hwnd), IsZoomed(hwnd));
        }
        fflush(stdout);
    }
    pump(secs * 1000);
    printf("end: iconic %d zoomed %d\n", IsIconic(hwnd), IsZoomed(hwnd));
    return bad;
}
