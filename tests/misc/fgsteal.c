/* A background process must not take the foreground with a hidden WS_EX_NOACTIVATE window (patch 0310). Adobe Desktop
 * Service does that two minutes after Photoshop started it; Photoshop then ignored the next click.
 * The program starts itself again, once as an unrelated process and once as a child of the foreground process. That one
 * calls SetForegroundWindow with such a window, first hidden, then shown. A hidden window without WS_EX_NOACTIVATE
 * still may, as programs with a notification icon do. Prints FAIL lines and a count: 4 before the patch, 0 with it.
 * x86_64-w64-mingw32-gcc -O1 -o fgsteal.exe fgsteal.c -luser32 */
#include <windows.h>
#include <stdio.h>
static int fails;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok  " : "FAIL", what); fflush(stdout); if (!ok) fails++; }
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) { while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(5); } }
static HWND win(const char *cls, DWORD style, DWORD ex, int x) { WNDCLASSA c = {0}; c.lpfnWndProc = DefWindowProcA; c.lpszClassName = cls; c.hbrBackground = (HBRUSH)6; RegisterClassA(&c); return CreateWindowExA(ex, cls, cls, style, x, 100, 300, 200, 0, 0, 0, 0); }
static void run(const char *arg, int wait) { char me[MAX_PATH], cmd[MAX_PATH + 40]; STARTUPINFOA s = {sizeof(s)}; PROCESS_INFORMATION p; GetModuleFileNameA(0, me, MAX_PATH); sprintf(cmd, "\"%s\" %s", me, arg); if (CreateProcessA(0, cmd, 0, 0, 0, 0, 0, 0, &s, &p) && wait) WaitForSingleObject(p.hProcess, 10000); }
int main(int argc, char **argv)
{
    HANDLE ev[4]; HWND w, h; int i; char n[16];
    for (i = 0; i < 4; i++) { sprintf(n, "fgsteal%d", i); ev[i] = CreateEventA(0, FALSE, FALSE, n); }
    if (argc > 1 && !strcmp(argv[1], "mid")) { run("thief", 0); return 0; }
    if (argc > 1 && !strcmp(argv[1], "midtray")) { run("tray", 0); return 0; }
    if (argc > 1 && !strcmp(argv[1], "tray"))                                       /* as a notification icon's program */
    {
        h = win("tray", WS_OVERLAPPEDWINDOW, 0, 600); pump(200); SetForegroundWindow(h); SetEvent(ev[0]);
        while (MsgWaitForMultipleObjects(1, &ev[1], FALSE, 10000, QS_ALLINPUT) == 1) pump(1);
        return 0;
    }
    if (argc > 1)
    {
        h = win("thief", WS_OVERLAPPEDWINDOW, WS_EX_NOACTIVATE, 600); pump(200);
        SetForegroundWindow(h); SetEvent(ev[0]);                                    /* hidden */
        while (MsgWaitForMultipleObjects(1, &ev[1], FALSE, 10000, QS_ALLINPUT) == 1) pump(1);
        ShowWindow(h, SW_SHOW); SetForegroundWindow(h); SetEvent(ev[2]);            /* its first time in sight */
        while (MsgWaitForMultipleObjects(1, &ev[3], FALSE, 10000, QS_ALLINPUT) == 1) pump(1);
        return 0;
    }
    w = win("front", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 100); SetForegroundWindow(w); pump(800);
    { INPUT in = {INPUT_KEYBOARD}; in.ki.wVk = VK_SHIFT; SendInput(1, &in, sizeof(in)); in.ki.dwFlags = KEYEVENTF_KEYUP; SendInput(1, &in, sizeof(in)); }
    pump(200); check(GetForegroundWindow() == w && GetActiveWindow() == w, "our window is in the foreground");
    for (i = 0; i < 2; i++)
    {
        printf("%s\n", i ? "-- a process that we started" : "-- an unrelated process"); fflush(stdout);
        run(i ? "thief" : "mid", !i); while (MsgWaitForMultipleObjects(1, &ev[0], FALSE, 10000, QS_ALLINPUT) == 1) pump(1); pump(300);
        check(GetForegroundWindow() == w, "its hidden WS_EX_NOACTIVATE window does not take the foreground");
        check(GetActiveWindow() == w, "our window is still active");
        SetEvent(ev[1]); while (MsgWaitForMultipleObjects(1, &ev[2], FALSE, 10000, QS_ALLINPUT) == 1) pump(1); pump(300);
        h = FindWindowA("thief", 0); check(h && GetForegroundWindow() == h, "once shown, that window may (as before)");
        SetEvent(ev[3]); pump(500); SetForegroundWindow(w); pump(300);
        check(GetForegroundWindow() == w && GetActiveWindow() == w, "our window is back in the foreground");
    }
    run("midtray", 1); while (MsgWaitForMultipleObjects(1, &ev[0], FALSE, 10000, QS_ALLINPUT) == 1) pump(1); pump(300);
    h = FindWindowA("tray", 0); check(h && GetForegroundWindow() == h, "a notification icon's hidden window still may (as before)");
    SetEvent(ev[1]); pump(300); printf("%d failures\n", fails); return fails;
}
