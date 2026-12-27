/* ask.exe: LinDobe's own questions in a window like the Adobe apps' dialogs, for commands that a double-click started (no
 * terminal to ask in). What to show arrives on its standard input, in UTF-8, one page per line, the fields separated by
 * tabs; "\n" in a field is a line break and "\\" a backslash:
 *   ask     HEADING  TEXT  BUTTON   a question with this button and Cancel; prints "yes" or "no"
 *   work    HEADING  TEXT           a moving bar until the next line
 *   done    HEADING  TEXT           a message with OK
 *   failed  HEADING  TEXT           the same with a warning sign
 * It ends when a question is declined, a message is closed, or the input ends while it asks or works. */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>

enum { ASK, WORK, DONE, FAILED };
struct page { int kind; WCHAR heading[512], text[2048], button[64]; };

#define ID_YES 100
static CRITICAL_SECTION lock;
static struct page pages[2], incoming;   /* the page on the screen and the one after it; the page read last */
static TASKDIALOGCONFIG configs[2];      /* theirs: Wine before patch 0358 reads the description of a page as long as it is shown */
static int current, waiting, ended, closing;

/* one field: up to the next tab or the end of the line; "&" doubled, or the dialog would underline the next letter */
static char *field(char *from, WCHAR *out, int size)
{
    char plain[4096];
    int n = 0, stop = (int)sizeof(plain) - 3;

    for (; *from && *from != '\t' && *from != '\n' && *from != '\r'; from++)
    {
        if (n >= stop) continue;
        if (*from == '\\' && from[1] == 'n') { plain[n++] = '\n'; from++; }
        else if (*from == '\\' && from[1] == '\\') { plain[n++] = '\\'; from++; }
        else if (*from == '&') { plain[n++] = '&'; plain[n++] = '&'; }
        else plain[n++] = *from;
    }
    plain[n] = 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, plain, -1, out, size)) out[size - 1] = 0;
    return *from == '\t' ? from + 1 : from;
}

static BOOL read_page(struct page *page)
{
    static const char *kinds[] = {"ask\t", "work\t", "done\t", "failed\t"};
    static char line[16384];
    char *p;
    int i;

    while (fgets(line, sizeof(line), stdin))
        for (i = 0; i < 4; i++)
        {
            if (strncmp(line, kinds[i], strlen(kinds[i]))) continue;
            memset(page, 0, sizeof(*page));
            page->kind = i;
            p = field(line + strlen(kinds[i]), page->heading, ARRAYSIZE(page->heading));
            p = field(p, page->text, ARRAYSIZE(page->text));
            field(p, page->button, ARRAYSIZE(page->button));
            return TRUE;
        }
    return FALSE;
}

static DWORD WINAPI reader(void *arg)
{
    struct page page;

    while (read_page(&page))
    {
        EnterCriticalSection(&lock);
        incoming = page;
        waiting = 1;
        LeaveCriticalSection(&lock);
    }
    ended = 1;
    return 0;
}

static void answer(const char *text)
{
    puts(text);
    fflush(stdout);
}

static HRESULT CALLBACK callback(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, LONG_PTR data);

static TASKDIALOGCONFIG *describe(int which)
{
    static TASKDIALOG_BUTTON yes;
    TASKDIALOGCONFIG *config = &configs[which];
    const struct page *page = &pages[which];

    memset(config, 0, sizeof(*config));
    config->cbSize = sizeof(*config);
    config->dwFlags = TDF_CALLBACK_TIMER;
    config->pszWindowTitle = L"LinDobe";
    config->pszMainInstruction = page->heading;
    config->pszContent = page->text;
    config->pfCallback = callback;
    switch (page->kind)
    {
    case ASK:
        yes.nButtonID = ID_YES;
        yes.pszButtonText = page->button;
        config->pButtons = &yes;
        config->cButtons = 1;
        config->dwCommonButtons = TDCBF_CANCEL_BUTTON;
        config->nDefaultButton = IDCANCEL;            /* Enter alone installs nothing */
        config->dwFlags |= TDF_ALLOW_DIALOG_CANCELLATION;
        break;
    case WORK:
        config->dwCommonButtons = TDCBF_CANCEL_BUTTON;
        config->dwFlags |= TDF_SHOW_MARQUEE_PROGRESS_BAR;
        break;
    default:
        config->dwCommonButtons = TDCBF_OK_BUTTON;
        config->dwFlags |= TDF_ALLOW_DIALOG_CANCELLATION;
        if (page->kind == FAILED) config->pszMainIcon = TD_WARNING_ICON;
    }
    return config;
}

static HRESULT CALLBACK callback(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, LONG_PTR data)
{
    const struct page *page = &pages[current];

    switch (msg)
    {
    case TDN_CREATED:
        SetForegroundWindow(hwnd);
        /* fall through */
    case TDN_NAVIGATED:
        if (page->kind != WORK) break;
        SendMessageW(hwnd, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 0);
        SendMessageW(hwnd, TDM_ENABLE_BUTTON, IDCANCEL, FALSE);
        break;
    case TDN_TIMER:
        EnterCriticalSection(&lock);
        if (waiting)
        {
            waiting = 0;
            current = !current;
            pages[current] = incoming;
            LeaveCriticalSection(&lock);
            SendMessageW(hwnd, TDM_NAVIGATE_PAGE, 0, (LPARAM)describe(current));
            break;
        }
        LeaveCriticalSection(&lock);
        if (ended && page->kind <= WORK && !closing)
        {
            closing = 1;
            SendMessageW(hwnd, TDM_ENABLE_BUTTON, IDCANCEL, TRUE);
            SendMessageW(hwnd, TDM_CLICK_BUTTON, IDCANCEL, 0);
        }
        break;
    case TDN_BUTTON_CLICKED:
        if (page->kind == ASK && !closing)
        {
            answer(wparam == ID_YES ? "yes" : "no");
            if (wparam != ID_YES) break;
            SendMessageW(hwnd, TDM_ENABLE_BUTTON, ID_YES, FALSE);
            SendMessageW(hwnd, TDM_ENABLE_BUTTON, IDCANCEL, FALSE);
            return S_FALSE;                           /* stays for the next page */
        }
        if (page->kind == WORK && !closing) return S_FALSE;
        break;
    }
    return S_OK;
}

int main(void)
{
    SetProcessDPIAware();
    InitializeCriticalSection(&lock);
    if (!read_page(&pages[0])) return 2;
    CloseHandle(CreateThread(NULL, 0, reader, NULL, 0, NULL));
    if (TaskDialogIndirect(describe(0), NULL, NULL, NULL) != S_OK) return 3;
    ExitProcess(0);                                   /* the reader may still wait for input */
}
