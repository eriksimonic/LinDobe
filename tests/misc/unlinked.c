/* unlinked.c : windows that are being created or destroyed, seen by other windows.
 * - A window in WM_NCCREATE or WM_NCDESTROY as the start of a search and as the window to be placed after. Wine's server keeps
 *   such a window in another list than its siblings. It read past that list's end: it hung (and with it every program of the
 *   prefix) or crashed, and a window placed after it disappeared from its parent's children.
 * - A new owner whose own owner is gone, because its program has ended. The owner was changed, with an error, and the program's
 *   side of Wine kept the old one.
 * x86_64-w64-mingw32-gcc -O2 -Wall -o unlinked.exe unlinked.c -luser32
 * The result on Windows 11 is at the end of the file. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static HWND parent, a, b, c, x; static int active;

static const char *name(HWND h) { return !h ? "none" : h == a ? "A" : h == b ? "B" : h == c ? "C" : h == x ? "X" : h == parent ? "parent" : "?"; }
static BOOL CALLBACK list(HWND h, LPARAM lp) { strcat((char *)lp, name(h)); strcat((char *)lp, " "); return TRUE; }
static const char *order(void) { static char buf[4][100]; static int i; char *p = buf[i++ % 4]; *p = 0; EnumChildWindows(parent, list, (LPARAM)p); return p; }

static void look(const char *when)
{
    BOOL ret; DWORD err;

    printf("%s: children %s| X next %s, previous %s, first %s, last %s\n", when, order(), name(GetWindow(x, GW_HWNDNEXT)), name(GetWindow(x, GW_HWNDPREV)),
           name(GetWindow(x, GW_HWNDFIRST)), name(GetWindow(x, GW_HWNDLAST)));
    SetLastError(0);
    printf("  after X: %s (error %lu), after X of class unlinked: %s\n", name(FindWindowExA(parent, x, NULL, NULL)), GetLastError(), name(FindWindowExA(parent, x, "unlinked", NULL)));
    SetLastError(0); ret = SetWindowPos(b, x, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); err = GetLastError();
    printf("  B placed after X: %d (error %lu), children %s| B next %s, previous %s\n", ret, ret ? 0 : err, order(), name(GetWindow(b, GW_HWNDNEXT)), name(GetWindow(b, GW_HWNDPREV)));
    SetLastError(0); ret = SetWindowPos(b, x, 7, 8, 30, 30, SWP_NOACTIVATE); err = GetLastError();
    { RECT r; GetWindowRect(b, &r); MapWindowPoints(0, parent, (POINT *)&r, 2); printf("  and moved: %d (error %lu), B at %ld,%ld\n", ret, ret ? 0 : err, r.left, r.top); }
}

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (active && (msg == WM_NCCREATE || msg == WM_NCDESTROY)) { x = hwnd; look(msg == WM_NCCREATE ? "in WM_NCCREATE" : "in WM_NCDESTROY"); }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static HWND child(const char *title, int i) { return CreateWindowA("unlinked", title, WS_CHILD | WS_VISIBLE, i * 40, 0, 30, 30, parent, 0, 0, NULL); }

static HWND popup(HWND owner) { return CreateWindowA("static", "", WS_POPUP, 0, 0, 50, 50, owner, 0, 0, NULL); }

/* the owner of the owner belongs to a program that has ended */
static void dead_owner(void)
{
    char cmd[MAX_PATH + 20]; STARTUPINFOA si = {sizeof(si)}; PROCESS_INFORMATION pi; HANDLE map, ready, end; HWND *shared, first, second, win; DWORD err;

    map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(HWND), "unlinked_map"); shared = MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
    ready = CreateEventA(NULL, FALSE, FALSE, "unlinked_ready"); end = CreateEventA(NULL, FALSE, FALSE, "unlinked_end");
    GetModuleFileNameA(NULL, cmd + 1, MAX_PATH); cmd[0] = '"'; strcat(cmd, "\" owner");
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi) || WaitForSingleObject(ready, 10000)) { printf("no second program\n"); return; }
    first = *shared; second = popup(first); win = popup(0);
    SetEvent(end); WaitForSingleObject(pi.hProcess, 10000); Sleep(200);
    printf("owner's owner alive %d, ", IsWindow(first));
    SetLastError(0); SetWindowLongPtrA(win, GWLP_HWNDPARENT, (LONG_PTR)second); err = GetLastError();
    printf("error %lu, owner by GetWindow %s, by GetWindowLongPtr %s\n", err, GetWindow(win, GW_OWNER) == second ? "right" : "wrong",
           (HWND)GetWindowLongPtrA(win, GWLP_HWNDPARENT) == second ? "right" : "wrong");
}

int main(int argc, char **argv)
{
    WNDCLASSA wc = {0};

    if (argc > 1)
    {
        HANDLE map = OpenFileMappingA(FILE_MAP_WRITE, FALSE, "unlinked_map"), end = OpenEventA(SYNCHRONIZE, FALSE, "unlinked_end");
        *(HWND *)MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) = popup(0);
        SetEvent(OpenEventA(EVENT_MODIFY_STATE, FALSE, "unlinked_ready")); WaitForSingleObject(end, 10000);
        return 0;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    dead_owner();

    wc.lpfnWndProc = proc; wc.lpszClassName = "unlinked"; wc.hInstance = GetModuleHandleA(0); RegisterClassA(&wc);
    parent = CreateWindowA("static", "", WS_OVERLAPPEDWINDOW, 50, 50, 400, 300, 0, 0, 0, NULL);
    a = child("a", 0); b = child("b", 1); c = child("c", 2); printf("at first: children %s\n", order());
    active = 1; x = child("x", 3); active = 0;
    printf("created: children %s\n", order());
    SetWindowPos(b, a, 40, 0, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE); printf("B back after A: children %s\n", order());
    active = 1; DestroyWindow(x); active = 0;
    printf("destroyed: children %s\n", order());
    return 0;
}

/* Windows 11 (26 Dec 2026). LinDobe gives the same, except that it keeps B among the children after "B placed after X".
 * owner's owner alive 0, error 0, owner by GetWindow right, by GetWindowLongPtr right
 * at first: children A B C
 * in WM_NCCREATE: children A B C | X next none, previous none, first A, last C
 *   after X: none (error 0), after X of class unlinked: none
 *   B placed after X: 1 (error 0), children A C | B next none, previous X
 *   and moved: 1 (error 0), B at 7,8
 * created: children A C X
 * B back after A: children A C X
 * in WM_NCDESTROY: children A C | X next none, previous none, first A, last C
 *   after X: none (error 0), after X of class unlinked: none
 *   B placed after X: 1 (error 0), children A C | B next none, previous none
 *   and moved: 1 (error 0), B at 40,0
 * destroyed: children A C
 */
