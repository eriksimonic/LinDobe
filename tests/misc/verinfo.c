/* Reads the version info of a file N times, as Lightroom Classic does with Photoshop.exe at every star rating.
 * Prints the version, a checksum of the whole resource and the time per call pair, to compare builds and Windows.
 *
 * x86_64-w64-mingw32-gcc -O2 -o verinfo.exe verinfo.c -lversion
 * wine verinfo.exe FILE [N] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    int i, count = argc > 2 ? atoi(argv[2]) : 20;
    DWORD handle, size = 0, sum = 0, j;
    VS_FIXEDFILEINFO *info = NULL;
    LARGE_INTEGER freq, start, end;
    BYTE *data = NULL;
    UINT len;

    if (argc < 2 || count < 1) return printf("usage: verinfo FILE [N]\n"), 2;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    for (i = 0; i < count; i++)
    {
        if (!(size = GetFileVersionInfoSizeA(argv[1], &handle)))
            return printf("no version info, error %lu\n", GetLastError()), 1;
        free(data);
        data = calloc(1, size);
        if (!GetFileVersionInfoA(argv[1], 0, size, data))
            return printf("GetFileVersionInfo failed, error %lu\n", GetLastError()), 1;
    }
    QueryPerformanceCounter(&end);
    for (j = 0; j < size; j++) sum = sum * 31 + data[j];
    if (!VerQueryValueA(data, "\\", (void **)&info, &len)) return printf("no fixed info\n"), 1;
    printf("version %u.%u.%u.%u size %lu sum %08lx: %.2f ms per call pair (%d)\n",
           HIWORD(info->dwFileVersionMS), LOWORD(info->dwFileVersionMS), HIWORD(info->dwFileVersionLS),
           LOWORD(info->dwFileVersionLS), size, sum,
           (end.QuadPart - start.QuadPart) * 1000.0 / freq.QuadPart / count, count);
    return 0;
}
