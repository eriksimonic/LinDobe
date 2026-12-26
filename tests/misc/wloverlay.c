/* wloverlay.c : a click-through overlay with a child window, owned by the main window, as Lightroom Classic's Loupe Info.
 * In native Wayland mode it is a part of its window: with WAYLAND_DEBUG=1 it gets a subsurface (get_subsurface) and no
 * popup (get_popup).
 * x86_64-w64-mingw32-gcc -O1 -o wloverlay.exe wloverlay.c -lgdi32 */
#include <windows.h>
#include <stdio.h>

int main(void)
{
    DWORD end; HWND hwnd, popup; MSG msg;

    hwnd = CreateWindowA("static", "wloverlay", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 600, 400, 0, 0, 0, NULL);
    if (!hwnd) { printf("no window, error %lu\n", GetLastError()); return 1; }
    popup = CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED, "static", "", WS_POPUP, 200, 200, 200, 80, hwnd, 0, 0, NULL);
    SetLayeredWindowAttributes(popup, 0, 200, LWA_ALPHA);
    CreateWindowA("static", "overlay", WS_CHILD | WS_VISIBLE, 5, 5, 150, 40, popup, 0, 0, NULL);
    ShowWindow(popup, SW_SHOWNOACTIVATE);
    for (end = GetTickCount() + 2500; (int)(end - GetTickCount()) > 0; MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT))
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
    return 0;
}
