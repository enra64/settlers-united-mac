/* Waits for su-start.exe's error dialog, prints its text and closes it. */
#include <windows.h>
#include <stdio.h>
static BOOL CALLBACK text(HWND h,LPARAM l){WCHAR t[1024]=L"";(void)l;GetWindowTextW(h,t,1024);if(*t)printf("%ls\n",t);return TRUE;}
int main(void){HWND d=NULL;int i;
 for(i=0;i<300&&!d;i++){Sleep(100);d=FindWindowW(L"#32770",L"Settlers United on macOS");}
 if(!d){printf("no dialog\n");return 1;}
 Sleep(300);EnumChildWindows(d,text,0);PostMessageW(d,WM_COMMAND,IDOK,0);return 0;}
