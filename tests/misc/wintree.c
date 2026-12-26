/* wintree.c : GetWindow and SetWindowPos in a window with many children, as Lightroom Classic uses them, and whether
 * GetWindow agrees with the order that EnumChildWindows (a server call) reports while windows are moved, hidden,
 * reparented and destroyed.
 * wintree.exe check [rounds] | speed
 * x86_64-w64-mingw32-gcc -O2 -o wintree.exe wintree.c -lgdi32 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 400
static HWND list[MAXN]; static int count; static HWND wanted;

static BOOL CALLBACK collect(HWND hwnd, LPARAM lp)
{
    if (GetAncestor(hwnd, GA_PARENT) == wanted && count < MAXN) list[count++] = hwnd;
    return TRUE;
}

static int check(HWND parent)
{
    HWND hwnd; int i, bad = 0;

    count = 0; wanted = parent;
    EnumChildWindows(parent, collect, 0);
    if (GetWindow(parent, GW_CHILD) != (count ? list[0] : 0)) bad++;
    for (i = 0, hwnd = GetWindow(parent, GW_CHILD); hwnd && i < count; hwnd = GetWindow(hwnd, GW_HWNDNEXT), i++)
    {
        if (hwnd != list[i]) bad++;
        if (GetWindow(hwnd, GW_HWNDPREV) != (i ? list[i - 1] : 0)) bad++;
        if (GetWindow(hwnd, GW_HWNDFIRST) != list[0] || GetWindow(hwnd, GW_HWNDLAST) != list[count - 1]) bad++;
        if (GetParent(hwnd) != parent) bad++;
    }
    if (hwnd || i != count) bad++;
    return bad;
}

static double now(void)
{
    LARGE_INTEGER c, f;
    QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f);
    return c.QuadPart * 1000.0 / f.QuadPart;
}

static HWND child(HWND parent, int i)
{
    return CreateWindowA("static", "", WS_CHILD | WS_VISIBLE, (i % 20) * 30, (i / 20) * 30, 28, 28, parent, 0, 0, NULL);
}

int main(int argc, char **argv)
{
    HWND top, a, b, kids[200], other; int i, j, bad = 0, rounds = argc > 2 ? atoi(argv[2]) : 3000; double t; MSG msg; long n = 0;

    top = CreateWindowA("static", "wintree", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 900, 700, 0, 0, 0, NULL);
    a = CreateWindowA("static", "", WS_CHILD | WS_VISIBLE, 0, 0, 640, 320, top, 0, 0, NULL);
    b = CreateWindowA("static", "", WS_CHILD | WS_VISIBLE, 0, 330, 640, 320, top, 0, 0, NULL);
    for (i = 0; i < 200; i++) kids[i] = child(a, i);
    while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);

    if (argc > 1 && !strcmp(argv[1], "check"))
    {
        srand(1);
        for (j = 0; j < rounds; j++)
        {
            i = rand() % 200; other = kids[rand() % 200];
            switch (rand() % 8)
            {
            case 0: SetWindowPos(kids[i], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); break;
            case 1: SetWindowPos(kids[i], HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); break;
            case 2: if (other != kids[i] && GetParent(other) == GetParent(kids[i])) SetWindowPos(kids[i], other, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); break;
            case 3: SetParent(kids[i], GetParent(kids[i]) == a ? b : a); break;
            case 4: ShowWindow(kids[i], IsWindowVisible(kids[i]) ? SW_HIDE : SW_SHOW); break;
            case 5: DestroyWindow(kids[i]); kids[i] = child(rand() % 2 ? a : b, i); break;
            case 6: BringWindowToTop(kids[i]); break;
            case 7: SetWindowPos(kids[i], HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); break;
            }
            if (j % 10 == 0) bad += check(a) + check(b) + check(top);
        }
        printf("check: %d rounds, %d differences\n", rounds, bad);
        return bad != 0;
    }
    t = now();
    while (now() - t < 2000) for (HWND h = GetWindow(a, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) n++;
    printf("GetWindow: %.2f us\n", 2000000.0 / n);
    n = 0; t = now();
    while (now() - t < 3000)
    {
        for (i = 0; i < 200; i++, n++) SetWindowPos(kids[i], 0, (i % 20) * 30 + (n / 200) % 2, (i / 20) * 30, 28, 28, SWP_NOZORDER | SWP_NOACTIVATE);
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
    }
    printf("SetWindowPos: %.1f us\n", 3000000.0 / n);
    {   /* the same with a window region, so that the surface has a shape */
        SetWindowRgn(top, CreateRoundRectRgn(0, 0, 900, 700, 20, 20), TRUE);
        n = 0; t = now();
        while (now() - t < 3000)
        {
            for (i = 0; i < 200; i++, n++) SetWindowPos(kids[i], 0, (i % 20) * 30 + (n / 200) % 2, (i / 20) * 30, 28, 28, SWP_NOZORDER | SWP_NOACTIVATE);
            while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        }
        printf("SetWindowPos, shaped window: %.1f us\n", 3000000.0 / n);
    }
    return 0;
}
