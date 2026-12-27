/* A second start of an app hands its file to the running one, which then has to come to the front (patch 0359).
 * Three processes: this one has the foreground; "running" was started by another one and has a window behind it; "second"
 * is started by this one, so it may set the foreground window, and passes that right on in several ways. "stranger" does
 * the same without having the right, and nothing may change then.
 * handover.exe            all cases, prints FAIL lines and a count
 * handover.exe running    only the running app (handover.py then starts "second HOW" outside of Wine); with a number, it
 *                         also comes to the front by itself so many ms after it was left, which it may not
 * x86_64-w64-mingw32-gcc -O1 -mwindows -o handover.exe handover.c -luser32 */
#include <windows.h>
#include <ddeml.h>
#include <stdio.h>
#define COME (WM_APP + 1)   /* come to the front by yourself; the result of SetForegroundWindow */
#define BACK (WM_APP + 2)   /* out of the way again */
#define LAST (WM_APP + 3)   /* what SetForegroundWindow returned the last time */
static const char cls[] = "handover-running";
static const char *ways[] = { "direct", "allow", "allowany", "copydata", "dde", "nothing" };
static HWND window; static int last = -1, itself; static DWORD dde;
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) { while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(5); } }
static HDDEDATA CALLBACK dde_proc(UINT type, UINT fmt, HCONV conv, HSZ a, HSZ b, HDDEDATA data, ULONG_PTR x, ULONG_PTR y)
{
    if (type == XTYP_CONNECT) return (HDDEDATA)1;
    if (type == XTYP_EXECUTE) { last = SetForegroundWindow(window); return (HDDEDATA)DDE_FACK; }
    return 0;
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m)
    {
    case WM_COPYDATA: case COME: last = 0; return last = SetForegroundWindow(h);
    case BACK: ShowWindow(h, SW_HIDE); last = -1; SetTimer(h, 1, 300, NULL); return 0;
    case WM_TIMER: KillTimer(h, w); if (w == 1) ShowWindow(h, SW_SHOWNOACTIVATE); else SetForegroundWindow(h); return 0;
    case WM_ACTIVATEAPP: if (!w && itself) SetTimer(h, 2, itself, NULL); return 0;
    case LAST: return last;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(h, m, w, l);
}
static HWND win(const char *name, WNDPROC p, int x)
{
    WNDCLASSA c = {0}; c.lpfnWndProc = p; c.lpszClassName = name; c.hbrBackground = (HBRUSH)6; RegisterClassA(&c);
    return CreateWindowA(name, name, WS_OVERLAPPEDWINDOW | WS_VISIBLE, x, 100, 300, 200, 0, 0, 0, 0);
}
static DWORD run(const char *arg)
{
    char me[MAX_PATH], cmd[MAX_PATH + 60]; STARTUPINFOA s = {sizeof(s)}; PROCESS_INFORMATION p; DWORD code = 99;
    GetModuleFileNameA(0, me, MAX_PATH); sprintf(cmd, "\"%s\" %s", me, arg);
    if (!CreateProcessA(0, cmd, 0, 0, 0, 0, 0, 0, &s, &p)) return 98;
    while (MsgWaitForMultipleObjects(1, &p.hProcess, FALSE, 10000, QS_ALLINPUT) == 1) pump(1);
    GetExitCodeProcess(p.hProcess, &code); return code;
}
/* what a second start does; returns the result of the function that asks for the right */
static int second(const char *how)
{
    HWND h = FindWindowA(cls, 0); DWORD pid = 0; COPYDATASTRUCT cd = { 1, 5, (void *)"file" }; int ret = 1;
    if (!h) { printf("no running app\n"); return 97; }
    GetWindowThreadProcessId(h, &pid);
    if (!strcmp(how, "direct")) return SetForegroundWindow(h) ? 1 : 0;
    if (!strcmp(how, "allow")) { ret = AllowSetForegroundWindow(pid); SendMessageA(h, COME, 0, 0); }
    if (!strcmp(how, "allowany")) { ret = AllowSetForegroundWindow(ASFW_ANY); SendMessageA(h, COME, 0, 0); }
    if (!strcmp(how, "copydata")) SendMessageA(h, WM_COPYDATA, 0, (LPARAM)&cd);
    if (!strcmp(how, "nothing")) SendMessageA(h, COME, 0, 0);
    if (!strcmp(how, "dde"))
    {
        HSZ service, topic; HCONV conv; DWORD inst = 0, res;
        DdeInitializeA(&inst, dde_proc, APPCMD_CLIENTONLY, 0);
        service = DdeCreateStringHandleA(inst, "handover", CP_WINANSI); topic = DdeCreateStringHandleA(inst, "control", CP_WINANSI);
        if (!(conv = DdeConnect(inst, service, topic, 0))) { printf("no DDE conversation\n"); return 96; }
        DdeClientTransaction((BYTE *)"[open]", 7, conv, 0, 0, XTYP_EXECUTE, 5000, &res); DdeDisconnect(conv); DdeUninitialize(inst);
    }
    return ret ? 1 : 0;
}
static int fails;
static void check(int ok, const char *who, const char *how, const char *what) { printf("%s: %-8s %-9s %s\n", ok ? "ok  " : "FAIL", who, how, what); fflush(stdout); if (!ok) fails++; }
int main(int argc, char **argv)
{
    char cmd[60]; HWND w, h; int i, who, got, front, came;
    if (argc > 2 && !strcmp(argv[1], "mid")) { STARTUPINFOA s = {sizeof(s)}; PROCESS_INFORMATION p; char me[MAX_PATH], c[MAX_PATH + 60]; DWORD code = 0;
        GetModuleFileNameA(0, me, MAX_PATH); sprintf(c, "\"%s\" %s %s", me, argv[2], argc > 3 ? argv[3] : "");
        if (CreateProcessA(0, c, 0, 0, 0, 0, 0, 0, &s, &p) && argc > 3) { WaitForSingleObject(p.hProcess, 10000); GetExitCodeProcess(p.hProcess, &code); }
        return code; }
    if (argc > 1 && !strcmp(argv[1], "running"))
    {
        MSG m; HSZ service;
        if (argc > 2) itself = atoi(argv[2]);
        window = win(cls, proc, 500); SetForegroundWindow(window);      /* uses up what each window may do once */
        DdeInitializeA(&dde, dde_proc, APPCLASS_STANDARD, 0); service = DdeCreateStringHandleA(dde, "handover", CP_WINANSI); DdeNameService(dde, service, 0, DNS_REGISTER);
        while (GetMessageA(&m, 0, 0, 0)) DispatchMessageA(&m);
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "second")) return second(argv[2]);
    if (argc > 1 && !strcmp(argv[1], "quit")) return !PostMessageA(FindWindowA(cls, 0), WM_CLOSE, 0, 0);
    run("mid running"); for (i = 0; i < 50 && !FindWindowA(cls, 0); i++) Sleep(100);
    if (!(h = FindWindowA(cls, 0))) { printf("FAIL: the running app did not start\n"); return 1; }
    Sleep(1000); PostMessageA(h, BACK, 0, 0); w = win("handover-front", DefWindowProcA, 100); SetForegroundWindow(w); pump(1000);
    for (who = 0; who < 2; who++) for (i = 0; i < 6; i++)
    {
        const char *name = who ? "stranger" : "second"; int may = !who && strcmp(ways[i], "nothing") && strcmp(ways[i], "copydata");
        { INPUT in = {INPUT_KEYBOARD}; in.ki.wVk = VK_SHIFT; SendInput(1, &in, sizeof(in)); in.ki.dwFlags = KEYEVENTF_KEYUP; SendInput(1, &in, sizeof(in)); }
        pump(300); if (GetForegroundWindow() != w) { printf("FAIL: %s %s: our window is not in the foreground\n", name, ways[i]); fails++; }
        sprintf(cmd, "%ssecond %s", who ? "mid " : "", ways[i]); got = run(cmd); pump(300);
        came = SendMessageA(h, LAST, 0, 0); front = GetForegroundWindow() == h;
        printf("      %-8s %-9s its own call %d, the running app's %d, in the foreground %d\n", name, ways[i], got, came, front);
        check(front == may, name, ways[i], may ? "brings the running app to the front" : "changes nothing");
        if (who && i < 3) check(!got, name, ways[i], "is told so");
        SendMessageA(h, BACK, 0, 0); pump(700);
    }
    PostMessageA(h, WM_CLOSE, 0, 0); pump(200); printf("%d failures\n", fails); return fails;
}
