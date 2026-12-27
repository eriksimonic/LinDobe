/* applypatch <mspatcha.dll | builtin> < list: applies each "patch|old|new" line from stdin with that DLL's
 * ApplyPatchToFileW and prints "ok <new>" or "err <code> <new>". Used to compare Wine's mspatcha with
 * Windows' own on Acrobat's update deltas; the result's CRC32 is checked afterwards. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef BOOL (WINAPI *apply_fn)(const WCHAR *, const WCHAR *, const WCHAR *, ULONG);

int wmain(int argc, WCHAR **argv)
{
    HMODULE dll;
    apply_fn apply;
    WCHAR line[3 * MAX_PATH + 8];
    int ok = 0, bad = 0;

    if (argc < 2) { fwprintf(stderr, L"usage: applypatch <dll|builtin> < list\n"); return 2; }
    dll = LoadLibraryW(wcscmp(argv[1], L"builtin") ? argv[1] : L"mspatcha.dll");
    if (!dll || !(apply = (apply_fn)GetProcAddress(dll, "ApplyPatchToFileW")))
    {
        fwprintf(stderr, L"cannot load %ls (%lu)\n", argv[1], GetLastError());
        return 2;
    }
    while (fgetws(line, ARRAYSIZE(line), stdin))
    {
        WCHAR *patch = line, *old, *new;
        line[wcscspn(line, L"\r\n")] = 0;
        if (!(old = wcschr(patch, '|')) || !(new = wcschr(old + 1, '|'))) continue;
        *old++ = 0; *new++ = 0;
        if (apply(patch, *old ? old : NULL, new, 0)) { wprintf(L"ok %ls\n", new); ok++; }
        else { wprintf(L"err %lu %ls\n", GetLastError(), new); bad++; }
        fflush(stdout);
    }
    fwprintf(stderr, L"%d ok, %d failed\n", ok, bad);
    return bad != 0;
}
