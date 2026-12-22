/* hovercard.c (#145): who is foreground/active/focus after the calls Acrobat makes to show a hover card.
 * A captioned window with an EDIT has the focus. "shadow" is an owned WS_POPUP, WS_EX_LAYERED|WS_EX_TRANSPARENT; "card" is an
 * owned plain WS_POPUP with a child. Also: the same steps with a plain popup, and what is left when the card goes.
 * x86_64-w64-mingw32-gcc -O2 -o hovercard.exe hovercard.c -luser32 -lgdi32 */
#include <windows.h>
#include <stdio.h>
static HWND mainw, edit, shadow, card, child, plain;
static const char *n(HWND h){ return !h ? "0" : h==mainw ? "main" : h==edit ? "edit" : h==shadow ? "shadow" : h==card ? "card" : h==child ? "card-child" : h==plain ? "plain" : "other"; }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m==WM_ACTIVATE) printf("    %s WM_ACTIVATE %d other %s\n", n(h), (int)LOWORD(w), n((HWND)l));
    if (m==WM_SETFOCUS) printf("    %s WM_SETFOCUS\n", n(h));
    if (m==WM_KILLFOCUS) printf("    %s WM_KILLFOCUS\n", n(h));
    if (m==WM_MOUSELEAVE) printf("    %s WM_MOUSELEAVE\n", n(h));
    return DefWindowProcA(h,m,w,l);
}
static void pump(int ms){ MSG m; DWORD e=GetTickCount()+ms; while (GetTickCount()<e){ while (PeekMessageA(&m,0,0,0,PM_REMOVE)){ TranslateMessage(&m); DispatchMessageA(&m);} Sleep(5);} }
static void st(const char *s){ pump(250); printf("%-58s fg %-7s active %-7s focus %s\n", s, n(GetForegroundWindow()), n(GetActiveWindow()), n(GetFocus())); fflush(stdout); }
static void reset(void){ SetForegroundWindow(mainw); SetFocus(edit); pump(200); }
int main(void)
{
    WNDCLASSA c={0}; c.lpfnWndProc=proc; c.hInstance=GetModuleHandleA(0); c.lpszClassName="hc"; c.hbrBackground=(HBRUSH)(COLOR_WINDOW+1); c.hCursor=LoadCursorA(0,(char*)IDC_ARROW); RegisterClassA(&c);
    mainw=CreateWindowExA(0,"hc","hovercard main",WS_OVERLAPPEDWINDOW|WS_VISIBLE,100,100,700,500,0,0,c.hInstance,0);
    edit=CreateWindowExA(0,"EDIT","",WS_CHILD|WS_VISIBLE|WS_BORDER,20,20,200,25,mainw,0,c.hInstance,0);
    shadow=CreateWindowExA(WS_EX_LAYERED|WS_EX_TRANSPARENT,"hc","",WS_POPUP|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,300,300,120,120,mainw,0,c.hInstance,0);
    SetLayeredWindowAttributes(shadow,0,128,LWA_ALPHA);
    card=CreateWindowExA(0,"hc","",WS_POPUP|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,400,200,300,250,mainw,0,c.hInstance,0);
    child=CreateWindowExA(0,"hc","",WS_CHILD|WS_VISIBLE,0,0,300,250,card,0,c.hInstance,0);
    plain=CreateWindowExA(0,"hc","",WS_POPUP|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,150,250,100,100,mainw,0,c.hInstance,0);
    pump(500); SetForegroundWindow(mainw); SetFocus(edit); st("start");
    ShowWindow(shadow,SW_SHOWNA); st("ShowWindow(shadow, SW_SHOWNA)");
    SetWindowPos(shadow,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE); st("BringWindowToTop(shadow), just shown");
    ShowWindow(card,SW_SHOWNOACTIVATE); st("ShowWindow(card, SW_SHOWNOACTIVATE)");
    SetFocus(child); st("SetFocus(card's child)");
    ShowWindow(shadow,SW_HIDE); st("hide shadow"); ShowWindow(card,SW_HIDE); st("hide card");
    reset(); ShowWindow(card,SW_SHOWNOACTIVATE); st("2: card shown from edit"); SetFocus(child); st("2: SetFocus(card's child)");
    DestroyWindow(card); card=child=0; st("2: destroy card");
    reset(); ShowWindow(plain,SW_SHOWNA); st("3: plain popup SW_SHOWNA"); BringWindowToTop(plain); st("3: BringWindowToTop(plain), already on top");
    reset(); ShowWindow(shadow,SW_SHOWNA); st("4: shadow shown again"); BringWindowToTop(plain); st("4: BringWindowToTop(plain), below shadow");
    return 0;
}
