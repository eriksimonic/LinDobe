/* hostdlg.c: programs' ways to show files in Explorer and to ask for a file, for patches 0911 and 0912.
 *   hostdlg show FILE        SHOpenFolderAndSelectItems
 *   hostdlg select FILE      explorer.exe /select,"FILE"
 *   hostdlg dir FOLDER       ShellExecute "open" on a folder
 *   hostdlg open|multi|save  FOLDER [NAME]   GetOpenFileName / GetSaveFileName, default extension txt
 *   hostdlg iopen|ifolder|isave FOLDER [NAME]   IFileDialog
 * A window owns the dialogs and repaints a counter every 100 ms; the longest gap is printed, so a program that
 * stops handling messages while the dialog is open shows up.
 * Build: x86_64-w64-mingw32-gcc -municode -o hostdlg.exe hostdlg.c -lole32 -lshell32 -lcomdlg32 -lgdi32 -luuid */
#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <commdlg.h>
#include <stdio.h>

static DWORD last, gap, ticks;

static const char *u8( const WCHAR *str )
{
    static char buf[4096];
    WideCharToMultiByte( CP_UTF8, 0, str, -1, buf, sizeof(buf), NULL, NULL );
    return buf;
}

static LRESULT CALLBACK proc( HWND hwnd, UINT msg, WPARAM wp, LPARAM lp )
{
    if (msg == WM_TIMER)
    {
        DWORD now = GetTickCount();
        if (last && now - last > gap) gap = now - last;
        last = now;
        ticks++;
    }
    return DefWindowProcW( hwnd, msg, wp, lp );
}

int wmain( int argc, WCHAR **argv )
{
    WNDCLASSW wc = { .lpfnWndProc = proc, .lpszClassName = L"hostdlg", .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1) };
    const WCHAR *mode = argc > 1 ? argv[1] : L"", *path = argc > 2 ? argv[2] : L"C:\\", *name = argc > 3 ? argv[3] : L"";
    WCHAR buf[4096] = {0}, cmd[1024];
    HRESULT hr = 0;
    HWND hwnd;

    CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );
    if (!wcscmp( mode, L"show" ))
    {
        ITEMIDLIST *pidl = NULL;
        hr = SHParseDisplayName( path, NULL, &pidl, 0, NULL );
        if (!hr)
        {
            ITEMIDLIST *parent = ILClone( pidl );
            const ITEMIDLIST *child = ILFindLastID( pidl );
            ILRemoveLastID( parent );
            hr = SHOpenFolderAndSelectItems( parent, 1, &child, 0 );
        }
        printf( "show hr %08lx\n", hr );
        return 0;
    }
    if (!wcscmp( mode, L"select" ))
    {
        swprintf( cmd, 1024, L"/select,\"%ls\"", path );
        printf( "select %d\n", (int)(INT_PTR)ShellExecuteW( NULL, L"open", L"explorer.exe", cmd, NULL, SW_SHOW ));
        return 0;
    }
    if (!wcscmp( mode, L"dir" ))
    {
        printf( "dir %d\n", (int)(INT_PTR)ShellExecuteW( NULL, L"open", path, NULL, NULL, SW_SHOW ));
        return 0;
    }

    RegisterClassW( &wc );
    hwnd = CreateWindowW( L"hostdlg", L"hostdlg owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 500, 300, 0, 0, 0, 0 );
    SetTimer( hwnd, 1, 100, NULL );
    if (mode[0] != 'i')
    {
        OPENFILENAMEW ofn = { .lStructSize = sizeof(ofn), .hwndOwner = hwnd, .lpstrFile = buf, .nMaxFile = 4096,
                              .lpstrFilter = L"Text files\0*.txt\0All files\0*.*\0", .nFilterIndex = 1, .lpstrInitialDir = path,
                              .lpstrDefExt = L"txt", .Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT };
        BOOL ret;
        wcscpy( buf, name );
        if (!wcscmp( mode, L"multi" )) ofn.Flags |= OFN_ALLOWMULTISELECT;
        ret = mode[0] == 's' ? GetSaveFileNameW( &ofn ) : GetOpenFileNameW( &ofn );
        printf( "ret %d err %lx offset %d\n", ret, CommDlgExtendedError(), ofn.nFileOffset );
        if (ret) for (WCHAR *p = buf; *p; p += wcslen( p ) + 1) { printf( "file %s\n", u8( p )); if (wcscmp( mode, L"multi" )) break; }
    }
    else
    {
        IFileDialog *dlg = NULL;
        IShellItem *item = NULL;
        WCHAR *str = NULL;
        hr = CoCreateInstance( mode[1] == 's' ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                               &IID_IFileDialog, (void **)&dlg );
        if (hr) return printf( "create %08lx\n", hr );
        if (!wcscmp( mode, L"ifolder" )) IFileDialog_SetOptions( dlg, FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM );
        if (!SHCreateItemFromParsingName( path, NULL, &IID_IShellItem, (void **)&item )) IFileDialog_SetFolder( dlg, item );
        if (name[0]) IFileDialog_SetFileName( dlg, name );
        if (mode[1] == 's') IFileDialog_SetDefaultExtension( dlg, L"txt" );
        hr = IFileDialog_Show( dlg, hwnd );
        printf( "show %08lx\n", hr );
        if (!hr && !IFileDialog_GetResult( dlg, &item ) && !IShellItem_GetDisplayName( item, SIGDN_FILESYSPATH, &str ))
            printf( "file %s attr %lx\n", u8( str ), GetFileAttributesW( str ));
    }
    printf( "owner enabled %d, %lu ticks, longest gap %lu ms\n", IsWindowEnabled( hwnd ), ticks, gap );
    return 0;
}
