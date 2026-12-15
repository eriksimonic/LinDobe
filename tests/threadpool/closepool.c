/* closepool.c: close a private thread pool (CloseThreadpool) while one of its work items is running
 * and keeps submitting itself, as Photoshop 2027 does when it quits. Windows keeps a closed pool
 * until its objects are freed, so the later submits must still run. Wine asserted in
 * tp_object_submit (!pool->shutdown) and the process died with 0x80000101.
 * Build: x86_64-w64-mingw32-gcc -O2 -o closepool.exe closepool.c
 * Prints the number of callbacks run; expected "runs 20, ok". */
#include <windows.h>
#include <stdio.h>

static volatile LONG runs;
static HANDLE done, started;

static void CALLBACK work_cb( PTP_CALLBACK_INSTANCE inst, void *ctx, PTP_WORK work )
{
    LONG n = InterlockedIncrement( &runs );
    if (n == 1) SetEvent( started );
    Sleep( 10 );
    if (n < 20) SubmitThreadpoolWork( work );   /* re-arm, after the pool was closed */
    else SetEvent( done );
}

int main( void )
{
    TP_CALLBACK_ENVIRON env;
    PTP_POOL pool;
    PTP_WORK work;
    DWORD r;

    done = CreateEventW( NULL, TRUE, FALSE, NULL );
    started = CreateEventW( NULL, TRUE, FALSE, NULL );
    pool = CreateThreadpool( NULL );
    SetThreadpoolThreadMaximum( pool, 2 );
    InitializeThreadpoolEnvironment( &env );
    SetThreadpoolCallbackPool( &env, pool );
    work = CreateThreadpoolWork( work_cb, NULL, &env );

    SubmitThreadpoolWork( work );
    WaitForSingleObject( started, INFINITE );
    CloseThreadpool( pool );                    /* the work object still exists */

    r = WaitForSingleObject( done, 5000 );
    WaitForThreadpoolWorkCallbacks( work, FALSE );
    CloseThreadpoolWork( work );
    printf( "runs %ld, %s\n", runs, r == WAIT_OBJECT_0 && runs == 20 ? "ok" : "FAILED" );
    return 0;
}
