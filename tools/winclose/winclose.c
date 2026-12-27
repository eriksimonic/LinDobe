/* winclose.exe <exe name>...: close apps like their window's close button does, by sending
 * SC_CLOSE to each visible, unowned top-level window of those processes. (taskkill posts
 * WM_CLOSE to every top-level window, hidden helpers too; Illustrator then exits without its
 * normal quit and leaves crash-recovery data behind.) Prints how many windows it closed.
 *
 * winclose.exe --state <exe name>...: only tells how they are.
 *   window             one of them shows a window, or a program that they have started does (Adobe's sign-in, for example)
 *   hidden AGE TIME    they run without a window: the age of the youngest and their processor time, both in ms
 *   none               none of them runs */
#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* SystemProcessInformation. Not GetProcessTimes: in Wine it gives the caller's own processor time for any process. */
struct process
{
    ULONG next, threads;
    BYTE reserved[24];
    LARGE_INTEGER created, user, kernel;
    UNICODE_STRING name;
    LONG priority;
    HANDLE pid, parent;
};

static DWORD pids[1024];
static UINT npids, closed, windows;

static BOOL is_listed(DWORD pid)
{
    UINT i;

    for (i = 0; i < npids; i++) if (pids[i] == pid) return TRUE;
    return FALSE;
}

static BOOL add(HANDLE pid)
{
    if (is_listed((DWORD)(ULONG_PTR)pid) || npids == ARRAYSIZE(pids)) return FALSE;
    pids[npids++] = (DWORD)(ULONG_PTR)pid;
    return TRUE;
}

static BOOL is_shown(HWND hwnd)
{
    DWORD pid;

    GetWindowThreadProcessId(hwnd, &pid);
    return is_listed(pid) && IsWindowVisible(hwnd);
}

static BOOL CALLBACK close_window(HWND hwnd, LPARAM lparam)
{
    if (is_shown(hwnd) && !GetWindow(hwnd, GW_OWNER))
    {
        PostMessageW(hwnd, WM_SYSCOMMAND, SC_CLOSE, 0);
        closed++;
    }
    return TRUE;
}

static BOOL CALLBACK count_window(HWND hwnd, LPARAM lparam)
{
    RECT rect;

    if (is_shown(hwnd) && GetWindowRect(hwnd, &rect) && !IsRectEmpty(&rect)) windows++;
    return TRUE;
}

static struct process *get_processes(void)
{
    NTSTATUS (WINAPI *query)(int, void *, ULONG, ULONG *);
    ULONG size = 0x40000;
    void *list = NULL;

    query = (void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
    while ((list = realloc(list, size)) && query(5 /* SystemProcessInformation */, list, size, NULL) == (NTSTATUS)0xc0000004)
        size *= 2;   /* STATUS_INFO_LENGTH_MISMATCH */
    return list;
}

#define FOR_EACH(p, list) for (p = list; p; p = p->next ? (struct process *)((char *)p + p->next) : NULL)

int main(int argc, char **argv)
{
    BOOL state = argc > 1 && !strcmp(argv[1], "--state"), added;
    struct process *list = get_processes(), *p;
    LONGLONG used = 0, created = 0;
    LARGE_INTEGER now;
    WCHAR name[MAX_PATH];
    UINT named;
    int i;

    for (i = 1 + state; i < argc; i++)
    {
        MultiByteToWideChar(CP_ACP, 0, argv[i], -1, name, ARRAYSIZE(name));
        FOR_EACH(p, list)
        {
            if (!p->name.Buffer || lstrcmpiW(p->name.Buffer, name) || !add(p->pid)) continue;
            created = max(created, p->created.QuadPart);
            used += p->user.QuadPart + p->kernel.QuadPart;
        }
    }
    if (!state)
    {
        EnumWindows(close_window, 0);
        printf("%u\n", closed);
        return 0;
    }

    named = npids;
    do   /* and the programs they have started */
    {
        added = FALSE;
        FOR_EACH(p, list) if (p->parent && is_listed((DWORD)(ULONG_PTR)p->parent)) added |= add(p->pid);
    } while (added);
    EnumWindows(count_window, 0);
    GetSystemTimeAsFileTime((FILETIME *)&now);
    if (windows) printf("window\n");
    else if (named) printf("hidden %lld %lld\n", (now.QuadPart - created) / 10000, used / 10000);
    else printf("none\n");
    return 0;
}
