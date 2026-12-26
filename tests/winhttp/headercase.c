/* headercase.c: how WinHTTP and WinINet spell the header names of an answer (raw headers), with a server of its own.
 * x86_64-w64-mingw32-gcc -O2 -o headercase.exe headercase.c -lwinhttp -lwininet -lws2_32
 * Run it on Windows and in Wine and compare the output. */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>

/* winhttp.h and wininet.h can't be included together */
typedef void *HINT;
__declspec(dllimport) HINT WINAPI WinHttpOpen(const WCHAR*,DWORD,const WCHAR*,const WCHAR*,DWORD);
__declspec(dllimport) HINT WINAPI WinHttpConnect(HINT,const WCHAR*,WORD,DWORD);
__declspec(dllimport) HINT WINAPI WinHttpOpenRequest(HINT,const WCHAR*,const WCHAR*,const WCHAR*,const WCHAR*,const WCHAR**,DWORD);
__declspec(dllimport) BOOL WINAPI WinHttpSendRequest(HINT,const WCHAR*,DWORD,void*,DWORD,DWORD,DWORD_PTR);
__declspec(dllimport) BOOL WINAPI WinHttpReceiveResponse(HINT,void*);
__declspec(dllimport) BOOL WINAPI WinHttpQueryHeaders(HINT,DWORD,const WCHAR*,void*,DWORD*,DWORD*);
__declspec(dllimport) BOOL WINAPI WinHttpCloseHandle(HINT);
__declspec(dllimport) HINT WINAPI InternetOpenA(const char*,DWORD,const char*,const char*,DWORD);
__declspec(dllimport) HINT WINAPI InternetOpenUrlA(HINT,const char*,const char*,DWORD,DWORD,DWORD_PTR);
__declspec(dllimport) BOOL WINAPI HttpQueryInfoA(HINT,DWORD,void*,DWORD*,DWORD*);
__declspec(dllimport) BOOL WINAPI InternetCloseHandle(HINT);

static const char *names[] = { "mime-version","content-type","content-transfer-encoding","content-id","content-description",
 "content-language","allow","public","date","expires","last-modified","message-id","uri","derived-from","cost","link","pragma",
 "status","accept","accept-charset","accept-encoding","accept-language","authorization","forwarded","from",
 "if-modified-since","orig-uri","referer","retry-after","server","title","user-agent","www-authenticate","proxy-authenticate",
 "accept-ranges","set-cookie","cookie","refresh","content-disposition","age","cache-control","content-base","content-location",
 "content-md5","content-range","etag","host","if-match","if-none-match","if-range","if-unmodified-since","max-forwards",
 "proxy-authorization","range","upgrade","vary","via","warning","expect","proxy-connection","unless-modified-since",
 "proxy-support","authentication-info","passport-urls","passport-config","echo-request","echo-reply","strict-transport-security",
 "keep-alive","p3p","x-content-type-options","x-frame-options","x-xss-protection","access-control-allow-origin",
 "content-security-policy","x-ua-compatible","alt-svc","trailer","te","set-cookie2","x-powered-by","referrer-policy","dav","ms-author-via",
 "sec-websocket-accept","sec-websocket-protocol","sec-websocket-version","sec-websocket-extensions","sec-websocket-key","http2-settings",
 "location","content-encoding","x-ffc-env","x-test-one", NULL };

static const char odd[] = "HTTP/1.1 200 OK\r\ncontent-length: 2\r\nCONTENT-TYPE:text/plain\r\ncontent-language :  en  \r\nvary: a\r\nVARY: b\r\nVary: c\r\n"
 "X-FOO: 1\r\nx-foo: 2\r\nsET-cOOKIE: a=1\r\nset-cookie: b=2\r\netag: \"x\"\r\nContent-md5: y\r\nwww-Authenticate: z\r\ndate:Sat, 26 Dec 2026 00:00:00 GMT\r\nconnection: close\r\n\r\nok";
static const char chunk[] = "HTTP/1.1 200 OK\r\ntransfer-encoding: chunked\r\ncontent-type: text/plain\r\nconnection: close\r\nx-last: 1\r\n\r\n2\r\nok\r\n0\r\n\r\n";
static const char lower[] = "http/1.1 200 ok\r\ncontent-length: 2\r\nconnection: close\r\n\r\nok";
static char all[16384]; static WORD port;

static DWORD WINAPI server(void *arg)
{
    SOCKET l = *(SOCKET *)arg, s; char b[8192]; int n, k; const char *r;
    while ((s = accept(l, NULL, NULL)) != INVALID_SOCKET)
    {
        for (n = 0; n < (int)sizeof(b) - 1 && (k = recv(s, b + n, sizeof(b) - 1 - n, 0)) > 0; ) { n += k; b[n] = 0; if (strstr(b, "\r\n\r\n")) break; }
        r = strstr(b, " /odd") ? odd : strstr(b, " /chunk") ? chunk : strstr(b, " /lower") ? lower : all;
        send(s, r, (int)strlen(r), 0); shutdown(s, SD_SEND); while (recv(s, b, sizeof(b), 0) > 0) ; closesocket(s);
    }
    return 0;
}

static void winhttp(const WCHAR *path)
{
    static WCHAR buf[16384], v[256]; DWORD n = sizeof(buf), i, idx; HINT s, c, r;
    static const WCHAR *ask[] = { L"content-encoding", L"Content-Encoding", L"vary", L"X-Foo", L"Set-Cookie" };
    s = WinHttpOpen(L"t", 1, NULL, NULL, 0); c = WinHttpConnect(s, L"127.0.0.1", port, 0); r = WinHttpOpenRequest(c, L"GET", path, NULL, NULL, NULL, 0);
    printf("--- winhttp %ls\n", path);
    if (!WinHttpSendRequest(r, NULL, 0, NULL, 0, 0, 0) || !WinHttpReceiveResponse(r, NULL)) { printf("failed %lu\n", GetLastError()); goto end; }
    if (WinHttpQueryHeaders(r, 22, NULL, buf, &n, NULL)) printf("%ls", buf); else printf("raw headers failed %lu\n", GetLastError());
    for (i = 0; i < 5; i++) for (idx = 0;;) { n = sizeof(v); if (!WinHttpQueryHeaders(r, 65535, ask[i], v, &n, &idx)) break; printf("custom %ls = <%ls> %lu bytes\n", ask[i], v, n); }
end: WinHttpCloseHandle(r); WinHttpCloseHandle(c); WinHttpCloseHandle(s);
}

static void wininet(const char *path)
{
    static char buf[16384], url[64]; DWORD n = sizeof(buf); HINT s, r; sprintf(url, "http://127.0.0.1:%u%s", port, path);
    s = InternetOpenA("t", 1, NULL, NULL, 0); printf("--- wininet %s\n", path);
    if (!(r = InternetOpenUrlA(s, url, NULL, 0, 0x84000000|0x00200000|0x00080000, 0))) { printf("failed %lu\n", GetLastError()); return; }
    if (HttpQueryInfoA(r, 22, buf, &n, NULL)) printf("%s", buf); else printf("raw headers failed %lu\n", GetLastError());
    InternetCloseHandle(r); InternetCloseHandle(s);
}

int main(void)
{
    WSADATA w; SOCKET l; struct sockaddr_in a = { AF_INET }; int len = sizeof(a), i; char *p = all;
    WSAStartup(0x202, &w); l = socket(AF_INET, SOCK_STREAM, 0); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    bind(l, (void *)&a, sizeof(a)); getsockname(l, (void *)&a, &len); port = ntohs(a.sin_port); listen(l, 9);
    p += sprintf(p, "HTTP/1.1 200 OK\r\n"); for (i = 0; names[i]; i++) p += sprintf(p, "%s: v%d\r\n", names[i], i);
    sprintf(p, "content-length: 2\r\nconnection: close\r\n\r\nok");
    CreateThread(NULL, 0, server, &l, 0, NULL);
    winhttp(L"/all"); winhttp(L"/odd"); winhttp(L"/chunk"); winhttp(L"/lower"); wininet("/all"); wininet("/odd"); wininet("/chunk"); wininet("/lower");
    return 0;
}
