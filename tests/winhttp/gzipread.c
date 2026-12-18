/* #164 winhttp check (patch 0261): x86_64-w64-mingw32-gcc -o wh.exe gzipread.c -lwinhttp; wine wh.exe <read size> <out file> [x = first read 100 bytes]; compare with curl --compressed */
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
int main(int argc, char **argv)
{
    DWORD flag = WINHTTP_DECOMPRESSION_FLAG_ALL, size, n, total = 0, chunk = atoi(argv[1]);
    HINTERNET s = WinHttpOpen(L"t", WINHTTP_ACCESS_TYPE_NO_PROXY, NULL, NULL, 0);
    HINTERNET c = WinHttpConnect(s, L"raw.githubusercontent.com", 443, 0);
    HINTERNET r = WinHttpOpenRequest(c, NULL, L"/wine-mirror/wine/wine-11.20/ANNOUNCE.md", NULL, NULL, NULL, WINHTTP_FLAG_SECURE);
    WCHAR hdr[8192]; char buf[65536]; FILE *f = fopen(argv[2], "wb");
    WinHttpSetOption(r, WINHTTP_OPTION_DECOMPRESSION, &flag, sizeof(flag));
    if (!WinHttpSendRequest(r, L"Accept-Encoding: gzip\r\n", -1, NULL, 0, 0, 0) || !WinHttpReceiveResponse(r, NULL)) { printf("request failed %lu\n", GetLastError()); return 1; }
    size = sizeof(hdr);
    WinHttpQueryHeaders(r, WINHTTP_QUERY_RAW_HEADERS_CRLF, NULL, hdr, &size, NULL);
    printf("raw headers have Content-Encoding: %s, Content-Length: %s\n", wcsstr(hdr, L"ontent-Encoding") ? "yes" : "no", wcsstr(hdr, L"ontent-Length") ? "yes" : "no");
    size = sizeof(hdr);
    printf("query Content-Encoding: %s\n", WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_ENCODING, NULL, hdr, &size, NULL) ? "found" : "not found");
    DWORD first = 1; for (;;) { n = 0; if (!WinHttpReadData(r, buf, (first && argc > 3) ? 100 : chunk, &n) || !n) break; fwrite(buf, 1, n, f); total += n; first = 0; }
    fclose(f); printf("read %lu bytes in %lu-byte reads\n", total, chunk);
    return 0;
}
