/* pathellipsis.c : DrawText with DT_PATH_ELLIPSIS and DT_END_ELLIPSIS in ever narrower rectangles. When not even the
 * path's ellipsis fitted, user32 failed an assertion (Lightroom Classic in a narrow window). Prints how many calls
 * returned, "done" when none ended the program.
 * x86_64-w64-mingw32-gcc -O1 -o pathellipsis.exe pathellipsis.c -lgdi32 */
#include <windows.h>
#include <stdio.h>

int main(void)
{
    static const char *texts[] = { "C:\\Users\\name\\Pictures\\2026\\DSC_0001.NEF", "C:\\a\\b", "folder\\a long file name.txt",
                                   "D:\\Pictures\\", "no path at all" };
    HDC hdc = CreateCompatibleDC(0);
    int i, width, calls = 0;
    char buffer[MAX_PATH + 8];
    RECT rect;

    for (i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++)
        for (width = 300; width >= 0; width--)
        {
            strcpy(buffer, texts[i]);
            SetRect(&rect, 0, 0, width, 20);
            DrawTextA(hdc, buffer, -1, &rect, DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_END_ELLIPSIS | DT_MODIFYSTRING);
            calls++;
        }
    printf("done, %d calls\n", calls);
    return 0;
}
