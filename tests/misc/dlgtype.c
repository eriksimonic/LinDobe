/* dlgtype.c: which file type and name does a program get from a file dialog?
 *   dlgtype save|open|isave|iopen FOLDER [NAME] [INDEX]
 * Types: 1 "Photo" *.png, 2 "Photo" *.jpg;*.jpeg (the same name on purpose), 3 "Drawing" *.svg, 4 "All" *.*; default extension png.
 * GetSaveFileName/GetOpenFileName print nFilterIndex, IFileDialog GetFileTypeIndex.
 * Build: x86_64-w64-mingw32-gcc -municode -o dlgtype.exe dlgtype.c -lole32 -lshell32 -lcomdlg32 -luuid */
#define COBJMACROS
#include <windows.h>
#include <shobjidl.h>
#include <commdlg.h>
#include <stdio.h>

static const char *u8( const WCHAR *str )
{
    static char buf[4096];
    WideCharToMultiByte( CP_UTF8, 0, str, -1, buf, sizeof(buf), NULL, NULL );
    return buf;
}

int wmain( int argc, WCHAR **argv )
{
    static const COMDLG_FILTERSPEC types[] = { { L"Photo", L"*.png" }, { L"Photo", L"*.jpg;*.jpeg" }, { L"Drawing", L"*.svg" }, { L"All", L"*.*" } };
    const WCHAR *mode = argc > 1 ? argv[1] : L"save", *folder = argc > 2 ? argv[2] : L"C:\\", *name = argc > 3 ? argv[3] : L"";
    WCHAR buf[4096] = {0}, *str = NULL;
    UINT index = argc > 4 ? _wtoi( argv[4] ) : 1;
    HWND hwnd = CreateWindowW( L"Static", L"dlgtype owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 500, 300, 0, 0, 0, 0 );

    CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );
    if (mode[0] != 'i')
    {
        OPENFILENAMEW ofn = { .lStructSize = sizeof(ofn), .hwndOwner = hwnd, .lpstrFile = buf, .nMaxFile = 4096, .nFilterIndex = index,
                              .lpstrFilter = L"Photo\0*.png\0Photo\0*.jpg;*.jpeg\0Drawing\0*.svg\0All\0*.*\0", .lpstrInitialDir = folder,
                              .lpstrDefExt = L"png", .Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT };
        BOOL ret;
        wcscpy( buf, name );
        ret = mode[0] == 's' ? GetSaveFileNameW( &ofn ) : GetOpenFileNameW( &ofn );
        printf( "ret %d, type %lu, name at %d, extension at %d, %s\n", ret, ofn.nFilterIndex, ofn.nFileOffset, ofn.nFileExtension, u8( buf ));
    }
    else
    {
        IFileDialog *dlg = NULL;
        IShellItem *item = NULL;
        HRESULT hr = CoCreateInstance( mode[1] == 's' ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                       &IID_IFileDialog, (void **)&dlg );
        if (hr) return printf( "create %08lx\n", hr );
        IFileDialog_SetFileTypes( dlg, 4, types );
        IFileDialog_SetFileTypeIndex( dlg, index );
        IFileDialog_SetDefaultExtension( dlg, L"png" );
        if (!SHCreateItemFromParsingName( folder, NULL, &IID_IShellItem, (void **)&item )) IFileDialog_SetFolder( dlg, item );
        if (name[0]) IFileDialog_SetFileName( dlg, name );
        hr = IFileDialog_Show( dlg, hwnd );
        IFileDialog_GetFileTypeIndex( dlg, &index );
        if (!hr && !IFileDialog_GetResult( dlg, &item )) IShellItem_GetDisplayName( item, SIGDN_FILESYSPATH, &str );
        printf( "show %08lx, type %u, %s\n", hr, index, str ? u8( str ) : "" );
    }
    return 0;
}
