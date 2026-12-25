/* 0298: envshow.exe [child.exe] prints QSG_RHI_BACKEND and AW_KEEP, then starts the child. Values under
 * HKCU\\Software\\Wine\\AppDefaults\\<exe>\\Environment must show for <exe> only; a variable set outside wins.
 * x86_64-w64-mingw32-gcc -O2 -o envshow.exe envshow.c */
#include <windows.h>
#include <stdio.h>
/* envshow.exe [child.exe]: print two variables; start the child */
int main(int c,char**v){char a[300]="(unset)",b[300]="(unset)";GetEnvironmentVariableA("QSG_RHI_BACKEND",a,300);GetEnvironmentVariableA("AW_KEEP",b,300);printf("%-12s QSG_RHI_BACKEND=%s AW_KEEP=%s\n",strrchr(v[0],'\\')?strrchr(v[0],'\\')+1:v[0],a,b);fflush(stdout);
if(c>1){STARTUPINFOA s={sizeof s};PROCESS_INFORMATION p;if(CreateProcessA(v[1],0,0,0,1,0,0,0,&s,&p))WaitForSingleObject(p.hProcess,20000);else puts("child failed");}return 0;}
