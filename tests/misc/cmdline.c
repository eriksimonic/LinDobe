/* What a program sees of its own command line, and what CommandLineToArgvW makes of it.
 *
 * Explorer writes quotes around every file that it opens a program with. An app that is already open may get the whole line
 * from its second start and look for the quotes: Lightroom Classic ignores a photo without them.
 *
 *   x86_64-w64-mingw32-gcc -o cmdline.exe cmdline.c -lshell32
 *   WINE_QUOTE_FILES=1 wine cmdline.exe 'C:\a.txt'        "...\cmdline.exe" "C:\a.txt"
 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>

int main(void)
{
    const WCHAR *line = GetCommandLineW(); int i, count; WCHAR **args = CommandLineToArgvW(line, &count);
    printf("line: %ls\n", line);
    for (i = 1; i < count; i++) printf("%d: [%ls]\n", i, args[i]);
    return 0;
}
