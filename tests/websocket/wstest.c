/* websocket.dll: a client and a server handle talk to each other in memory (patch 0271).
 * x86_64-w64-mingw32-gcc -I<patched wine>/include -o wstest.exe wstest.c   (only websocket.h is needed); prints "done, 0 failures" */
#include <windows.h>
#include <stdio.h>
#include "websocket.h"
#define P(r,n,a) typedef r (WINAPI *t##n)a; static t##n p##n;
P(HRESULT,WebSocketCreateClientHandle,(PWEB_SOCKET_PROPERTY,ULONG,WEB_SOCKET_HANDLE*))
P(HRESULT,WebSocketCreateServerHandle,(PWEB_SOCKET_PROPERTY,ULONG,WEB_SOCKET_HANDLE*))
P(HRESULT,WebSocketBeginClientHandshake,(WEB_SOCKET_HANDLE,PCSTR*,ULONG,PCSTR*,ULONG,PWEB_SOCKET_HTTP_HEADER,ULONG,PWEB_SOCKET_HTTP_HEADER*,ULONG*))
P(HRESULT,WebSocketBeginServerHandshake,(WEB_SOCKET_HANDLE,PCSTR,PCSTR*,ULONG,PWEB_SOCKET_HTTP_HEADER,ULONG,PWEB_SOCKET_HTTP_HEADER*,ULONG*))
P(HRESULT,WebSocketEndClientHandshake,(WEB_SOCKET_HANDLE,PWEB_SOCKET_HTTP_HEADER,ULONG,ULONG*,ULONG*,ULONG*))
P(HRESULT,WebSocketEndServerHandshake,(WEB_SOCKET_HANDLE))
P(HRESULT,WebSocketSend,(WEB_SOCKET_HANDLE,WEB_SOCKET_BUFFER_TYPE,WEB_SOCKET_BUFFER*,PVOID))
P(HRESULT,WebSocketReceive,(WEB_SOCKET_HANDLE,WEB_SOCKET_BUFFER*,PVOID))
P(HRESULT,WebSocketGetAction,(WEB_SOCKET_HANDLE,WEB_SOCKET_ACTION_QUEUE,WEB_SOCKET_BUFFER*,ULONG*,WEB_SOCKET_ACTION*,WEB_SOCKET_BUFFER_TYPE*,PVOID*,PVOID*))
P(void,WebSocketCompleteAction,(WEB_SOCKET_HANDLE,PVOID,ULONG))
P(void,WebSocketDeleteHandle,(WEB_SOCKET_HANDLE))
static int bad; 
#define ok(c,...) do{ if(!(c)){bad++; printf("FAIL %d: ",__LINE__); printf(__VA_ARGS__); puts("");} }while(0)
struct end { WEB_SOCKET_HANDLE h; BYTE *wire; ULONG len; BYTE *got; ULONG gotlen; int frags, msgs, closes, sent; WEB_SOCKET_BUFFER_TYPE last; USHORT status; char reason[130]; HRESULT err; };
static ULONG chunk = 1000;
/* runs all actions of a; its output goes to b's wire */
static void pump(struct end *a, struct end *b)
{
  for (int guard=0; guard<100000; guard++) {
    WEB_SOCKET_BUFFER buf[2]; ULONG n=2, moved=0; WEB_SOCKET_ACTION act; WEB_SOCKET_BUFFER_TYPE t; PVOID app, ctx;
    HRESULT hr=pWebSocketGetAction(a->h, WEB_SOCKET_ALL_ACTION_QUEUE, buf,&n,&act,&t,&app,&ctx);
    if (FAILED(hr)) { a->err=hr; return; }
    if (act==WEB_SOCKET_NO_ACTION) return;
    if (act==WEB_SOCKET_SEND_TO_NETWORK_ACTION) { moved=min(buf[0].Data.ulBufferLength,chunk); memcpy(b->wire+b->len,buf[0].Data.pbBuffer,moved); b->len+=moved; }
    if (act==WEB_SOCKET_INDICATE_SEND_COMPLETE_ACTION) { a->sent++; ok(app==(void*)0x55,"send ctx %p",app); }
    if (act==WEB_SOCKET_RECEIVE_FROM_NETWORK_ACTION) {
      moved=min(min(buf[0].Data.ulBufferLength,a->len),chunk); memcpy(buf[0].Data.pbBuffer,a->wire,moved); memmove(a->wire,a->wire+moved,a->len-moved); a->len-=moved;
      pWebSocketCompleteAction(a->h,ctx,moved); if(!moved) return; continue; }
    if (act==WEB_SOCKET_INDICATE_RECEIVE_COMPLETE_ACTION) {
      ok(app==(void*)0x66,"recv ctx %p",app); a->last=t;
      if (t==WEB_SOCKET_CLOSE_BUFFER_TYPE) { a->closes++; a->status=buf[0].CloseStatus.usStatus; memcpy(a->reason,buf[0].CloseStatus.pbReason,buf[0].CloseStatus.ulReasonLength); }
      else { memcpy(a->got+a->gotlen,buf[0].Data.pbBuffer,buf[0].Data.ulBufferLength); a->gotlen+=buf[0].Data.ulBufferLength; if (t==0x80000000||t==0x80000002) a->msgs++; else a->frags++; }
      pWebSocketCompleteAction(a->h,ctx,0); if (t!=WEB_SOCKET_CLOSE_BUFFER_TYPE) pWebSocketReceive(a->h,NULL,(void*)0x66); continue; }
    pWebSocketCompleteAction(a->h,ctx,moved);
  }
  ok(0,"endless");
}
int main(void)
{
  HMODULE m=LoadLibraryA("websocket.dll");
#define G(n) p##n=(void*)GetProcAddress(m,#n); ok(!!p##n,#n);
  G(WebSocketCreateClientHandle)G(WebSocketCreateServerHandle)G(WebSocketBeginClientHandshake)G(WebSocketBeginServerHandshake)G(WebSocketEndClientHandshake)G(WebSocketEndServerHandshake)G(WebSocketSend)G(WebSocketReceive)G(WebSocketGetAction)G(WebSocketCompleteAction)G(WebSocketDeleteHandle)
  struct end c={0},s={0}; WEB_SOCKET_HTTP_HEADER *h,*r; ULONG n,rn,sel=9,en; HRESULT hr;
  c.wire=malloc(1<<20); s.wire=malloc(1<<20); c.got=malloc(1<<20); s.got=malloc(1<<20);
  /* the RFC's own example */
  WEB_SOCKET_HTTP_HEADER rq[]={{"Host",4,"x",1},{"upgrade",7,"websocket",9},{"Connection",10,"keep-alive, Upgrade",19},{"Sec-WebSocket-Key",17,"dGhlIHNhbXBsZSBub25jZQ==",24},{"Sec-WebSocket-Version",21,"13",2}};
  WEB_SOCKET_HANDLE x; pWebSocketCreateServerHandle(NULL,0,&x); hr=pWebSocketBeginServerHandshake(x,NULL,NULL,0,rq,5,&r,&rn); ok(hr==S_OK,"%lx",hr);
  int found=0; for(ULONG i=0;i<rn;i++) if(!strcmp(r[i].pcValue,"s3pPLMBiTxaQ9kYGzzhZRbK+xOo=")) found=1; ok(found,"accept"); pWebSocketDeleteHandle(x);
  PCSTR prot[]={"chat","super"};
  ok(!pWebSocketCreateClientHandle(NULL,0,&c.h),"c"); ok(!pWebSocketCreateServerHandle(NULL,0,&s.h),"s");
  hr=pWebSocketBeginClientHandshake(c.h,prot,2,NULL,0,NULL,0,&h,&n); ok(hr==S_OK&&n==5,"%lx %lu",hr,n);
  hr=pWebSocketBeginServerHandshake(s.h,"super",NULL,0,h,n,&r,&rn); ok(hr==S_OK&&rn==4,"%lx %lu",hr,rn);
  hr=pWebSocketEndClientHandshake(c.h,r,rn,NULL,&en,&sel); ok(hr==S_OK&&sel==1,"%lx %lu",hr,sel);
  ok(!pWebSocketEndServerHandshake(s.h),"es");
  pWebSocketReceive(c.h,NULL,(void*)0x66); pWebSocketReceive(s.h,NULL,(void*)0x66);
  static BYTE big[300000]; for(int i=0;i<300000;i+=3) memcpy(big+i,"\xe2\x82\xac",3);
  ULONG sizes[]={0,1,125,126,65535,65536,300000};
  for(int k=0;k<7;k++){ WEB_SOCKET_BUFFER b; b.Data.pbBuffer=big; b.Data.ulBufferLength=sizes[k]; WEB_SOCKET_BUFFER_TYPE t=k==6?0x80000000:0x80000002; s.gotlen=c.gotlen=0; s.msgs=c.msgs=0;
    pWebSocketSend(c.h,t,&b,(void*)0x55); pump(&c,&s); pump(&s,&c); ok(s.gotlen==sizes[k]&&!memcmp(s.got,big,sizes[k])&&s.msgs==1&&s.last==t,"c>s %lu got %lu msgs %d %x err %lx",sizes[k],s.gotlen,s.msgs,s.last,s.err);
    pWebSocketSend(s.h,t,&b,(void*)0x55); pump(&s,&c); pump(&c,&s); ok(c.gotlen==sizes[k]&&!memcmp(c.got,big,sizes[k])&&c.msgs==1,"s>c %lu got %lu",sizes[k],c.gotlen); }
  /* fragments with a ping in between */
  WEB_SOCKET_BUFFER b; b.Data.pbBuffer=(BYTE*)"ab"; b.Data.ulBufferLength=2; s.gotlen=0; s.msgs=s.frags=0; int sent=c.sent;
  pWebSocketSend(c.h,0x80000001,&b,(void*)0x55); pWebSocketSend(c.h,0x80000005,&b,(void*)0x55); pWebSocketSend(c.h,0x80000000,&b,(void*)0x55); pump(&c,&s); pump(&s,&c); pump(&c,&s);
  ok(s.gotlen==4&&s.frags==1&&s.msgs==1&&c.sent==sent+3&&!c.err&&!s.err,"frag %lu %d %d",s.gotlen,s.frags,s.msgs);
  /* close both ways */
  b.CloseStatus.pbReason=(BYTE*)"bye"; b.CloseStatus.ulReasonLength=3; b.CloseStatus.usStatus=1000; pWebSocketSend(c.h,0x80000004,&b,(void*)0x55); pump(&c,&s); pump(&s,&c); ok(s.closes==1&&s.status==1000&&!strcmp(s.reason,"bye"),"close %d %d",s.closes,s.status);
  pWebSocketSend(s.h,0x80000004,&b,(void*)0x55); pump(&s,&c); pump(&c,&s); ok(c.closes==1,"close back");
  ok(FAILED(pWebSocketSend(c.h,0x80000002,&b,0)),"send after close");
  pWebSocketDeleteHandle(c.h); pWebSocketDeleteHandle(s.h);
  /* an unmasked frame to a server, and broken utf-8 */
  BYTE un[]={0x81,1,'a'}, u8[]={0x81,0x82,0,0,0,0,0xc3,0x28};
  for(int k=0;k<2;k++){ struct end z={0}; z.wire=malloc(100); z.got=malloc(9000); memcpy(z.wire,k?u8:un,k?8:3); z.len=k?8:3; pWebSocketCreateServerHandle(NULL,0,&z.h); pWebSocketBeginServerHandshake(z.h,NULL,NULL,0,rq,5,&r,&rn); pWebSocketEndServerHandshake(z.h); pWebSocketReceive(z.h,NULL,(void*)0x66); pump(&z,&z); ok(z.err==0x83760002,"bad %d %lx",k,z.err); }
  printf("done, %d failures\n",bad); return bad;
}
