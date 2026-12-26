/* shapewin.c : children of a window with a region move and the region changes. After "still" nothing changes for 4 s,
 * then everything is drawn again ("redrawn"): a screenshot of both must be the same, or an update got lost.
 * x86_64-w64-mingw32-gcc -O2 -o shapewin.exe shapewin.c -lgdi32 */
#include <windows.h>
#include <stdio.h>

static void pump(DWORD ms)
{
    DWORD end = GetTickCount() + ms; MSG msg;
    do
    {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        if (ms) MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    } while ((int)(end - GetTickCount()) > 0);
}

int main(void)
{
    HWND hwnd, kids[60]; int i, j; char text[8];

    hwnd = CreateWindowA("static", "shapewin", WS_POPUP | WS_VISIBLE | WS_CAPTION, 80, 80, 640, 420, 0, 0, 0, NULL);
    if (!hwnd) { printf("no window\n"); return 1; }
    for (i = 0; i < 60; i++)
    {
        sprintf(text, "%d", i);
        kids[i] = CreateWindowA("button", text, WS_CHILD | WS_VISIBLE, (i % 10) * 60, (i / 10) * 60, 50, 50, hwnd, 0, 0, NULL);
    }
    SetWindowRgn(hwnd, CreateRoundRectRgn(0, 0, 640, 420, 120, 120), TRUE);
    pump(300);
    for (j = 0; j < 30; j++)
    {
        for (i = 0; i < 60; i++)
            SetWindowPos(kids[i], 0, (i % 10) * 60 + (j % 2) * 5, (i / 10) * 60 + (j % 3) * 4, 50, 50, SWP_NOZORDER | SWP_NOACTIVATE);
        if (j == 15) SetWindowRgn(hwnd, CreateEllipticRgn(0, 0, 640, 420), TRUE);
        pump(0);
    }
    printf("still\n"); fflush(stdout); pump(4000);
    RedrawWindow(hwnd, NULL, 0, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
    printf("redrawn\n"); fflush(stdout); pump(3000);
    return 0;
}
