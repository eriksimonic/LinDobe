/* The icon of a file type whose number has five characters or more: asking for it closed a handle of the program.
 *
 * Wine's shell32 read the number into a buffer of five characters and wrote the end of the text behind it, into the handle of
 * the open registry key. So it closed another handle: 0x800 instead of 0x868, an event, a file or a thread of the program. After
 * Effects' types have such numbers (-1001 to -1017), InDesign's have negative ones without the sign (4294967106 for -190).
 * It happens in every list of files with icons, as in Wine's Open dialog.
 *
 *   x86_64-w64-mingw32-gcc -o iconkey.exe iconkey.c -lshell32 -lole32
 *   wine iconkey.exe            (makes a file type of its own and removes it)
 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>

static int fails;

static void check(BOOL ok, const char *what, const char *type)
{
    printf("%s %-26s %s\n", ok ? "ok  :" : "FAIL:", type, what);
    fails += !ok;
}

static void set(const char *key, const char *value, DWORD kind)
{
    HKEY k; char user[200];
    if (RegCreateKeyExA(HKEY_CLASSES_ROOT, key, 0, 0, 0, KEY_ALL_ACCESS, 0, &k, 0))     /* Windows without administrator rights */
    {
        sprintf(user, "Software\\Classes\\%s", key);
        RegCreateKeyExA(HKEY_CURRENT_USER, user, 0, 0, 0, KEY_ALL_ACCESS, 0, &k, 0);
    }
    RegSetValueExA(k, 0, 0, kind, (const BYTE *)value, strlen(value) + 1);
    RegCloseKey(k);
}

int main(void)
{
    static const struct { const char *icon, *path; int number; DWORD kind; } types[] =
    {
        { "C:\\windows\\x.dll,7", "C:\\windows\\x.dll", 7, REG_SZ },
        { "C:\\windows\\x.dll,-190", "C:\\windows\\x.dll", -190, REG_SZ },
        { "C:\\windows\\x.dll,-1001", "C:\\windows\\x.dll", -1001, REG_SZ },
        { "\"C:\\windows\\x y.dll\",-1017", "C:\\windows\\x y.dll", -1017, REG_SZ },
        { "C:\\windows\\x.dll,-32512", "C:\\windows\\x.dll", -32512, REG_SZ },
        { "C:\\windows\\x.dll,4294967106", "C:\\windows\\x.dll", -190, REG_SZ },
        { "C:\\windows\\x.dll", "C:\\windows\\x.dll", 0, REG_SZ },
        { "%ProgramFiles%\\x.dll,-1001", NULL, -1001, REG_EXPAND_SZ },
    };
    static HANDLE events[2000];
    char expanded[MAX_PATH], file[MAX_PATH], text[MAX_PATH + 60]; int i, j, by;
    SHFILEINFOA info; DWORD before, after, flags;

    ExpandEnvironmentStringsA("%ProgramFiles%\\x.dll", expanded, MAX_PATH);
    CoInitialize(NULL);
    SHGetFileInfoA("C:\\windows", 0, &info, sizeof(info), SHGFI_ICONLOCATION);     /* loads what it needs only once */
    for (i = 0; i < ARRAYSIZE(events); i++) events[i] = CreateEventA(0, 0, 0, 0);  /* our own handles all around */
    for (i = 0; i < 2000; i += 97) { CloseHandle(events[i]); events[i] = 0; }      /* gaps for the key */
    for (i = 0; i < ARRAYSIZE(types); i++)
        for (by = 0; by < 2; by++)     /* by the file itself, by its name only */
        {
            HANDLE f; int lost = 0; const char *path = types[i].path ? types[i].path : expanded;
            set(".lindobetest", "LinDobeTest.File", REG_SZ);
            set("LinDobeTest.File\\DefaultIcon", types[i].icon, types[i].kind);
            GetTempPathA(MAX_PATH, file); strcat(file, "iconkey.lindobetest");
            f = CreateFileA(file, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); CloseHandle(f);
            memset(&info, 0, sizeof(info));
            GetProcessHandleCount(GetCurrentProcess(), &before);
            for (j = 0; j < 40; j++)
                SHGetFileInfoA(file, FILE_ATTRIBUTE_NORMAL, &info, sizeof(info), SHGFI_ICONLOCATION | (by ? SHGFI_USEFILEATTRIBUTES : 0));
            GetProcessHandleCount(GetCurrentProcess(), &after);
            for (j = 0; j < ARRAYSIZE(events); j++)
                if (events[j] && !GetHandleInformation(events[j], &flags)) { lost++; events[j] = CreateEventA(0, 0, 0, 0); }
            sprintf(text, "%s: %d, %s", by ? "by its name" : "the file", info.iIcon, info.szDisplayName);
            check(info.iIcon == types[i].number && !lstrcmpiA(info.szDisplayName, path), text, types[i].icon);
            sprintf(text, "%d of our own handles closed, %+d open", lost, (int)(after - before));
            check(!lost && after - before < 5, text, types[i].icon);
        }
    DeleteFileA(file);
    RegDeleteTreeA(HKEY_CLASSES_ROOT, "LinDobeTest.File"); RegDeleteTreeA(HKEY_CLASSES_ROOT, ".lindobetest");
    printf("%d of %d checks failed\n", fails, (int)ARRAYSIZE(types) * 4);
    return fails;
}
