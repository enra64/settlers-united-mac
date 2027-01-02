/* Stands in for the SU launcher in tests/integration.sh: opens a resizable window, later
 * adds to C:\result.txt whether the patch and the size lock reached it. If C:\update.txt exists,
 * it updates itself like SU does: it ends and starts a copy of itself called
 * Settlers-United-Setup-1.exe, which resets the shortcuts and starts the launcher again. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#define DIR "C:\\Program Files\\Settlers United\\"
static void start(const char *exe,const char *arg){STARTUPINFOA si={sizeof si};PROCESS_INFORMATION pi;char cmd[300];
 sprintf(cmd,"\"%s\" %s",exe,arg);CreateProcessA(NULL,cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi);}
int main(void){BYTE sid[SECURITY_MAX_SID_SIZE]={0};BOOL made;DWORD n=sizeof sid,end;MSG m;RECT r;FILE*f;char vpn[8]="";HWND w;
 char self[MAX_PATH];GetModuleFileNameA(NULL,self,MAX_PATH);
 if(strstr(self,"Settlers-United-Setup")){Sleep(500);
  CopyFileA("C:\\wrong.lnk","C:\\users\\Public\\Desktop\\Settlers United.lnk",FALSE);
  CopyFileA("C:\\wrong.lnk","C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\Settlers United.lnk",FALSE);
  start(DIR "Settlers United.exe","--updated");return 0;}
 Sleep(1000);
 if(DeleteFileA("C:\\update.txt")){start(DIR "updates\\Settlers-United-Setup-1.exe","--update");return 0;}
 w=CreateWindowW(L"STATIC",L"fake launcher",WS_OVERLAPPEDWINDOW|WS_VISIBLE,0,0,640,480,NULL,NULL,NULL,NULL);
 for(end=GetTickCount()+4000;GetTickCount()<end;Sleep(10))while(PeekMessageW(&m,NULL,0,0,PM_REMOVE))DispatchMessageW(&m);
 GetWindowRect(w,&r);GetEnvironmentVariableA("SU_DISABLE_VPN",vpn,8);f=fopen("C:\\result.txt","a");
 made=CreateWellKnownSid(65,NULL,sid,&n);
 fprintf(f,"sid65=%d last=%d ",made,made?(int)*GetSidSubAuthority(sid,0):-1);
 fprintf(f,"resizable=%d moved=%d vpn_off=%s\n",!!(GetWindowLongW(w,GWL_STYLE)&WS_THICKFRAME),r.right-r.left!=640,vpn);
 fclose(f);return 0;}
