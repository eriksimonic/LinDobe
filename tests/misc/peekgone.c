/* PeekMessage( PM_NOREMOVE ) that never comes back.
 *
 *   peekgone.exe [SECONDS] [THREADS]     messages for a window that is just being destroyed
 *   peekgone.exe dde                     a DDE command without content, followed by one that has some
 *
 * The first: one thread creates and destroys windows and looks for messages without removing them, as the idle loops of MFC and of many
 * other programs do. Other threads touch the same windows meanwhile: they change the opacity, for which Wine posts an internal
 * message to the window's thread, and they post messages of their own.
 *
 * Wrong is: PeekMessage( PM_NOREMOVE ) that doesn't come back, and a message for a window that no longer exists. PostMessage
 * should have failed with ERROR_INVALID_WINDOW_HANDLE then.
 *
 * The second: Wine leaves out a DDE command that it can't unpack, but with PM_NOREMOVE it stayed in the queue and was found again.
 *
 * x86_64-w64-mingw32-gcc -O2 -Wall -o peekgone.exe peekgone.c -luser32
 */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static HWND volatile current;
static LONG volatile stop, posted, layered;
static LONG volatile round_no, inside;

static DWORD WINAPI touch( void *arg )
{
    BOOL opacity = (INT_PTR)arg % 2 == 0;

    while (!stop)
    {
        HWND hwnd = current;

        if (!hwnd) continue;
        if (opacity)
        {
            if (SetLayeredWindowAttributes( hwnd, 0, 255, LWA_ALPHA )) InterlockedIncrement( &layered );
        }
        else if (PostMessageA( hwnd, WM_USER, 0, 0 )) InterlockedIncrement( &posted );
    }
    return 0;
}

static DWORD WINAPI watch( void *arg )
{
    LONG last = -1;

    for (;;)
    {
        Sleep( 5000 );
        if (inside && round_no == last)
        {
            printf( "HANGS: PeekMessage( PM_NOREMOVE ) in round %ld has not come back for 5 s\n", last );
            fflush( stdout );
            TerminateProcess( GetCurrentProcess(), 1 );
        }
        last = round_no;
    }
    return 0;
}

static int dde(void)
{
    HWND hwnd = CreateWindowExA( 0, "peekgone", "", WS_POPUP, 0, 0, 10, 10, 0, 0, 0, NULL );
    HGLOBAL mem = GlobalAlloc( GMEM_MOVEABLE | GMEM_DDESHARE, 16 );
    int i, commands = 0;
    MSG msg;

    strcpy( GlobalLock( mem ), "[open()]" );
    GlobalUnlock( mem );
    SetLastError( 0 );
    printf( "empty command posted: %d, error %lu\n", PostMessageA( hwnd, WM_DDE_EXECUTE, (WPARAM)hwnd, 0 ), GetLastError() );
    printf( "command posted: %d\n", PostMessageA( hwnd, WM_DDE_EXECUTE, (WPARAM)hwnd, (LPARAM)mem ));
    PostMessageA( hwnd, WM_USER, 0, 0 );
    fflush( stdout );

    for (i = 0; i < 20; i++)
    {
        inside = 1;
        if (!PeekMessageA( &msg, 0, 0, 0, PM_NOREMOVE )) break;
        inside = 0;
        InterlockedIncrement( &round_no );
        printf( "looked at %04x, lParam %s; ", msg.message, msg.lParam ? "set" : "0" );
        if (!PeekMessageA( &msg, 0, 0, 0, PM_REMOVE )) { printf( "nothing to take\n" ); break; }
        printf( "took %04x, lParam %s\n", msg.message, msg.lParam ? "set" : "0" );
        if (msg.message == WM_DDE_EXECUTE && msg.lParam)
        {
            const char *text = GlobalLock( (HGLOBAL)msg.lParam );
            commands += text && !strcmp( text, "[open()]" );
            GlobalUnlock( (HGLOBAL)msg.lParam );
        }
        if (msg.message == WM_USER) break;
    }
    printf( "%d command arrived with its text: %s\n", commands, commands == 1 ? "right" : "WRONG" );
    return commands != 1;
}

int main( int argc, char **argv )
{
    int i, seconds = argc > 1 ? atoi( argv[1] ) : 20, threads = argc > 2 ? atoi( argv[2] ) : 4;
    LONG gone = 0, seen = 0;
    DWORD start = GetTickCount();
    WNDCLASSA cls = {.lpfnWndProc = DefWindowProcA, .lpszClassName = "peekgone", .hInstance = GetModuleHandleA( NULL )};
    MSG msg;

    RegisterClassA( &cls );
    PeekMessageA( &msg, 0, 0, 0, PM_NOREMOVE );
    if (argc > 1 && !strcmp( argv[1], "dde" ))
    {
        CloseHandle( CreateThread( NULL, 0, watch, NULL, 0, NULL ));
        return dde();
    }
    for (i = 0; i < threads; i++) CloseHandle( CreateThread( NULL, 0, touch, (void *)(INT_PTR)i, 0, NULL ));
    CloseHandle( CreateThread( NULL, 0, watch, NULL, 0, NULL ));

    while (GetTickCount() - start < seconds * 1000)
    {
        HWND hwnd = CreateWindowExA( WS_EX_LAYERED, "peekgone", "", WS_POPUP, 0, 0, 10, 10, 0, 0, 0, NULL );

        current = hwnd;
        for (i = round_no % 50; i; i--) YieldProcessor();
        DestroyWindow( hwnd );
        current = 0;

        inside = 1;
        while (PeekMessageA( &msg, 0, 0, 0, PM_NOREMOVE ))
        {
            GetMessageA( &msg, 0, 0, 0 );
            seen++;
            if (msg.message == WM_USER && !IsWindow( msg.hwnd )) gone++;
        }
        inside = 0;
        InterlockedIncrement( &round_no );
    }
    stop = 1;
    printf( "%ld windows, opacity changed %ld times, %ld messages posted, %ld arrived: %ld of them for a window that was gone\n",
            round_no, layered, posted, seen, gone );
    return gone != 0;
}
