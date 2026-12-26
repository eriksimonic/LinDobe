/* linkdir.c DIR: what deleting and moving folder links does. DIR holds links made beforehand:
 *   Windows: tests/misc/linkdir.ps1 (junctions and symbolic links), Linux: ln -s, see linkdir.sh
 *   empty -> t_empty, full -> t_full (one file in it), dead -> a folder that is gone, move -> t_move, file -> t_file.txt,
 *   shell -> t_shell and tree/sub -> t_tree (one file in each)
 * x86_64-w64-mingw32-gcc -O2 -municode -o linkdir.exe linkdir.c -lshell32 */
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>

static WCHAR dir[MAX_PATH];
static const WCHAR *P( const WCHAR *n ) { static WCHAR b[8][600]; static int i; i = (i + 1) & 7; swprintf( b[i], 600, L"%ls\\%ls", dir, n ); return b[i]; }
static const char *there( const WCHAR *n )
{
    WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW( P(n), &d );
    if (h == INVALID_HANDLE_VALUE) return "gone";
    FindClose( h ); return (d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ? "link" : (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? "folder" : "file";
}
static void say( const char *what, BOOL r ) { DWORD e = r ? 0 : GetLastError(); printf( "%-52s %s", what, r ? "ok" : "failed" ); if (!r) printf( " %lu", e ); }

static BOOL shdel( const WCHAR *n )
{
    SHFILEOPSTRUCTW op = { NULL, FO_DELETE }; WCHAR from[600] = {0}; int r;
    lstrcpyW( from, P(n) ); op.pFrom = from; op.fFlags = FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    r = SHFileOperationW( &op ); SetLastError( r ); return !r;
}

int wmain( int argc, WCHAR **argv )
{
    if (argc < 2) return 1;
    lstrcpynW( dir, argv[1], MAX_PATH );
    printf( "seen: empty %s, full %s, dead %s, move %s, file %s\n", there(L"empty"), there(L"full"), there(L"dead"), there(L"move"), there(L"file") );
    say( "RemoveDirectory(link to an empty folder)", RemoveDirectoryW( P(L"empty") ) ); printf( " | link %s, target %s\n", there(L"empty"), there(L"t_empty") );
    say( "RemoveDirectory(link to a folder with a file)", RemoveDirectoryW( P(L"full") ) ); printf( " | link %s, target %s, its file %s\n", there(L"full"), there(L"t_full"), there(L"t_full\\a.txt") );
    CreateDirectoryW( P(L"new1"), NULL ); CreateDirectoryW( P(L"new2"), NULL );
    say( "MoveFile(folder, place of the first link)", MoveFileW( P(L"new1"), P(L"empty") ) ); printf( " | %s\n", there(L"empty") );
    say( "MoveFile(folder, dead link)", MoveFileW( P(L"new2"), P(L"dead") ) ); printf( " | %s\n", there(L"dead") );
    say( "CreateDirectory(dead link)", CreateDirectoryW( P(L"dead"), NULL ) ); printf( " | %s\n", there(L"dead") );
    say( "RemoveDirectory(dead link)", RemoveDirectoryW( P(L"dead") ) ); printf( " | %s\n", there(L"dead") );
    say( "MoveFile(link, other name)", MoveFileW( P(L"move"), P(L"moved") ) ); printf( " | old %s, new %s, target %s\n", there(L"move"), there(L"moved"), there(L"t_move") );
    say( "DeleteFile(a file through a folder link)", DeleteFileW( P(L"moved\\b.txt") ) ); printf( " | link %s, the file %s\n", there(L"moved"), there(L"t_move\\b.txt") );
    say( "SHFileOperation(delete a link to a folder)", shdel( L"shell" ) ); printf( " | link %s, target %s, its file %s\n", there(L"shell"), there(L"t_shell"), there(L"t_shell\\a.txt") );
    say( "SHFileOperation(delete a folder with a link in it)", shdel( L"tree" ) ); printf( " | folder %s, target %s, its file %s\n", there(L"tree"), there(L"t_tree"), there(L"t_tree\\a.txt") );
    say( "DeleteFile(link to a file)", DeleteFileW( P(L"file") ) ); printf( " | link %s, target %s\n", there(L"file"), there(L"t_file.txt") );
    return 0;
}
