/* Starts the Settlers United launcher, fits its window to the screen before WebView2
 * exists, then locks the size. Resizing it later crashes WebView2 in CrossOver 26.3.
 * Build: x86_64-w64-mingw32-gcc -O2 -Wall -s -mwindows -o su-start.exe su-start.c -lpsapi */
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <string.h>

/* Fixed launcher window size. The layout has room for all buttons down to 800x600. */
#define WIDTH 1100
#define HEIGHT 730

/* The launcher needs CreateWellKnownSid(65), the "untrusted" integrity label S-1-16-0, to
 * create the pipe S3 connects to. CrossOver 26.3 does not know that value. Its kernelbase.dll
 * keeps a table of {type, SID}. In the launcher's process only, turn the entry for the unused
 * "system" label (69, S-1-16-16384) into the missing one. No file is changed. */
static void add_untrusted_label(HANDLE proc){
 static const BYTE have[16]={69,0,0,0, 1,1,0,0,0,0,0,16, 0,0x40,0,0}, want[16]={65,0,0,0, 1,1,0,0,0,0,0,16, 0,0,0,0};
 BYTE sid[SECURITY_MAX_SID_SIZE],now[16];DWORD n=sizeof sid,old,need;MODULEINFO mi;HMODULE kb=GetModuleHandleW(L"kernelbase.dll"),mods[64];
 SIZE_T i,at=0,hits=0,got;int t;
 if(CreateWellKnownSid(65,NULL,sid,&n)){printf("label 65 is supported, nothing to do\n");return;}
 if(!kb||!GetModuleInformation(GetCurrentProcess(),kb,&mi,sizeof mi)){printf("no kernelbase\n");return;}
 for(i=0;i+sizeof have<=mi.SizeOfImage;i+=4)if(!memcmp((BYTE*)kb+i,have,sizeof have)){at=i;hits++;}
 if(hits!=1){printf("table entry found %d times, not patching\n",(int)hits);return;}
 for(t=0;t<3000;t++){
  if(EnumProcessModules(proc,mods,sizeof mods,&need))for(i=0;i<need/sizeof*mods&&i<64;i++){WCHAR name[64]=L"";
   GetModuleBaseNameW(proc,mods[i],name,64);if(lstrcmpiW(name,L"kernelbase.dll"))continue;
   {BYTE*a=(BYTE*)mods[i]+at;
    if(!ReadProcessMemory(proc,a,now,sizeof now,&got)||memcmp(now,have,sizeof have))break;
    if(!VirtualProtectEx(proc,a,sizeof want,PAGE_WRITECOPY,&old)&&!VirtualProtectEx(proc,a,sizeof want,PAGE_READWRITE,&old)){printf("protect failed %lu\n",GetLastError());return;}
    printf("label 65 added after %d ms: %d\n",t,WriteProcessMemory(proc,a,want,sizeof want,&got));
    VirtualProtectEx(proc,a,sizeof want,old,&old);return;}}
  Sleep(1);}
 printf("kernelbase not found in the launcher\n");}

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
 STARTUPINFOW si={sizeof si};PROCESS_INFORMATION pi;RECT r,a;LONG s;int i;
 WCHAR cmd[]=L"\"C:\\Program Files\\Settlers United\\Settlers United.exe\"";
 if(argc>1&&!strcmp(argv[1],"--install"))return install();
 SetEnvironmentVariableW(L"SU_DISABLE_VPN",L"1");
 if(!CreateProcessW(NULL,cmd,NULL,NULL,FALSE,0,NULL,L"C:\\Program Files\\Settlers United",&si,&pi)){printf("start failed %lu\n",GetLastError());return 1;}
 add_untrusted_label(pi.hProcess);fflush(stdout);
 pid=pi.dwProcessId;
 for(i=0;i<1500&&!win;i++){EnumWindows(find,0);if(!win)Sleep(20);}
 if(!win){printf("no window\n");return 1;}
 GetWindowRect(win,&r);SystemParametersInfoW(SPI_GETWORKAREA,0,&a,0);
 printf("found after %d ms, child=%p, rect %ld,%ld %ldx%ld, work area %ldx%ld\n",i*20,(void*)GetWindow(win,GW_CHILD),r.left,r.top,r.right-r.left,r.bottom-r.top,a.right-a.left,a.bottom-a.top);
 s=GetWindowLongW(win,GWL_STYLE);SetWindowLongW(win,GWL_STYLE,s&~(WS_THICKFRAME|WS_MAXIMIZEBOX));
 {int w=min(WIDTH,a.right-a.left-40),h=min(HEIGHT,a.bottom-a.top-40);
  printf("setpos %d\n",SetWindowPos(win,NULL,a.left+(a.right-a.left-w)/2,a.top+(a.bottom-a.top-h)/2,w,h,SWP_NOZORDER|SWP_FRAMECHANGED|SWP_NOACTIVATE));}
 Sleep(15000);GetWindowRect(win,&r);printf("style %08lx -> %08lx, rect now %ldx%ld\n",s,GetWindowLongW(win,GWL_STYLE),r.right-r.left,r.bottom-r.top);
 return 0;}
