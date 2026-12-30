#include <pthread/qos.h>
// Windows functions reimplemented on macOS. Unimplemented ones stop the loader by name.
#include "port.h"
uint32_t DxcCreateInstance_(const void*,const void*,void**); // shader.cpp
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>
#include <wctype.h>
#include <mach/mach_time.h>
#include <mach/mach.h>
#include <malloc/malloc.h>
#include <os/lock.h>
#include <sys/mman.h>
#include <sys/sysctl.h>
#include <sys/random.h>
static void err(U e){R32(teb()+0x68)=e;}
static U GetLastError_(void){return R32(teb()+0x68);} static void SetLastError_(U e){err(e);}
// ---- strings
static size_t wl(const W*s){size_t n=0;while(s[n])n++;return n;}
static int u8to16(const char*s,int n,W*o,int cap){const uint8_t*p=(P)s,*e=p+n;int k=0;while(p<e){U c=*p++;int x=c<0x80?0:c>>5==6?1:c>>4==14?2:c>>3==30?3:-1;if(x<0)c=0xfffd;else if(x){c&=0x3f>>x;while(x--&&p<e&&(*p&0xc0)==0x80)c=c<<6|(*p++&63);}
  if(c>0xffff){c-=0x10000;if(o){if(k+2>cap)return -1;o[k]=0xd800|c>>10;o[k+1]=0xdc00|(c&0x3ff);}k+=2;}else{if(o){if(k>=cap)return -1;o[k]=c;}k++;}}return k;}
static int u16to8(const W*s,int n,char*o,int cap){int k=0;for(int i=0;i<n;i++){U c=s[i];if(c>=0xd800&&c<0xdc00&&i+1<n)c=0x10000+((c&0x3ff)<<10)+(s[++i]&0x3ff);char b[4];int m;
  if(c<0x80){b[0]=c;m=1;}else if(c<0x800){b[0]=0xc0|c>>6;b[1]=0x80|(c&63);m=2;}else if(c<0x10000){b[0]=0xe0|c>>12;b[1]=0x80|((c>>6)&63);b[2]=0x80|(c&63);m=3;}else{b[0]=0xf0|c>>18;b[1]=0x80|((c>>12)&63);b[2]=0x80|((c>>6)&63);b[3]=0x80|(c&63);m=4;}
  if(o){if(k+m>cap)return -1;memcpy(o+k,b,m);}k+=m;}return k;}
static char*n8(const W*s){static __thread char b[4][4096];static __thread int i;i=(i+1)&3;if(!s)return "(null)";int k=u16to8(s,wl(s),b[i],4095);b[i][k<0?0:k]=0;return b[i];}
static int MultiByteToWideChar_(U cp,U fl,const char*s,int n,W*o,int c){if(n<0)n=strlen(s)+1;int k=u8to16(s,n,c?o:0,c);if(k<0){err(122);return 0;}return k;}
static int WideCharToMultiByte_(U cp,U fl,const W*s,int n,char*o,int c,P d,U*used){if(n<0)n=wl(s)+1;if(used)*used=0;int k=u16to8(s,n,c?o:0,c);if(k<0){err(122);return 0;}return k;}
static U GetACP_(void){return 65001;} static U IsValidCodePage_(U c){return c==65001||c==1252||c==437||c==20127;}
static U GetCPInfo_(U cp,uint8_t*i){memset(i,0,20);R32(i)=cp==65001||cp<4?4:1;i[4]='?';return 1;}
static U ct1(U c){U r=0x200;if(iswupper(c))r|=0x101;if(iswlower(c))r|=0x102;if(iswalpha(c))r|=0x100;if(c<128){if(c>='0'&&c<='9')r|=0x84;if((c|32)>='a'&&(c|32)<='f')r|=0x80;if(c==' ')r|=0x48;if(c>=9&&c<=13)r|=0x28;if(c==9)r|=0x40;if(c<32||c==127)r|=0x20;if(ispunct(c))r|=0x10;}return r;}
static U GetStringTypeW_(U t,const W*s,int n,W*o){if(n<0)n=wl(s)+1;for(int i=0;i<n;i++)o[i]=t==1?ct1(s[i]):0;return 1;}
static int lcmap(U fl,const W*s,int n,W*o,int c){if(n<0)n=wl(s)+1;if(fl&0x400){ if(!c)return n*2+1; if(c<n*2+1){err(122);return 0;} uint8_t*b=(P)o;for(int i=0;i<n;i++){b[2*i]=1+(s[i]>>8);b[2*i+1]=s[i];}b[2*n]=0;return 2*n+1;}
  if(!c)return n;if(c<n){err(122);return 0;}for(int i=0;i<n;i++)o[i]=fl&0x100?towlower(s[i]):fl&0x200?towupper(s[i]):s[i];return n;}
static int LCMapStringEx_(P l,U fl,const W*s,int n,W*o,int c,P a,P b,Q p){return lcmap(fl,s,n,o,c);} static int LCMapStringW_(U l,U fl,const W*s,int n,W*o,int c){return lcmap(fl,s,n,o,c);}
static int cmpw(U fl,const W*a,int n,const W*b,int m){if(n<0)n=wl(a);if(m<0)m=wl(b);for(int i=0;i<n&&i<m;i++){U x=a[i],y=b[i];if(fl&0x10000001){x=towlower(x);y=towlower(y);}if(x!=y)return x<y?1:3;}return n==m?2:n<m?1:3;}
static int CompareStringEx_(P l,U fl,const W*a,int n,const W*b,int m,P x,P y,Q z){return cmpw(fl,a,n,b,m);} static int CompareStringW_(U l,U fl,const W*a,int n,const W*b,int m){return cmpw(fl,a,n,b,m);}
static U GetUserDefaultLCID_(void){return 0x409;} static U IsValidLocale_(U l,U f){return l==0x409;}
static int locinfo(U t,W*o,int c){U k=t&0xffff;if(t&0x20000000){if(o&&c>=2){U v=k==0x1004?65001:k==0xb?437:1;memcpy(o,&v,4);}return 2;}const char*s=k==0xe?".":k==0xf?",":k==0x1004?"65001":k==0x59?"en":k==0x5a?"US":k==0x5c?"en-US":k==0x1001?"English":k==0x1002?"United States":"";int n=strlen(s)+1;if(!c)return n;if(c<n){err(122);return 0;}return u8to16(s,n,o,c);}
static int GetLocaleInfoEx_(P l,U t,W*o,int c){return locinfo(t,o,c);} static int GetLocaleInfoW_(U l,U t,W*o,int c){return locinfo(t,o,c);}
// ---- process, modules, environment
static const char*EXE="C:\\BeamNG\\BinArm64\\BeamNG.drive.arm64.exe"; static uint8_t fakemod[4096];
static char*GetCommandLineA_(void){static char b[1024];const char*x=getenv("BNG_ARGS");snprintf(b,1024,"\"%s\"%s%s",EXE,x?" ":"",x?x:"");return b;} static W*GetCommandLineW_(void){static W b[1024];char*s=GetCommandLineA_();u8to16(s,strlen(s)+1,b,1024);return b;}
static U GetModuleFileNameW_(P m,W*o,U c){int k=u8to16(EXE,strlen(EXE)+1,o,c);if(k<0){err(122);return c;}return k-1;} static U GetModuleFileNameA_(P m,char*o,U c){snprintf(o,c,"%s",EXE);return strlen(EXE)<c?strlen(EXE):c;}
static P mod(const char*n){if(!n)return img;const char*b=strrchr(n,'\\');b=b?b+1:n;if(!strncasecmp(b,"kernel32",8)||!strncasecmp(b,"kernelbase",10)||!strncasecmp(b,"ntdll",5)||!strncasecmp(b,"psapi",5)||!strncasecmp(b,"dinput8",7)||!strncasecmp(b,"advapi32",8)||!strncasecmp(b,"winmm",5)||!strncasecmp(b,"xinput",6)||!strncasecmp(b,"api-ms-win-",11))return fakemod;for(int i=1;i<nmods;i++)if(!strcasecmp(b,mods[i].name))return mods[i].base;err(126);return 0;}
static P GetModuleHandleW_(const W*n){return mod(n?n8(n):0);} static P GetModuleHandleA_(const char*n){return mod(n);}
static U GetModuleHandleExW_(U f,const W*n,P*o){if(f&4){MOD*m=modof((Q)n);*o=m?m->base:0;return *o!=0;}*o=GetModuleHandleW_(n);return *o!=0;}
static P LoadLibraryA_(const char*n){P m=mod(n);if(!m){const char*b=strrchr(n,'\\');b=b?b+1:n;static const char*own[]={"libbeamng.arm64.dll","fmodGain.dll","fmodDistanceFilter.dll","BeamNGBlendLayerDSP.dll"};for(int i=0;i<4;i++)if(!strcasecmp(b,own[i]))m=load_dll(own[i]);}if(!m)note("LoadLibrary refused: %s",n);return m;}
static P LoadLibraryExW_(const W*n,P h,U f){return LoadLibraryA_(n8(n));} static P LoadLibraryW_(const W*n){return LoadLibraryExW_(n,0,0);} static P LoadLibraryExA_(const char*n,P h,U f){return LoadLibraryA_(n);}
static U FreeLibrary_(P m){return 1;} static P GetProcAddress_(P m,const char*n){for(int i=1;i<nmods;i++)if(mods[i].base==m)return dll_export(mods+i,n);P r=m==img?dll_export(mods,n):0;if(!r&&(Q)n>=65536)r=find_export(n);if(!r){if((Q)n>=65536)note("GetProcAddress: %s not available",n);err(127);}return r;}
static W*GetEnvironmentStringsW_(void){static const char e[]="APPDATA=C:\\users\\port\\AppData\\Roaming\0LOCALAPPDATA=C:\\users\\port\\AppData\\Local\0SystemRoot=C:\\windows\0TEMP=C:\\temp\0USERPROFILE=C:\\users\\port\0";W*o=malloc(sizeof e*2);for(size_t i=0;i<sizeof e;i++)o[i]=e[i];return o;}
static U FreeEnvironmentStringsW_(P p){free(p);return 1;} static U GetEnvironmentVariableA_(const char*n,char*o,U c){err(203);return 0;}
static U SetEnvironmentVariableW_(const W*n,const W*v){return 1;}
static void GetStartupInfoW_(uint8_t*s){memset(s,0,104);R32(s)=104;}
static P GetCurrentProcess_(void){return (P)-1;} static P GetCurrentThread_(void){return (P)-2;} static U GetCurrentProcessId_(void){return getpid();} static U GetCurrentThreadId_(void){return R64(teb()+0x48);}
static U IsDebuggerPresent_(void){return 0;} static P SetUnhandledExceptionFilter_(P f){static P o;P r=o;o=f;return r;} static U SetErrorMode_(U m){return 0;}
static void ExitProcess_(U c){note("ExitProcess(%u)",c);_exit(c);} static U TerminateProcess_(P h,U c){note("TerminateProcess(%u)",c);_exit(c);}
static U IsProcessorFeaturePresent_(U f){return f==23?0:f==29||f==30||f==31||f==32||f==34||f==10;} static P EncodePointer_(P p){return p;}
static void OutputDebugStringA_(const char*s){} static void OutputDebugStringW_(const W*s){} // the game sends every log line here a second time
extern void RaiseException_(),RtlCaptureContext_(),RtlUnwindEx_(),RtlUnwind_(),RtlRestoreContext_(),RtlVirtualUnwind_(),RtlLookupFunctionEntry_();
static void GetSystemInfo_(uint8_t*s){int n=8;size_t z=4;sysctlbyname("hw.ncpu",&n,&z,0,0);memset(s,0,48);R16(s)=12;R32(s+4)=4096;R64(s+8)=0x10000;R64(s+16)=0x7ffffffeffff;R64(s+24)=(1ull<<n)-1;R32(s+32)=n;R32(s+40)=65536;R16(s+44)=8;}
static Q memfree(void){vm_statistics64_data_t v;mach_msg_type_number_t n=HOST_VM_INFO64_COUNT;if(host_statistics64(mach_host_self(),HOST_VM_INFO64,(host_info64_t)&v,&n))return 1ull<<30;return ((Q)v.free_count+v.inactive_count+v.purgeable_count)*vm_page_size;}
static U GetProcessMemoryInfo_(P h,uint8_t*m,U n){if(n<72){err(122);return 0;}mach_task_basic_info_data_t b;mach_msg_type_number_t c=MACH_TASK_BASIC_INFO_COUNT;if(task_info(mach_task_self(),MACH_TASK_BASIC_INFO,(task_info_t)&b,&c)){err(5);return 0;}memset(m+4,0,n-4);R64(m+8)=b.resident_size_max;R64(m+16)=b.resident_size;R64(m+56)=b.resident_size;R64(m+64)=b.resident_size_max;if(n>=80)R64(m+72)=b.resident_size;return 1;}
static U GlobalMemoryStatusEx_(uint8_t*m){Q t=0;size_t z=8;sysctlbyname("hw.memsize",&t,&z,0,0);Q f=memfree();R32(m+4)=100-100*f/t;R64(m+8)=t;R64(m+16)=f;R64(m+24)=t*2;R64(m+32)=t+f;R64(m+40)=0x7ffffffe0000;R64(m+48)=0x7ff000000000;R64(m+56)=0;return 1;}
static U GetVersionExW_(uint8_t*v){R32(v+4)=10;R32(v+8)=0;R32(v+12)=22631;R32(v+16)=2;R16(v+20)=0;return 1;} static Q VerSetConditionMask_(Q m,U t,U c){return m|1;} static U VerifyVersionInfoW_(P v,U t,Q m){return 1;}
static P RtlPcToFileHeader_(P pc,P*b){Q a=(Q)pc-(Q)img;return *b=a<isz?img:0;}
// ---- time
static Q ft(void){struct timespec t;clock_gettime(CLOCK_REALTIME,&t);return (Q)t.tv_sec*10000000+t.tv_nsec/100+116444736000000000ull;}
static void GetSystemTimeAsFileTime_(Q*o){Q v=ft();memcpy(o,&v,8);} static U QueryPerformanceCounter_(Q*o){*o=clock_gettime_nsec_np(CLOCK_UPTIME_RAW)/100;return 1;} static U QueryPerformanceFrequency_(Q*o){*o=10000000;return 1;}
static Q GetTickCount64_(void){return clock_gettime_nsec_np(CLOCK_UPTIME_RAW)/1000000;} static U GetTickCount_(void){return GetTickCount64_();} static U timeBeginPeriod_(U p){return 0;}
static void systime(Q f,int local,W*o){time_t s=(f-116444736000000000ull)/10000000;struct tm t;if(local)localtime_r(&s,&t);else gmtime_r(&s,&t);o[0]=t.tm_year+1900;o[1]=t.tm_mon+1;o[2]=t.tm_wday;o[3]=t.tm_mday;o[4]=t.tm_hour;o[5]=t.tm_min;o[6]=t.tm_sec;o[7]=f/10000%1000;}
static void GetSystemTime_(W*o){systime(ft(),0,o);} static U FileTimeToSystemTime_(Q*f,W*o){systime(*f,0,o);return 1;}
static U GetTimeZoneInformation_(uint8_t*z){memset(z,0,172);time_t n=time(0);struct tm t;localtime_r(&n,&t);R32(z)=-(int)(t.tm_gmtoff/60);return 0;}
static void Sleep_(U ms){if(ms)usleep(ms*1000);else sched_yield();} static U SwitchToThread_(void){sched_yield();return 1;}
// ---- memory
static P GetProcessHeap_(void){return fakemod+64;} static P HeapAlloc_(P h,U f,size_t n){return f&8?calloc(1,n?n:1):malloc(n?n:1);} static U HeapFree_(P h,U f,P p){free(p);return 1;}
static P HeapReAlloc_(P h,U f,P p,size_t n){size_t o=malloc_size(p);if(f&16)return o>=n?p:0;P r=realloc(p,n?n:1);if(r&&f&8&&n>o)memset((char*)r+o,0,n-o);return r;} static size_t HeapSize_(P h,U f,P p){return malloc_size(p);}
static P LocalAlloc_(U f,size_t n){return HeapAlloc_(0,f&0x40?8:0,n);} static P LocalFree_(P p){free(p);return 0;}
// Every block handed out, with its size: releasing one names only its start. Script engines ask for and return code blocks all the time while cars come and go.
typedef struct{Q a,n;}RNG; typedef struct{RNG*r;int n,cap;}RNGS; static pthread_mutex_t XM=PTHREAD_MUTEX_INITIALIZER; static RNGS VMB,XR; // blocks; parts of them that hold code. Under XM
static void rngadd(RNGS*s,Q a,Q n){if(s->n==s->cap&&!(s->r=realloc(s->r,(s->cap=s->cap?s->cap*2:1024)*sizeof*s->r)))die("no memory for the list of blocks");s->r[s->n++]=(RNG){a,n};}
static void vmadd(Q a,Q n){pthread_mutex_lock(&XM);rngadd(&VMB,a,n);pthread_mutex_unlock(&XM);}
static int vmfind(Q p,Q*a,Q*n){int r=0;pthread_mutex_lock(&XM);for(int k=VMB.n;k--&&!r;)if(p>=VMB.r[k].a&&p-VMB.r[k].a<VMB.r[k].n){*a=VMB.r[k].a;*n=VMB.r[k].n;r=1;}pthread_mutex_unlock(&XM);return r;}
static P VirtualAlloc_(P a,size_t n,U t,U pr){if(pr&0xf0)note("VirtualAlloc wants executable memory (%zu bytes)",n);if(a&&(t&0x1000)&&!(t&0x2000))return a;P r=mmap(a,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON|MAP_NORESERVE,-1,0);if(r==MAP_FAILED){err(8);return 0;}if(a&&r!=a){munmap(r,n);err(487);return 0;}vmadd((Q)r,(n+0x3fff)&~0x3fffull);return r;}
// Data pages stay read/write (macOS protects 16K at a time, Windows 4K). Code pages really switch
// between writable and executable; both at once is refused because macOS does not allow it.
extern void sys_icache_invalidate(P,size_t);
static U VirtualProtect_(P a,size_t n,U pr,U*old){Q b=(Q)a&~0x3fffull,e=((Q)a+n+0x3fff)&~0x3fffull;int k;pthread_mutex_lock(&XM);for(k=0;k<XR.n;k++)if(XR.r[k].a<=b&&e<=XR.r[k].a+XR.r[k].n)break;int was=k<XR.n;U r=1;
  if(pr==0x10||pr==0x20){if(((Q)a|n)&0x3fff)note("code range %p+0x%zx is not 16K aligned",a,n);if(mprotect((P)b,e-b,PROT_READ|PROT_EXEC)){err(5);r=0;}else{sys_icache_invalidate((P)b,e-b);if(!was)rngadd(&XR,b,e-b);}}
  else if(pr&0xf0){note("refused writable+executable memory at %p",a);err(5);r=0;}
  else if(was&&mprotect((P)b,e-b,PROT_READ|PROT_WRITE)){err(5);r=0;}
  pthread_mutex_unlock(&XM);if(old)*old=was?0x20:4;return r;}
static U FlushInstructionCache_(P h,P a,size_t n){if(a&&n)sys_icache_invalidate(a,n);return 1;}
static U VirtualFree_(P a,size_t n,U t){if(t&0x4000)madvise(a,n,MADV_FREE);
  if(t&0x8000){Q z=0;pthread_mutex_lock(&XM);for(int k=VMB.n;k--;)if(VMB.r[k].a==(Q)a){z=VMB.r[k].n;VMB.r[k]=VMB.r[--VMB.n];break;}for(int k=XR.n;z&&k--;)if(XR.r[k].a>=(Q)a&&XR.r[k].a<(Q)a+z)XR.r[k]=XR.r[--XR.n];if(z)munmap(a,z);
    pthread_mutex_unlock(&XM);if(!z){err(487);return 0;}}return 1;}
// The game makes and drops work areas of 64 KB every frame. macOS takes such blocks back at once and hands out emptied memory the next time, which costs
// page by page. So up to 48 of them are kept here and given out again
#define NBIG 48
static struct{P p;size_t n;}big[NBIG]; static int nbig; static os_unfair_lock biglock=OS_UNFAIR_LOCK_INIT;
static P bigget(size_t n){P r=0;os_unfair_lock_lock(&biglock);for(int i=0;i<nbig;i++)if(big[i].n>=n&&big[i].n-n<=n/4){r=big[i].p;big[i]=big[--nbig];break;}os_unfair_lock_unlock(&biglock);return r?r:malloc(n);}
static int bigkeep(P p){size_t n=malloc_size(p);if(n<(32<<10)||n>(4<<20))return 0;P old=0;os_unfair_lock_lock(&biglock);if(nbig==NBIG){old=big[0].p;memmove(big,big+1,sizeof big[0]*--nbig);}big[nbig].p=p;big[nbig++].n=n;os_unfair_lock_unlock(&biglock);free(old);return 1;}
static P mi_malloc_(size_t n){return n>=(32<<10)&&n<=(4<<20)?bigget(n):malloc(n?n:1);} static P mi_zalloc_(size_t n){return calloc(1,n?n:1);} static void mi_free_(P p){if(p&&!((Q)p&16383)&&bigkeep(p))return;free(p);}
static P mi_malloc_aligned_(size_t n,size_t a){if(a<=16)return mi_malloc_(n);P r=0;posix_memalign(&r,a,n?n:1);return r;} static P mi_realloc_(P p,size_t n){return realloc(p,n?n:1);}
static P mi_realloc_aligned_(P p,size_t n,size_t a){P r=realloc(p,n?n:1);if((Q)r&(a-1)){P q=mi_malloc_aligned_(n,a);memcpy(q,r,n);free(r);return q;}return r;}
static void nop(void){}
static P one(void){return (P)1;}
// ---- synchronization: address-hashed wait buckets
static struct bucket{pthread_mutex_t m;pthread_cond_t c;int w;}B[256]; __attribute__((constructor))static void binit(void){for(int i=0;i<256;i++){pthread_mutex_init(&B[i].m,0);pthread_cond_init(&B[i].c,0);}}
static struct bucket*bk(P p){Q a=(Q)p>>3;return B+((a^a>>8^a>>16)&255);}
static int waitb(struct bucket*b,Q dl){if(dl==~0ull)return pthread_cond_wait(&b->c,&b->m);Q n=clock_gettime_nsec_np(CLOCK_UPTIME_RAW);if(n>=dl)return ETIMEDOUT;struct timespec t={(dl-n)/1000000000,(dl-n)%1000000000};return pthread_cond_timedwait_relative_np(&b->c,&b->m,&t);}
static Q dl(U ms){return ms==~0u?~0ull:clock_gettime_nsec_np(CLOCK_UPTIME_RAW)+ms*1000000ull;}
static void InitializeSRWLock_(Q*l){*l=0;}
// free 0, exclusive -1, else the number of readers. Uncontended locks take one atomic step; b->w counts sleepers, so a release only wakes when someone sleeps
static int srwtry(int64_t*l,int sh){int64_t v=__atomic_load_n(l,__ATOMIC_SEQ_CST);while(sh?v>=0:v==0)if(__atomic_compare_exchange_n(l,&v,sh?v+1:-1,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST))return 1;return 0;}
static void srwget(int64_t*l,int sh){for(int i=0;i<60;i++){if(srwtry(l,sh))return;__asm__ volatile("yield");}struct bucket*b=bk(l);pthread_mutex_lock(&b->m);__atomic_add_fetch(&b->w,1,__ATOMIC_SEQ_CST);while(!srwtry(l,sh))waitb(b,~0ull);__atomic_sub_fetch(&b->w,1,__ATOMIC_SEQ_CST);pthread_mutex_unlock(&b->m);}
static void AcquireSRWLockExclusive_(int64_t*l){srwget(l,0);}
static U TryAcquireSRWLockExclusive_(int64_t*l){return srwtry(l,0);}
static void AcquireSRWLockShared_(int64_t*l){srwget(l,1);}
static void ReleaseSRW(int64_t*l){int64_t n=0;if(__atomic_load_n(l,__ATOMIC_SEQ_CST)<0)__atomic_store_n(l,0,__ATOMIC_SEQ_CST);else n=__atomic_sub_fetch(l,1,__ATOMIC_SEQ_CST);if(!n){struct bucket*b=bk(l);if(__atomic_load_n(&b->w,__ATOMIC_SEQ_CST)){pthread_mutex_lock(&b->m);pthread_cond_broadcast(&b->c);pthread_mutex_unlock(&b->m);}}}
static U InitializeCriticalSectionEx_(P*c,U s,U f){pthread_mutex_t*m=malloc(sizeof*m);pthread_mutexattr_t a;pthread_mutexattr_init(&a);pthread_mutexattr_settype(&a,PTHREAD_MUTEX_RECURSIVE);pthread_mutex_init(m,&a);memset(c,0,40);*c=m;return 1;}
static U InitializeCriticalSectionAndSpinCount_(P*c,U s){return InitializeCriticalSectionEx_(c,s,0);} static void InitializeCriticalSection_(P*c){InitializeCriticalSectionEx_(c,0,0);}
static void EnterCriticalSection_(P*c){if(!*c)die("critical section used before init");pthread_mutex_lock(*c);} static void LeaveCriticalSection_(P*c){pthread_mutex_unlock(*c);} static void DeleteCriticalSection_(P*c){if(*c){pthread_mutex_destroy(*c);free(*c);*c=0;}}
static U cvwait(Q*cv,P lk,U ms,int srw){struct bucket*b=bk(cv);Q d=dl(ms);pthread_mutex_lock(&b->m);Q s=*cv;pthread_mutex_unlock(&b->m);if(srw)ReleaseSRW(lk);else LeaveCriticalSection_(lk);
  pthread_mutex_lock(&b->m);int r=0;while(*cv==s&&r!=ETIMEDOUT)r=waitb(b,d);U ok=*cv!=s;pthread_mutex_unlock(&b->m);if(srw==2)AcquireSRWLockShared_(lk);else if(srw)AcquireSRWLockExclusive_(lk);else EnterCriticalSection_(lk);if(!ok)err(1460);return ok;}
static U SleepConditionVariableSRW_(Q*c,P l,U ms,U f){return cvwait(c,l,ms,f&1?2:1);} static U SleepConditionVariableCS_(Q*c,P l,U ms){return cvwait(c,l,ms,0);}
static void WakeCV(Q*c){struct bucket*b=bk(c);pthread_mutex_lock(&b->m);++*c;pthread_cond_broadcast(&b->c);pthread_mutex_unlock(&b->m);}
static U InitOnceExecuteOnce_(Q*o,U(*fn)(P,P,P*),P a,P*ctx){struct bucket*b=bk(o);pthread_mutex_lock(&b->m);while((*o&3)==1)waitb(b,~0ull);if((*o&3)==2){if(ctx)*ctx=(P)(*o&~3ull);pthread_mutex_unlock(&b->m);return 1;}*o=1;pthread_mutex_unlock(&b->m);
  P c=0;U r=fn(o,a,&c);pthread_mutex_lock(&b->m);*o=r?((Q)c&~3ull)|2:0;pthread_cond_broadcast(&b->c);pthread_mutex_unlock(&b->m);if(ctx)*ctx=c;return r;}
static U InitOnceBeginInitialize_(Q*o,U f,U*pend,P*ctx){struct bucket*b=bk(o);pthread_mutex_lock(&b->m);while((*o&3)==1)waitb(b,~0ull);U done=(*o&3)==2;if(done){if(ctx)*ctx=(P)(*o&~3ull);}else if(!(f&1))*o=1;*pend=!done;pthread_mutex_unlock(&b->m);return done||!(f&1);}
static U InitOnceComplete_(Q*o,U f,P c){struct bucket*b=bk(o);pthread_mutex_lock(&b->m);*o=f&4?0:((Q)c&~3ull)|2;pthread_cond_broadcast(&b->c);pthread_mutex_unlock(&b->m);return 1;}
static void InitializeSListHead_(Q*h){h[0]=h[1]=0;}
static __thread P slots[1088]; static _Atomic U nslot; static U TlsAlloc_(void){U i=nslot++;if(i>=1088){err(8);return ~0u;}return i;} static P TlsGetValue_(U i){err(0);return i<1088?slots[i]:0;} static U TlsSetValue_(U i,P v){if(i>=1088){err(87);return 0;}slots[i]=v;return 1;} static U TlsFree_(U i){return 1;} static P flscb[1088]; static U FlsAlloc_(P cb){U i=TlsAlloc_();if(i<1088)flscb[i]=cb;return i;} static U FlsFree_(U i){if(i<1088)flscb[i]=0;return 1;}
// ---- handles
typedef struct{int type;int fd;int man;int64_t n,max;pthread_t th;Q(*fn)(P);P arg;U id,code;Q owner;}H; enum{EV=1,SEM,MTX,THR,STD,FIL,MAP};
static H*nh(int t){H*h=calloc(1,sizeof*h);h->type=t;return h;}
static P CreateEventW_(P s,U man,U init,P name){H*h=nh(EV);h->man=man;h->n=init!=0;err(0);return h;}
static P CreateSemaphoreA_(P s,int i,int m,P n){H*h=nh(SEM);h->n=i;h->max=m;err(0);return h;} static P CreateMutexA_(P s,U own,P n){H*h=nh(MTX);if(own){h->owner=GetCurrentThreadId_();h->n=1;}err(0);return h;}
static pthread_mutex_t HM=PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t HC=PTHREAD_COND_INITIALIZER;
static U SetEvent_(H*h){pthread_mutex_lock(&HM);h->n=1;pthread_cond_broadcast(&HC);pthread_mutex_unlock(&HM);return 1;} static U ResetEvent_(H*h){pthread_mutex_lock(&HM);h->n=0;pthread_mutex_unlock(&HM);return 1;}
static U ReleaseSemaphore_(H*h,int c,int*p){pthread_mutex_lock(&HM);if(p)*p=h->n;U r=h->n+c<=h->max;if(r)h->n+=c;pthread_cond_broadcast(&HC);pthread_mutex_unlock(&HM);return r;} static U ReleaseMutex_(H*h){pthread_mutex_lock(&HM);if(--h->n==0)h->owner=0;pthread_cond_broadcast(&HC);pthread_mutex_unlock(&HM);return 1;}
static int ready(H*h){return h->type==MTX?!h->n||h->owner==GetCurrentThreadId_():h->type==STD||h->n>0;} static void take(H*h){if(h->type==SEM||(h->type==EV&&!h->man))h->n--;else if(h->type==MTX){h->n++;h->owner=GetCurrentThreadId_();}}
static U WaitForMultipleObjects_(U n,H**h,U all,U ms){Q d=dl(ms);pthread_mutex_lock(&HM);for(;;){U k=0;for(U i=0;i<n;i++)if(ready(h[i])){if(!all){take(h[i]);pthread_mutex_unlock(&HM);return i;}k++;}if(all&&k==n){for(U i=0;i<n;i++)take(h[i]);pthread_mutex_unlock(&HM);return 0;}
  if(d==~0ull)pthread_cond_wait(&HC,&HM);else{Q t=clock_gettime_nsec_np(CLOCK_UPTIME_RAW);if(t>=d){pthread_mutex_unlock(&HM);return 258;}struct timespec s={(d-t)/1000000000,(d-t)%1000000000};pthread_cond_timedwait_relative_np(&HC,&HM,&s);}}}
static U WaitForSingleObject_(H*h,U ms){if((int64_t)h<0&&(int64_t)h>-16)die("wait on pseudo handle");return WaitForMultipleObjects_(1,&h,0,ms);} static U WaitForSingleObjectEx_(H*h,U ms,U a){return WaitForSingleObject_(h,ms);}
static __thread H*self;
// End of a thread: C++ thread_local destructors (the exe's TLS callbacks), then per-fiber data callbacks (C runtime), then wake whoever waits for it.
static void thread_end(U r){H*h=self;cndend();thread_detach();for(int k=0;k<4;k++){int any=0;for(U i=0;i<nslot&&i<1088;i++)if(flscb[i]&&slots[i]){P v=slots[i];slots[i]=0;((void(*)(P))flscb[i])(v);any=1;}if(!any)break;}
  pthread_mutex_lock(&HM);h->code=r;h->n=1;pthread_cond_broadcast(&HC);pthread_mutex_unlock(&HM);}
static void ExitThread_(U r){if(!self)die("ExitThread on a thread we did not start");thread_end(r);pthread_exit(0);} static void FreeLibraryAndExitThread_(P m,U r){ExitThread_(r);}
const char*modname(Q); static int carthread(P f){return !strcmp(modname((Q)f),"libbeamng.arm64.dll+0xe678");} // the thread that calculates one car
// The cars' calculations run at the "utility" class (0x11): macOS then puts many of them on the efficient cores, which leaves the fast ones cooler and free for drawing. Game time still keeps up with real time.
static void*run(void*a){H*h=self=a;if(carthread(h->fn))pthread_set_qos_class_self_np(QOS_CLASS_UTILITY,0);thread_attach(2);uint64_t id;pthread_threadid_np(0,&id);h->id=id;thread_end(h->fn(h->arg));return 0;}
static P CreateThread_(P s,size_t st,P fn,P arg,U fl,U*id){H*h=nh(THR);h->man=1;h->fn=fn;h->arg=arg;if(fl&4)die("CreateThread suspended");pthread_attr_t a;pthread_attr_init(&a);pthread_attr_setstacksize(&a,st>(8<<20)?(st+0x3fff)&~0x3fffull:8<<20);pthread_attr_setdetachstate(&a,PTHREAD_CREATE_DETACHED);
  if(pthread_create(&h->th,&a,run,h)){err(8);return 0;}while(!*(volatile U*)&h->id)sched_yield();if(id)*id=h->id;note("thread started at %s",modname((Q)fn));return h;}
static P GetStdHandle_(U n){static H s[3]={{STD,0},{STD,1},{STD,2}};U i=-10-(int)n;return i<3?s+i:(P)-1;} static U GetFileType_(H*h){return (int64_t)h<=0?0:h->type==STD?2:h->type==FIL?1:0;} static U GetConsoleMode_(H*h,U*m){err(6);return 0;}
static U SystemFunction036_(P b,U n){arc4random_buf(b,n);return 1;} static U BCryptGenRandom_(P a,P b,U n,U f){arc4random_buf(b,n);return 0;}
#include "files.inc"
#include "sys.inc"
#include "dinput.inc"
#include "pool.inc"
#include "crt.inc"
// ---- winsock (startup only)
static U WSAStartup_(U v,uint8_t*d){memset(d,0,408);R16(d)=v;R16(d+2)=0x202;return 0;} static U WSACleanup_(void){return 0;}
static U swap32(U v){return __builtin_bswap32(v);} static U swap16(U v){return __builtin_bswap16(v);}
// ---- table
#define F(n) {#n,n##_}
#include "sock.inc"
static struct{const char*n;P f;}T[]={SOCKS {"WS2_32.dll!#115",WSAStartup_},{"WS2_32.dll!#116",WSACleanup_},{"WS2_32.dll!#111",GetLastError_},{"WS2_32.dll!#112",SetLastError_},{"WS2_32.dll!#8",swap32},{"WS2_32.dll!#14",swap32},{"WS2_32.dll!#9",swap16},{"WS2_32.dll!#15",swap16},
F(GetLastError),F(SetLastError),F(MultiByteToWideChar),F(WideCharToMultiByte),F(GetACP),{"GetOEMCP",GetACP_},F(IsValidCodePage),F(GetCPInfo),F(GetStringTypeW),F(LCMapStringEx),F(LCMapStringW),F(CompareStringEx),F(CompareStringW),F(GetUserDefaultLCID),{"GetSystemDefaultLCID",GetUserDefaultLCID_},F(IsValidLocale),F(GetLocaleInfoEx),F(GetLocaleInfoW),
F(GetCommandLineA),F(GetProcessMemoryInfo),F(GetCommandLineW),F(GetModuleFileNameW),F(GetModuleFileNameA),F(GetModuleHandleW),F(GetModuleHandleA),F(GetModuleHandleExW),F(LoadLibraryExW),F(LoadLibraryW),F(LoadLibraryA),F(LoadLibraryExA),F(FreeLibrary),F(GetProcAddress),F(GetEnvironmentStringsW),F(FreeEnvironmentStringsW),F(GetEnvironmentVariableA),F(SetEnvironmentVariableW),F(GetStartupInfoW),F(GetCurrentProcess),F(GetCurrentThread),F(GetCurrentProcessId),F(GetCurrentThreadId),F(IsDebuggerPresent),F(SetUnhandledExceptionFilter),F(SetErrorMode),F(ExitProcess),F(TerminateProcess),F(IsProcessorFeaturePresent),F(EncodePointer),{"DecodePointer",EncodePointer_},F(OutputDebugStringA),F(OutputDebugStringW),F(RaiseException),F(RtlCaptureContext),F(RtlUnwindEx),F(RtlUnwind),F(RtlRestoreContext),F(RtlVirtualUnwind),F(RtlLookupFunctionEntry),F(GetSystemInfo),{"GetNativeSystemInfo",GetSystemInfo_},F(GlobalMemoryStatusEx),F(GetVersionExW),F(VerSetConditionMask),F(VerifyVersionInfoW),F(RtlPcToFileHeader),
F(GetSystemTimeAsFileTime),{"GetSystemTimePreciseAsFileTime",GetSystemTimeAsFileTime_},F(QueryPerformanceCounter),F(QueryPerformanceFrequency),F(GetTickCount64),F(GetTickCount),{"timeGetTime",GetTickCount_},F(timeBeginPeriod),{"timeEndPeriod",timeBeginPeriod_},F(GetSystemTime),F(FileTimeToSystemTime),F(GetTimeZoneInformation),F(Sleep),F(SwitchToThread),
F(GetProcessHeap),F(HeapAlloc),F(HeapFree),F(HeapReAlloc),F(HeapSize),F(LocalAlloc),F(LocalFree),F(VirtualAlloc),F(VirtualProtect),F(VirtualFree),F(mi_malloc),{"mi_new",mi_malloc_},{"mi_new_nothrow",mi_malloc_},F(mi_zalloc),F(mi_free),{"mi_free_size",mi_free_},{"mi_free_size_aligned",mi_free_},F(mi_malloc_aligned),{"mi_new_aligned",mi_malloc_aligned_},F(mi_realloc),F(mi_realloc_aligned),{"mi_option_set",nop},{"mi_thread_init",nop},{"mi_process_init",nop},{"mi_register_output",nop},{"mi_register_error",nop},{"mi_collect",nop},{"mi_stats_print_out",nop},
F(InitializeSRWLock),F(AcquireSRWLockExclusive),F(TryAcquireSRWLockExclusive),F(AcquireSRWLockShared),{"ReleaseSRWLockExclusive",ReleaseSRW},{"ReleaseSRWLockShared",ReleaseSRW},F(InitializeCriticalSectionEx),F(InitializeCriticalSectionAndSpinCount),F(InitializeCriticalSection),F(EnterCriticalSection),F(LeaveCriticalSection),F(DeleteCriticalSection),{"InitializeConditionVariable",InitializeSRWLock_},F(SleepConditionVariableSRW),F(SleepConditionVariableCS),{"WakeConditionVariable",WakeCV},{"WakeAllConditionVariable",WakeCV},F(InitOnceExecuteOnce),F(InitOnceBeginInitialize),F(InitOnceComplete),F(InitializeSListHead),F(TlsAlloc),F(TlsGetValue),F(TlsSetValue),F(TlsFree),F(FlsAlloc),{"FlsGetValue",TlsGetValue_},{"FlsSetValue",TlsSetValue_},F(FlsFree),
F(PropVariantClear),F(CreateEventW),{"CreateEventA",CreateEventW_},F(CreateSemaphoreA),F(CreateMutexA),F(SetEvent),F(ResetEvent),F(ReleaseSemaphore),F(ReleaseMutex),F(WaitForSingleObject),F(WaitForSingleObjectEx),F(WaitForMultipleObjects),F(CreateThread),F(ExitThread),F(FreeLibraryAndExitThread),{"SetThreadPriority",one},{"SetThreadAffinityMask",one},F(CloseHandle),F(GetStdHandle),F(GetFileType),F(GetConsoleMode),F(WriteFile),F(SystemFunction036),F(BCryptGenRandom),
F(CreateFileW),F(CreateFileA),F(ReadFile),F(SetFilePointerEx),F(SetFilePointer),F(GetFileSizeEx),F(GetFileSize),F(SetEndOfFile),F(FlushFileBuffers),F(GetFileAttributesW),F(GetFileAttributesExW),F(GetFileInformationByHandle),F(GetFileInformationByHandleEx),F(GetFinalPathNameByHandleW),F(FindFirstFileW),F(FindFirstFileExW),F(FindNextFileW),F(FindClose),F(CreateDirectoryW),F(DeleteFileW),F(CopyFileW),F(MoveFileExW),F(GetFullPathNameW),F(GetCurrentDirectoryW),F(SetCurrentDirectoryW),F(GetTempPathW),F(GetSystemDirectoryW),F(GetSystemWindowsDirectoryW),F(SHGetFolderPathW),F(GetDiskFreeSpaceExW),F(GetDriveTypeW),F(CreateFileMappingW),F(MapViewOfFile),F(UnmapViewOfFile),F(AreFileApisANSI),F(CoCreateInstance),{"RegOpenKeyExW",RegOpen_},{"RegOpenKeyExA",RegOpen_},{"RegQueryValueExW",RegQuery_},{"RegQueryValueExA",RegQuery_},{"RegGetValueW",RegQuery_},{"RegCloseKey",nop},{"CoInitialize",CoInit_},{"CoInitializeEx",CoInit_},{"CoUninitialize",nop},
F(SetFileInformationByHandle),F(SetFileTime),F(SystemTimeToFileTime),F(SystemTimeToTzSpecificLocalTime),F(CompareFileTime),F(GetComputerNameExA),F(GetVolumeInformationW),F(GetSystemPowerStatus),F(GetLogicalProcessorInformation),F(GetExitCodeThread),F(GetPriorityClass),F(SleepEx),F(timeGetDevCaps),F(GetConsoleWindow),F(ExpandEnvironmentStringsW),F(VirtualQuery),F(CoCreateGuid),F(CoTaskMemAlloc),F(GetDateFormatW),F(GetTimeFormatW),{"CoTaskMemFree",mi_free_},{"FormatMessageW",FormatMessage_},{"FormatMessageA",FormatMessage_},{"AllocConsole",zero},{"SetConsoleCtrlHandler",one},{"SetConsoleTitleA",one},{"SetProcessAffinityMask",one},{"SetProcessWorkingSetSizeEx",one},{"SetStdHandle",one},{"CreateHardLinkW",zero},{"CreateSymbolicLinkW",zero},{"SetConsoleMode",one},{"SetConsoleOutputCP",one},{"GetConsoleOutputCP",GetACP_},{"GetConsoleScreenBufferInfo",zero},{"GetConsoleScreenBufferInfoEx",zero},{"WriteConsoleInputA",zero},{"WriteConsoleW",zero},{"GetNumberOfConsoleInputEvents",zero},{"ReadConsoleInputW",zero},{"FillConsoleOutputCharacterA",zero},{"FillConsoleOutputAttribute",zero},{"GetConsoleCursorInfo",zero},{"SetConsoleCursorPosition",zero},{"WriteConsoleA",zero},{"SetConsoleCursorInfo",zero},{"ReadConsoleW",zero},{"SetConsoleScreenBufferInfoEx",zero},{"SetConsoleTextAttribute",zero},{"FreeConsole",one},F(FlushInstructionCache),{"CoSetProxyBlanket",zero},{"SetHandleInformation",one},
F(ReadDirectoryChangesW),F(GetOverlappedResult),F(CancelIo),F(CreateIoCompletionPort),F(PostQueuedCompletionStatus),F(GetQueuedCompletionStatus),
F(GetAdaptersInfo),F(GetAdaptersAddresses),F(GetTextMetricsW),F(GetTextExtentPoint32W),F(GetGlyphOutlineW),{"CreateCompatibleDC",gdiobj},{"CreateFontW",gdiobj},{"SelectObject",gdiobj},{"DeleteObject",one},{"DeleteDC",one},{"SetMapMode",one},{"SetTextAlign",zero},
F(MonitorFromPoint),F(GetSystemMetrics),F(GetMonitorInfoW),F(GetMonitorInfoA),F(EnumDisplayMonitors),F(EnumDisplaySettingsW),F(EnumDisplaySettingsA),F(GetDeviceCaps),F(MessageBoxA),F(MessageBoxW),{"CreateCompatibleBitmap",gdiobj},{"CreateSolidBrush",gdiobj},{"SetTextColor",zero},{"SetBkColor",zero},{"GetDC",gdiobj},{"ReleaseDC",one},{"LoadCursorW",gdiobj},{"LoadIconW",gdiobj},{"LoadCursorFromFileW",gdiobj},{"SetCursor",zero},{"MonitorFromWindow",MonitorFromPoint_},{"GetForegroundWindow",zero},{"GetFocus",zero},{"PeekMessageW",zero},{"SystemParametersInfoW",zero},{"GetKeyState",zero},
F(MapVirtualKeyW),F(DirectInput8Create),F(CreateThreadpoolWork),F(SubmitThreadpoolWork),F(CloseThreadpoolWork),F(FreeLibraryWhenCallbackReturns),F(StringFromCLSID),F(UuidToStringA),F(RpcStringFreeA),F(ToAscii),{"LoadKeyboardLayoutW",gdiobj},{"ActivateKeyboardLayout",gdiobj},{"GetDoubleClickTime",zero},{"GetCapture",zero},{"ReleaseCapture",one},{"ClipCursor",one},
{"InitSecurityInterfaceA",zero},
F(GetModuleHandleExA),
F(CreateNamedPipeW),F(WaitNamedPipeW),{"ConnectNamedPipe",zero},{"DisconnectNamedPipe",zero},{"PeekNamedPipe",zero},
F(CreateDXGIFactory1),F(CreateDXGIFactory2),F(D3D11CreateDevice),
F(DxcCreateInstance),
F(cef_string_utf8_clear),F(cef_string_utf8_set),F(cef_string_utf8_cmp),F(cef_string_userfree_utf8_free),{"cef_post_task",zero},{"cef_register_scheme_handler_factory",zero},{"cef_clear_scheme_handler_factories",zero},{"cef_execute_process",zero},{"cef_initialize",zero},{"cef_shutdown",zero},{"cef_do_message_loop_work",zero},{"cef_add_cross_origin_whitelist_entry",zero},{"cef_get_mime_type",zero},{"cef_base64_encode",zero},{"cef_uriencode",zero},{"cef_uridecode",zero},{"cef_value_create",zero},{"cef_request_context_get_global_context",zero},{"cef_browser_host_create_browser_sync",zero},{"cef_string_list_size",zero},{"cef_string_list_value",zero},{"cef_string_list_append",zero},{"cef_string_map_size",zero},{"cef_string_map_key",zero},{"cef_string_map_value",zero},{"cef_string_map_append",zero},{"cef_string_multimap_size",zero},{"cef_string_multimap_key",zero},{"cef_string_multimap_value",zero},{"cef_string_multimap_append",zero},{"cef_string_map_alloc",zero},{"cef_string_map_free",zero},{"cef_string_multimap_alloc",zero},{"cef_string_multimap_free",zero},{"cef_v8_value_create_int",zero},{"cef_v8_value_create_bool",zero},{"cef_string_list_free",zero},{"cef_string_list_alloc",zero},{"cef_v8_context_get_current_context",zero},{"cef_process_message_create",zero},{"cef_log",zero},{"cef_get_vlog_level",zero},{"cef_get_min_log_level",zero},{"cef_v8_value_create_function",zero},{"cef_v8_value_create_string",zero},{"cef_v8_value_create_object",zero},{"cef_task_runner_get_for_thread",zero},{"cef_parse_url",zero},
F(GetLocaleInfoA)};
extern P mac_export(const char*);
P find_export(const char*n){P m=mac_export(n);if(m)return m;for(size_t i=0;i<sizeof T/sizeof*T;i++)if(!strcmp(T[i].n,n))return T[i].f;return 0;}
