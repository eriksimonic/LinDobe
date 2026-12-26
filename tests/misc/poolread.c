/* poolread.c: a read that a thread pool callback has started must survive the end of its idle worker thread. Wine ends
 * idle workers after 5 seconds and cancelled their reads: DxO PureRAW lost the connection to its helper process.
 * x86_64-w64-mingw32-gcc -O1 -o poolread.exe poolread.c */
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>

static HANDLE server, client, started;
static OVERLAPPED ov;
static char buf[16];
static DWORD reader_thread;

static void CALLBACK read_cb(PTP_CALLBACK_INSTANCE inst, void *ctx, PTP_WORK work)
{
    DWORD n;
    reader_thread = GetCurrentThreadId();
    if (ReadFile(server, buf, sizeof(buf), &n, &ov) || GetLastError() != ERROR_IO_PENDING) printf("read not pending %lu\n", GetLastError());
    SetEvent(started);
}

static void CALLBACK busy_cb(PTP_CALLBACK_INSTANCE inst, void *ctx, PTP_WORK work)
{
    Sleep(200);
}

int main(void)
{
    PTP_WORK work = CreateThreadpoolWork(read_cb, NULL, NULL), busy = CreateThreadpoolWork(busy_cb, NULL, NULL);
    DWORD n = 0, i, code = 0;
    HANDLE thread;
    BOOL ok;

    server = CreateNamedPipeW(L"\\\\.\\pipe\\poolread", PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 0, 1, 0, 0, 0, NULL);
    client = CreateFileW(L"\\\\.\\pipe\\poolread", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, 0);
    ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    started = CreateEventW(NULL, FALSE, FALSE, NULL);

    for (i = 0; i < 3; i++) SubmitThreadpoolWork(busy);    /* more than one worker */
    SubmitThreadpoolWork(work);
    WaitForSingleObject(started, 5000);
    thread = OpenThread(THREAD_QUERY_INFORMATION | SYNCHRONIZE, FALSE, reader_thread);
    for (i = 0; i < 90 && WaitForSingleObject(ov.hEvent, 100) == WAIT_TIMEOUT; i++) ;
    ok = GetOverlappedResult(server, &ov, &n, FALSE); code = ok ? 0 : GetLastError();
    printf("after %lu ms: read %s (error %lu), its thread %s\n", i * 100, code == ERROR_IO_INCOMPLETE ? "still pending" : "ended", code,
           WaitForSingleObject(thread, 0) ? "runs" : "is gone");
    if (code == ERROR_IO_INCOMPLETE)
    {
        WriteFile(client, "hello", 5, &n, NULL);
        ok = GetOverlappedResult(server, &ov, &n, TRUE);
        printf("message arrived: %d, %lu bytes\n", ok, n);
        if (ok && n == 5) { printf("OK\n"); fflush(stdout); return 0; }
    }
    printf("FAILED\n"); fflush(stdout);
    return 1;
}
