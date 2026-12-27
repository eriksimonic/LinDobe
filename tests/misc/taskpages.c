/* taskpages.exe: a task dialog that turns its pages (TDM_NAVIGATE_PAGE), as a program with several steps does. The description
 * of each page is overwritten and freed right after the message, which .NET's TaskDialog does. Checked on every page: whose
 * callback hears of it, the timer, the window's title, whether Close is in its menu, and which button ended it.
 * Prints one line per check that is wrong and their number. Needs taskpages.manifest (common controls 6). "slow" waits two
 * seconds on each page, for a look at it.
 * x86_64-w64-mingw32-windres taskpages.rc res.o; x86_64-w64-mingw32-gcc -O2 -Wall -o taskpages.exe taskpages.c res.o -lcomctl32 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>

#define PAGES 5
static int wrong, checks, page, ticks[PAGES + 1], navigated[PAGES + 1], hold = 3;

static void check(int ok, const char *text)
{
    checks++;
    if (ok) return;
    wrong++;
    printf("page %d: %s\n", page, text);
}

static HRESULT CALLBACK callback(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, LONG_PTR data);

static TASKDIALOGCONFIG *make_page(int number)
{
    struct { TASKDIALOGCONFIG config; TASKDIALOG_BUTTON button; WCHAR title[32], heading[64], text[128], name[16]; } *p;

    p = VirtualAlloc(NULL, sizeof(*p), MEM_COMMIT, PAGE_READWRITE);
    wsprintfW(p->title, L"Page %d", number);
    wsprintfW(p->heading, L"This is page %d", number);
    wsprintfW(p->text, L"%s", number % 2 ? L"A page that can be closed." : L"A page that can't be closed, with a bar.");
    lstrcpyW(p->name, L"Next");
    p->button.nButtonID = 100 + number;
    p->button.pszButtonText = p->name;
    p->config.cbSize = sizeof(p->config);
    p->config.dwFlags = TDF_CALLBACK_TIMER | (number % 2 ? TDF_ALLOW_DIALOG_CANCELLATION : TDF_SHOW_MARQUEE_PROGRESS_BAR);
    p->config.pszWindowTitle = number == PAGES ? NULL : p->title;      /* the last one: the program's name */
    p->config.pszMainInstruction = p->heading;
    p->config.pszContent = p->text;
    p->config.pButtons = &p->button;
    p->config.cButtons = 1;
    p->config.pfCallback = callback;
    p->config.lpCallbackData = number;
    return &p->config;
}

static HRESULT CALLBACK callback(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, LONG_PTR data)
{
    TASKDIALOGCONFIG *next;
    WCHAR title[MAX_PATH], expected[MAX_PATH], *name;

    if (msg == TDN_CREATED || msg == TDN_NAVIGATED)
    {
        if (msg == TDN_NAVIGATED) page = data;
        navigated[data]++;
        if (data % 2 == 0) SendMessageW(hwnd, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
    }
    if (msg == TDN_BUTTON_CLICKED) check(wparam == 100 + page, "another button than this page's was clicked");
    if (msg != TDN_TIMER) return msg == TDN_BUTTON_CLICKED && page < PAGES ? S_FALSE : S_OK;

    check(data == page, "the timer of another page");
    if (++ticks[data] != hold) return S_OK;
    GetWindowTextW(hwnd, title, ARRAYSIZE(title));
    wsprintfW(expected, L"Page %d", page);
    if (page == PAGES)
    {
        GetModuleFileNameW(NULL, expected, ARRAYSIZE(expected));
        for (name = expected + lstrlenW(expected); name[-1] != '\\';) name--;
    }
    check(!lstrcmpiW(title, page == PAGES ? name : expected), "wrong window title");
    check((GetMenuState(GetSystemMenu(hwnd, FALSE), SC_CLOSE, MF_BYCOMMAND) != (UINT)-1) == (page % 2), "Close in the window's menu");
    if (page == PAGES) { SendMessageW(hwnd, TDM_CLICK_BUTTON, 100 + page, 0); return S_OK; }
    next = make_page(page + 1);
    page++;
    SendMessageW(hwnd, TDM_NAVIGATE_PAGE, 0, (LPARAM)next);
    VirtualFree(next, 0, MEM_RELEASE);                                 /* reading it from now on would crash */
    return S_OK;
}

int main(int argc, char **argv)
{
    TASKDIALOGCONFIG *first;
    int button = 0, i;

    setvbuf(stdout, NULL, _IONBF, 0);
    SetProcessDPIAware();
    if (argc > 1) hold = 10;
    page = 1;
    first = make_page(1);
    check(TaskDialogIndirect(first, &button, NULL, NULL) == S_OK, "TaskDialogIndirect failed");
    check(button == 100 + PAGES, "ended with another button");
    for (i = 1; i <= PAGES; i++) { page = i; check(ticks[i] >= hold, "too few timer calls"); check(navigated[i] == 1, "not announced once"); }
    printf("%d of %d checks wrong\n", wrong, checks);
    return wrong;
}
