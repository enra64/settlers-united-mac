/* Starts the Settlers United launcher, fits its window to the screen before WebView2
 * exists, then locks the size. Resizing it later crashes WebView2 in CrossOver 26.3.
 * Shows an error and starts nothing if CrossOver does not look as expected.
 * "--check" only tests that, without a dialog. "--install" is used by setup.sh.
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -s -mwindows -o su-start.exe su-start.c -lpsapi */
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "sidtable.h"

/* Fixed launcher window size, reduced if the screen is smaller. The layout has room for all
 * buttons down to 800x600. */
#define WIDTH 1920
#define HEIGHT 1080

/* How long to wait for kernelbase.dll to load in the launcher. */
#ifndef PATCH_TRIES
#define PATCH_TRIES 3000
#endif
#define TITLE L"Settlers United on macOS"

/* Shows what went wrong. Also prints it, for setup.sh and the tests. */
static void complain(const WCHAR *what,const WCHAR *effect,UINT icon){WCHAR text[1024];
 swprintf(text,1024,L"%ls\n\n%ls\n\nThis starter was tested with CrossOver 26.3. See \"Known problems\" in its README.",what,effect);
 printf("%ls\n",what);fflush(stdout);
 MessageBoxW(NULL,text,TITLE,MB_OK|MB_SETFOREGROUND|icon);}
static int fatal(const WCHAR *what){complain(what,L"Settlers United was not started, because Settlers III could not run.",MB_ICONERROR);return 1;}

/* The launcher needs CreateWellKnownSid(65), the "untrusted" integrity label S-1-16-0, to
 * create the pipe S3 connects to. CrossOver 26.3 does not know that value. Its kernelbase.dll
 * keeps a table of {type, SID}. In the launcher's process only, turn the entry for the unused
 * "system" label into the missing one (see sidtable.h). No file is changed.
 *
 * check_label looks at our own copy of kernelbase.dll, before the launcher starts. It returns
 * NULL if all is well, else the problem. *at is the offset to patch, or 0 if none is needed. */
static const WCHAR *check_label(size_t *at){
 BYTE sid[SECURITY_MAX_SID_SIZE];DWORD n=sizeof sid;MODULEINFO mi;HMODULE kb=GetModuleHandleW(L"kernelbase.dll");size_t hits;
 *at=0;
 if(CreateWellKnownSid(65,NULL,sid,&n)){printf("label 65 is supported, nothing to do\n");return NULL;}
 if(!kb||!GetModuleInformation(GetCurrentProcess(),kb,&mi,sizeof mi))return L"CrossOver's kernelbase.dll could not be read.";
 hits=find_entry((const BYTE*)kb,mi.SizeOfImage,at);
 printf("table entry found %d times\n",(int)hits);
 if(hits!=1)return L"This CrossOver version is not supported: its table of security IDs looks different than expected.";
 return NULL;}

/* Patches the launcher. Returns NULL on success or if the launcher ended by itself (for
 * example because it already runs), else the problem. */
static const WCHAR *patch_label(HANDLE proc,size_t at){
 BYTE now[ENTRY_SIZE];DWORD old,need;HMODULE mods[64];SIZE_T i,got;int t;
 for(t=0;t<PATCH_TRIES;t++){
  if(WaitForSingleObject(proc,0)==WAIT_OBJECT_0){printf("the launcher ended by itself\n");return NULL;}
  if(EnumProcessModules(proc,mods,sizeof mods,&need))for(i=0;i<need/sizeof*mods&&i<64;i++){WCHAR name[64]=L"";
   GetModuleBaseNameW(proc,mods[i],name,64);if(lstrcmpiW(name,L"kernelbase.dll"))continue;
   {BYTE*a=(BYTE*)mods[i]+at;
    if(!ReadProcessMemory(proc,a,now,sizeof now,&got)||memcmp(now,entry_have,sizeof now))break;
    if(!VirtualProtectEx(proc,a,ENTRY_SIZE,PAGE_WRITECOPY,&old)&&!VirtualProtectEx(proc,a,ENTRY_SIZE,PAGE_READWRITE,&old))return L"The launcher's table of security IDs is write-protected.";
    if(!WriteProcessMemory(proc,a,entry_want,ENTRY_SIZE,&got)||!ReadProcessMemory(proc,a,now,sizeof now,&got)||memcmp(now,entry_want,sizeof now))return L"The launcher's table of security IDs could not be changed.";
    VirtualProtectEx(proc,a,ENTRY_SIZE,old,&old);printf("label 65 added after %d tries\n",t);return NULL;}}
  Sleep(1);}
 return L"The expected table of security IDs was not found in the running launcher.";}

/* CrossOver shows the icon of the program a shortcut starts. "su-start.exe --install" copies
 * this program to C:\\su-start.exe and gives the copy the icon of the installed launcher. */
static HANDLE upd; static int copied;
static BOOL CALLBACK copy_res(HMODULE m,LPCWSTR type,LPWSTR name,LONG_PTR l){HRSRC f=FindResourceW(m,name,type);HGLOBAL g=f?LoadResource(m,f):NULL;(void)l;
 if(g&&UpdateResourceW(upd,type,name,MAKELANGID(LANG_NEUTRAL,SUBLANG_NEUTRAL),LockResource(g),SizeofResource(m,f)))copied++;
 return TRUE;}
static int install(void){WCHAR self[MAX_PATH];HMODULE m;GetModuleFileNameW(NULL,self,MAX_PATH);
 if(!CopyFileW(self,L"C:\\su-start.exe",FALSE)){printf("copy failed %lu\n",GetLastError());return 1;}
 m=LoadLibraryExW(L"C:\\Program Files\\Settlers United\\Settlers United.exe",NULL,LOAD_LIBRARY_AS_DATAFILE);
 if(!m||!(upd=BeginUpdateResourceW(L"C:\\su-start.exe",FALSE))){printf("icon failed %lu\n",GetLastError());return 1;}
 EnumResourceNamesW(m,(LPCWSTR)RT_ICON,copy_res,0);EnumResourceNamesW(m,(LPCWSTR)RT_GROUP_ICON,copy_res,0);
 if(!EndUpdateResourceW(upd,copied<2)||copied<2){printf("icon failed, %d parts, %lu\n",copied,GetLastError());return 1;}
 printf("installed with icon, %d parts\n",copied);return 0;}

static DWORD pid; static HWND win;
static BOOL CALLBACK find(HWND h, LPARAM l){DWORD p;(void)l;GetWindowThreadProcessId(h,&p);
 if(p==pid&&IsWindowVisible(h)&&(GetWindowLongW(h,GWL_STYLE)&WS_THICKFRAME)){win=h;return FALSE;}return TRUE;}
int main(int argc,char**argv){
 STARTUPINFOW si={sizeof si};PROCESS_INFORMATION pi;RECT r,a;LONG s;int i;size_t at;const WCHAR *problem;
 WCHAR cmd[]=L"\"C:\\Program Files\\Settlers United\\Settlers United.exe\"";
 if(argc>1&&!strcmp(argv[1],"--install"))return install();
 problem=check_label(&at);
 if(argc>1&&!strcmp(argv[1],"--check")){if(problem)printf("%ls\n",problem);return problem!=NULL;}
 if(problem)return fatal(problem);
 SetEnvironmentVariableW(L"SU_DISABLE_VPN",L"1");
 if(!CreateProcessW(NULL,cmd,NULL,NULL,FALSE,0,NULL,L"C:\\Program Files\\Settlers United",&si,&pi)){printf("start failed %lu\n",GetLastError());
  return fatal(L"C:\\Program Files\\Settlers United\\Settlers United.exe could not be started. Is it installed?");}
 if(at&&(problem=patch_label(pi.hProcess,at))){TerminateProcess(pi.hProcess,1);return fatal(problem);}
 fflush(stdout);
 pid=pi.dwProcessId;
 for(i=0;i<1500&&!win&&WaitForSingleObject(pi.hProcess,0)==WAIT_TIMEOUT;i++){EnumWindows(find,0);if(!win)Sleep(20);}
 if(!win&&WaitForSingleObject(pi.hProcess,0)==WAIT_OBJECT_0){printf("the launcher ended by itself\n");return 0;}
 if(!win){complain(L"The launcher's window did not appear within 30 seconds, so its size could not be locked.",
  L"Settlers United keeps running. Do not resize its window, or it will turn grey.",MB_ICONWARNING);return 1;}
 GetWindowRect(win,&r);SystemParametersInfoW(SPI_GETWORKAREA,0,&a,0);
 printf("found after %d ms, child=%p, rect %ld,%ld %ldx%ld, work area %ldx%ld\n",i*20,(void*)GetWindow(win,GW_CHILD),r.left,r.top,r.right-r.left,r.bottom-r.top,a.right-a.left,a.bottom-a.top);
 s=GetWindowLongW(win,GWL_STYLE);SetWindowLongW(win,GWL_STYLE,s&~(WS_THICKFRAME|WS_MAXIMIZEBOX));
 {int w=min(WIDTH,a.right-a.left-40),h=min(HEIGHT,a.bottom-a.top-40);
  printf("setpos %d\n",SetWindowPos(win,NULL,a.left+(a.right-a.left-w)/2,a.top+(a.bottom-a.top-h)/2,w,h,SWP_NOZORDER|SWP_FRAMECHANGED|SWP_NOACTIVATE));}
 Sleep(15000);GetWindowRect(win,&r);printf("style %08lx -> %08lx, rect now %ldx%ld\n",s,GetWindowLongW(win,GWL_STYLE),r.right-r.left,r.bottom-r.top);
 return 0;}
