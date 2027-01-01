/* Stands in for the SU launcher in tests/integration.sh: opens a resizable window, later
 * writes to C:\result.txt whether the patch and the size lock reached it. */
#include <windows.h>
#include <stdio.h>
int main(void){BYTE sid[SECURITY_MAX_SID_SIZE]={0};BOOL made;DWORD n=sizeof sid,end;MSG m;RECT r;FILE*f;char vpn[8]="";HWND w;
 Sleep(1000);
 w=CreateWindowW(L"STATIC",L"fake launcher",WS_OVERLAPPEDWINDOW|WS_VISIBLE,0,0,640,480,NULL,NULL,NULL,NULL);
 for(end=GetTickCount()+4000;GetTickCount()<end;Sleep(10))while(PeekMessageW(&m,NULL,0,0,PM_REMOVE))DispatchMessageW(&m);
 GetWindowRect(w,&r);GetEnvironmentVariableA("SU_DISABLE_VPN",vpn,8);f=fopen("C:\\result.txt","w");
 made=CreateWellKnownSid(65,NULL,sid,&n);
 fprintf(f,"sid65=%d last=%d ",made,made?(int)*GetSidSubAuthority(sid,0):-1);
 fprintf(f,"resizable=%d moved=%d vpn_off=%s\n",!!(GetWindowLongW(w,GWL_STYLE)&WS_THICKFRAME),r.right-r.left!=640,vpn);
 fclose(f);return 0;}
