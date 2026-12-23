/* tmpfilemt [THREADS] [ROUNDS]: every tmpfile() must be a file of its own, also when several threads ask at once */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int rounds = 200; static LONG failed, mixed, total;
static DWORD WINAPI th(void *a)
{
    int r; char w[4096], b[4096]; memset(w, 'A' + (int)(INT_PTR)a, sizeof(w));
    for (r = 0; r < rounds; r++)
    {
        FILE *f = tmpfile(); size_t n;
        InterlockedIncrement(&total);
        if (!f) { InterlockedIncrement(&failed); continue; }
        fwrite(w, 1, sizeof(w), f); fflush(f); Sleep(0); rewind(f);
        n = fread(b, 1, sizeof(b), f);
        if (n != sizeof(b) || memcmp(w, b, sizeof(b))) InterlockedIncrement(&mixed);
        fclose(f);
    }
    return 0;
}
int main(int c, char **v)
{
    HANDLE h[26]; int i, n = c > 1 ? atoi(v[1]) : 8; if (c > 2) rounds = atoi(v[2]);
    for (i = 0; i < n; i++) h[i] = CreateThread(NULL, 0, th, (void *)(INT_PTR)i, 0, NULL);
    WaitForMultipleObjects(n, h, TRUE, INFINITE);
    printf("%d threads: %ld files, %ld not created, %ld with foreign data\n", n, total, failed, mixed);
    return failed || mixed;
}
