/* pipeping.c [rounds] [threads]: two processes send each other small messages over a named pipe the way Qt's QLocalSocket does
 * (overlapped I/O, auto-reset events, CreateThreadpoolWait) and wait for "written" and "read". Prints waits of more
 * than 2 seconds: a completion was lost. DxO PureRAW gives up after 5 seconds then.
 * x86_64-w64-mingw32-gcc -O1 -o pipeping.exe pipeping.c */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

struct chan                 /* one direction of one end */
{
    HANDLE pipe, event, sync;
    OVERLAPPED ov;
    PTP_WAIT wait;
    CRITICAL_SECTION cs;
    BOOL writer, active, failed;
    LONG done;              /* messages completed */
    char buf[256];
    DWORD size;
    LONG callbacks;
};

static void start_read(struct chan *c);

static void completed(struct chan *c)
{
    c->done++;
    LeaveCriticalSection(&c->cs);
    SetEvent(c->sync);
}

static void CALLBACK wait_cb(PTP_CALLBACK_INSTANCE inst, void *ctx, PTP_WAIT wait, TP_WAIT_RESULT res)
{
    struct chan *c = ctx;
    DWORD n = 0;
    BOOL ok = GetOverlappedResult(c->pipe, &c->ov, &n, FALSE);

    EnterCriticalSection(&c->cs);
    c->callbacks++;
    c->active = FALSE;
    if (!ok) { c->failed = TRUE; LeaveCriticalSection(&c->cs); SetEvent(c->sync); return; }
    if (!c->writer) start_read(c);
    completed(c);
}

/* called with cs held */
static void start_read(struct chan *c)
{
    DWORD n;
    for (;;)
    {
        if (!ReadFile(c->pipe, c->buf, sizeof(c->buf), &n, &c->ov))
        {
            if (GetLastError() == ERROR_IO_PENDING) { c->active = TRUE; SetThreadpoolWait(c->wait, c->event, NULL); }
            else c->failed = TRUE;
            return;
        }
        c->done++;
        SetEvent(c->sync);
    }
}

static void start_write(struct chan *c, DWORD size)
{
    DWORD n;
    EnterCriticalSection(&c->cs);
    if (!WriteFile(c->pipe, c->buf, size, &n, &c->ov))
    {
        if (GetLastError() == ERROR_IO_PENDING) { c->active = TRUE; SetThreadpoolWait(c->wait, c->event, NULL); }
        else c->failed = TRUE;
        LeaveCriticalSection(&c->cs);
        return;
    }
    completed(c);
}

static void init(struct chan *c, HANDLE pipe, BOOL writer)
{
    memset(c, 0, sizeof(*c));
    c->pipe = pipe; c->writer = writer;
    c->event = c->ov.hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    c->sync = CreateEventW(NULL, TRUE, FALSE, NULL);
    InitializeCriticalSection(&c->cs);
    c->wait = CreateThreadpoolWait(wait_cb, c, NULL);
}

static int lost;

static BOOL wait_done(struct chan *c, LONG target, const char *who, int round)
{
    ULONGLONG start = GetTickCount64();
    while (c->done < target && !c->failed)
    {
        ResetEvent(c->sync);
        if (c->done >= target || c->failed) break;
        if (WaitForMultipleObjectsEx(1, &c->sync, FALSE, 2000, TRUE) == WAIT_TIMEOUT)
        {
            DWORD n = 0; BOOL ok = GetOverlappedResult(c->pipe, &c->ov, &n, FALSE); DWORD err = GetLastError();
            printf("%s round %d: %s not signalled for %u ms; active %d callbacks %ld result %d/%lu status %#lx event %lu\n", who, round,
                   c->writer ? "write" : "read", (unsigned)(GetTickCount64() - start), c->active, c->callbacks, ok, ok ? 0 : err,
                   (unsigned long)c->ov.Internal, WaitForSingleObject(c->event, 0));
            fflush(stdout); lost++;
            return FALSE;
        }
    }
    return !c->failed;
}

struct arg { HANDLE pipe; BOOL server; int rounds, id; };

static DWORD WINAPI run(void *p)
{
    struct arg *a = p;
    struct chan r, w;
    char who[32];
    int i;

    sprintf(who, "%s%d", a->server ? "server" : "client", a->id);
    init(&r, a->pipe, FALSE); init(&w, a->pipe, TRUE);
    EnterCriticalSection(&r.cs); start_read(&r); LeaveCriticalSection(&r.cs);
    for (i = 1; i <= a->rounds; i++)
    {
        if (!a->server && !wait_done(&r, i, who, i)) break;
        if (!(i % 7)) Sleep(1);
        start_write(&w, 1 + i % 200);
        if (!wait_done(&w, i, who, i)) break;
        if (a->server && !wait_done(&r, i, who, i)) break;
    }
    if (i <= a->rounds) { printf("%s stopped at round %d\n", who, i); fflush(stdout); }
    return i > a->rounds;
}

int main(int argc, char **argv)
{
    int rounds = argc > 1 ? atoi(argv[1]) : 20000, n = argc > 2 ? atoi(argv[2]) : 4, i, good = 0;
    BOOL client = argc > 3;
    HANDLE thread[64];
    struct arg arg[64];
    PROCESS_INFORMATION pi = {0};
    WCHAR name[64], cmd[MAX_PATH + 64], exe[MAX_PATH];
    DWORD pid = client ? atoi(argv[3]) : GetCurrentProcessId(), ret;
    ULONGLONG start = GetTickCount64();

    for (i = 0; i < n; i++)
    {
        swprintf(name, 64, L"\\\\.\\pipe\\pipeping-%lu-%d", pid, i);
        arg[i].pipe = client ? CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, 0)
            : CreateNamedPipeW(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 0, 0, 3000, NULL);
        if (arg[i].pipe == INVALID_HANDLE_VALUE) { printf("no pipe %lu\n", GetLastError()); return 9; }
        arg[i].server = !client; arg[i].rounds = rounds; arg[i].id = i;
    }
    if (!client)
    {
        STARTUPINFOW si = { sizeof(si) };
        GetModuleFileNameW(NULL, exe, MAX_PATH);
        swprintf(cmd, MAX_PATH + 64, L"\"%ls\" %d %d %lu", exe, rounds, n, pid);
        CreateProcessW(exe, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
        for (i = 0; i < n; i++)
        {
            OVERLAPPED ov = {0}; DWORD x;
            ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
            if (!ConnectNamedPipe(arg[i].pipe, &ov) && GetLastError() == ERROR_IO_PENDING) GetOverlappedResult(arg[i].pipe, &ov, &x, TRUE);
        }
    }
    for (i = 0; i < n; i++) thread[i] = CreateThread(NULL, 0, run, &arg[i], 0, NULL);
    for (i = 0; i < n; i++) { WaitForSingleObject(thread[i], INFINITE); GetExitCodeThread(thread[i], &ret); good += ret; }
    if (!client) WaitForSingleObject(pi.hProcess, 5000);
    printf("%s: %d of %d complete, %d lost, %u ms\n", client ? "client" : "server", good, n, lost, (unsigned)(GetTickCount64() - start));
    fflush(stdout);
    ExitProcess(lost);
}
