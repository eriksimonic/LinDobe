/* #164 taskschd check (patch 0259): x86_64-w64-mingw32-gcc -o tsk164.exe tsk164.c -lole32 -loleaut32 -luuid; wine tsk164.exe */
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <taskschd.h>
#include <stdio.h>
#define CK(x) do { HRESULT _h = (x); if (FAILED(_h)) { printf("FAIL %s -> %08lx\n", #x, _h); return 1; } } while (0)
int main(void)
{
    ITaskService *svc; ITaskDefinition *def; IPrincipal *p; ITriggerCollection *tc; ITrigger *t1, *t2;
    ITimeTrigger *tt; IBootTrigger *bt; IActionCollection *ac; IAction *a; IExecAction *ea; ITaskFolder *f;
    IRegisteredTask *rt; ITaskDefinition *d2; IPrincipal *p2; ITriggerCollection *tc2; BSTR b; VARIANT e; LONG n;
    TASK_RUNLEVEL_TYPE rl; TASK_LOGON_TYPE lt; TASK_TRIGGER_TYPE2 ty;
    CoInitializeEx(NULL, COINIT_MULTITHREADED); VariantInit(&e);
    CK(CoCreateInstance(&CLSID_TaskScheduler, NULL, CLSCTX_INPROC_SERVER, &IID_ITaskService, (void **)&svc));
    CK(ITaskService_Connect(svc, e, e, e, e));
    CK(ITaskService_NewTask(svc, 0, &def));
    CK(ITaskDefinition_get_Principal(def, &p));
    CK(IPrincipal_put_Id(p, (BSTR)L"Author"));
    CK(IPrincipal_put_DisplayName(p, (BSTR)L"Test principal"));
    CK(IPrincipal_put_UserId(p, (BSTR)L"S-1-5-18"));
    CK(IPrincipal_put_RunLevel(p, TASK_RUNLEVEL_HIGHEST));
    CK(IPrincipal_get_DisplayName(p, &b)); printf("principal name=%ls\n", b);
    CK(ITaskDefinition_get_Triggers(def, &tc));
    CK(ITriggerCollection_Create(tc, TASK_TRIGGER_TIME, &t1));
    CK(ITrigger_QueryInterface(t1, &IID_ITimeTrigger, (void **)&tt));
    CK(ITimeTrigger_put_StartBoundary(tt, (BSTR)L"2027-01-01T10:00:00"));
    CK(ITrigger_get_Type(t1, &ty)); printf("time trigger type=%d\n", ty);
    CK(ITriggerCollection_Create(tc, TASK_TRIGGER_BOOT, &t2));
    CK(ITrigger_QueryInterface(t2, &IID_IBootTrigger, (void **)&bt));
    CK(ITrigger_get_Type(t2, &ty)); printf("boot trigger type=%d\n", ty);
    CK(ITaskDefinition_get_Actions(def, &ac));
    CK(IActionCollection_Create(ac, TASK_ACTION_EXEC, &a));
    CK(IAction_QueryInterface(a, &IID_IExecAction, (void **)&ea));
    CK(IExecAction_put_Path(ea, (BSTR)L"C:\\windows\\notepad.exe"));
    CK(ITaskService_GetFolder(svc, (BSTR)L"\\", &f));
    CK(ITaskFolder_RegisterTaskDefinition(f, (BSTR)L"lindobe164", def, TASK_CREATE_OR_UPDATE, e, e, TASK_LOGON_SERVICE_ACCOUNT, e, &rt));
    CK(IRegisteredTask_get_Xml(rt, &b)); printf("xml has Principal DisplayName: %s, BootTrigger: %s, TimeTrigger: %s, HighestAvailable: %s\n",
        wcsstr(b, L"<DisplayName>Test principal") ? "yes" : "no", wcsstr(b, L"<BootTrigger") ? "yes" : "no",
        wcsstr(b, L"<TimeTrigger") ? "yes" : "no", wcsstr(b, L"HighestAvailable") ? "yes" : "no");
    CK(IRegisteredTask_get_Definition(rt, &d2));
    CK(ITaskDefinition_get_Principal(d2, &p2));
    CK(IPrincipal_get_DisplayName(p2, &b)); CK(IPrincipal_get_RunLevel(p2, &rl)); CK(IPrincipal_get_LogonType(p2, &lt));
    printf("readback principal=%ls runlevel=%d logon=%d\n", b, rl, lt);
    CK(ITaskDefinition_get_Triggers(d2, &tc2)); CK(ITriggerCollection_get_Count(tc2, &n)); printf("readback triggers=%ld\n", n);
    CK(ITaskFolder_DeleteTask(f, (BSTR)L"lindobe164", 0)); printf("deleted\nALL OK\n");
    return 0;
}
