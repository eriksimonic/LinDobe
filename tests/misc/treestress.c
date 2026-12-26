/* treestress.c : four processes change the window tree at random (children in each other's windows, owners, message-only
 * windows, z-order, processes that end without destroying anything) and ask GetWindow about all windows meanwhile.
 * treestress.exe [seconds] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static HWND all[4000]; static int n;
static BOOL CALLBACK add(HWND h, LPARAM lp) { if (n < 4000) all[n++] = h; return TRUE; }
static void collect(void)
{
    HWND h = 0; int i, top;
    n = 0; EnumWindows(add, 0); top = n;
    for (i = 0; i < top; i++) EnumChildWindows(all[i], add, 0);
    while (n < 4000 && (h = FindWindowExA(HWND_MESSAGE, h, "stress", NULL))) all[n++] = h;
}
static HWND any(void) { return n ? all[rand() % n] : 0; }
static HWND mine(HWND h) { char c[16]; return h && GetClassNameA(h, c, 16) && !strcmp(c, "stress") ? h : 0; }
static int worker(int seed, int sec)
{
    WNDCLASSA wc = {0}; HWND own[60] = {0}, h, o; DWORD end = GetTickCount() + sec * 1000; MSG msg; int i, k, r; long calls = 0;
    srand(seed); wc.lpfnWndProc = DefWindowProcA; wc.lpszClassName = "stress"; wc.hInstance = GetModuleHandleA(0); RegisterClassA(&wc);
    while ((int)(end - GetTickCount()) > 0)
    {
        collect();
        for (k = 0; k < 40; k++)
        {
            i = rand() % 60; h = mine(any()); o = mine(any());
            switch (rand() % 14)
            {
            case 0: if (!IsWindow(own[i])) own[i] = CreateWindowA("stress", "t", WS_OVERLAPPEDWINDOW | (rand() % 2 ? WS_VISIBLE : 0), rand() % 800, rand() % 600, 200, 150, 0, 0, 0, 0); break;
            case 1: if (!IsWindow(own[i])) own[i] = CreateWindowA("stress", "o", WS_POPUP | (rand() % 2 ? WS_VISIBLE : 0), rand() % 800, rand() % 600, 100, 80, h, 0, 0, 0); break;
            case 2: case 3: if (!IsWindow(own[i]) && h) own[i] = CreateWindowA("stress", "c", WS_CHILD | WS_VISIBLE, rand() % 100, rand() % 100, 50, 40, h, 0, 0, 0); break;
            case 4: if (!IsWindow(own[i])) own[i] = CreateWindowA("stress", "m", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, 0, 0); break;
            case 5: if (IsWindow(own[i])) DestroyWindow(own[i]); break;
            case 6: if (IsWindow(own[i]) && h) SetParent(own[i], rand() % 3 ? h : rand() % 2 ? 0 : HWND_MESSAGE); break;
            case 7: if (IsWindow(own[i])) SetWindowLongPtrA(own[i], GWLP_HWNDPARENT, (LONG_PTR)(rand() % 3 ? o : 0)); break;
            case 8: if (h) SetWindowPos(h, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS); break;
            case 9: if (h) SetWindowPos(h, rand() % 2 ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS); break;
            case 10: if (h) SetWindowPos(h, o, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS); break;
            case 11: if (h) ShowWindowAsync(h, rand() % 2 ? SW_HIDE : SW_SHOWNA); break;
            case 12: if (IsWindow(own[i])) SetWindowPos(own[i], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); break;
            }
            while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        }
        for (i = 0; i < n; i++) for (r = 0; r <= 5; r++, calls++)
        {
            GetWindow(all[i], r);
            if (!(rand() % 50)) GetWindow((HWND)(UINT_PTR)LOWORD(all[i]), r);
        }
        if (!(rand() % 300)) break;
    }
    printf("worker %d: %ld calls, %d windows at the end\n", seed, calls, n); fflush(stdout);
    return 0;
}
int main(int argc, char **argv)
{
    int i, sec = argc > 1 ? atoi(argv[1]) : 20, seed = 1; HANDLE p[4]; DWORD end = GetTickCount() + sec * 1000, r;
    if (argc > 2) return worker(atoi(argv[2]), sec);
    for (i = 0; i < 4; i++) p[i] = 0;
    while ((int)(end - GetTickCount()) > 0)
    {
        for (i = 0; i < 4; i++) if (!p[i])
        {
            char cmd[300], exe[260]; STARTUPINFOA si = {sizeof(si)}; PROCESS_INFORMATION pi;
            GetModuleFileNameA(0, exe, 260); sprintf(cmd, "\"%s\" %d %d", exe, sec, seed++);
            if (CreateProcessA(0, cmd, 0, 0, TRUE, 0, 0, 0, &si, &pi)) { p[i] = pi.hProcess; CloseHandle(pi.hThread); }
        }
        r = WaitForMultipleObjects(4, p, FALSE, 500);
        if (r < 4) { CloseHandle(p[r]); p[r] = 0; }
        else if (!(rand() % 12)) { TerminateProcess(p[rand() % 4], 1); }
    }
    for (i = 0; i < 4; i++) if (p[i]) TerminateProcess(p[i], 0);
    printf("%d processes\n", seed - 1);
    return 0;
}
