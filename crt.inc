// The parts of Microsoft's C and C++ runtime that the game's DLLs import as separate files, on top of the Mac's own C library.
#include <signal.h>
#include <sys/socket.h>
// ---- printf and scanf: Windows "long" is 32 bits, 64-bit is ll or I64
static void wfmt(const char*f,char*o,size_t c,int scan){char*e=o+c-8;while(*f&&o<e){if(*f!='%'){*o++=*f++;continue;}*o++=*f++;if(*f=='%'){*o++=*f++;continue;}
  if(scan&&*f=='*')*o++=*f++;while(*f&&strchr("-+ #0123456789.*'",*f)&&o<e)*o++=*f++;
  if(!strncmp(f,"I64",3)){*o++='l';*o++='l';f+=3;}else if(!strncmp(f,"I32",3))f+=3;else if(*f=='I'){*o++='l';*o++='l';f++;}else if(f[0]=='l'&&f[1]!='l'){f++;if(*f=='s'||*f=='c')note("printf with a wide string: %s",f);if(scan&&strchr("fFeEgGaA",*f))*o++='l';}else if(*f=='w')f++;
  else while(*f&&strchr("hlLzjt",*f)){*o++=*f++;}
  if(*f=='['){do *o++=*f++;while(*f&&*f!=']'&&o<e);}if(*f)*o++=*f++;}*o=0;}
static int c_vsprintf(Q op,char*b,size_t n,const char*f,P loc,char*va){char g[2048],*F=strlen(f)<900?g:malloc(strlen(f)*2+16);wfmt(f,F,F==g?sizeof g:strlen(f)*2+16,0);size_t cap=n>0x7fffffff?0x7fffffff:n;int r=vsnprintf(b,b?cap:0,F,(__builtin_va_list)va);if(F!=g)free(F);
  if((op&2)||!b)return r;if(r<0||(size_t)r>=n){if((op&1)&&n&&b)b[n-1]=0;return (size_t)r==n?r:-1;}return r;}
static int c_vfprintf(Q op,FILE*h,const char*f,P loc,char*va){char g[4096];wfmt(f,g,sizeof g,0);return vfprintf(h,g,(__builtin_va_list)va);}
static int c_vsscanf(Q op,const char*b,size_t n,const char*f,P loc,char*va){char g[1024];wfmt(f,g,sizeof g,1);return vsscanf(b,g,(__builtin_va_list)va);}
static FILE*c_iob(U i){return i==0?stdin:i==1?stdout:stderr;} static int*c_fmode(void){static int m;return &m;}
static FILE*c_fopen(const char*n,const char*m){char h[4096],k[8];int j=0;int g=host(n,h);for(;*m&&j<7;m++)if(strchr("rwab+",*m))k[j++]=*m;k[j]=0;if(g&&strpbrk(k,"wa+")){errno=EACCES;return 0;}FILE*f=fopen(h,k);return f;}
// ---- time: Windows struct tm is nine ints
static P tmout(struct tm*t){static __thread int o[9];int v[9]={t->tm_sec,t->tm_min,t->tm_hour,t->tm_mday,t->tm_mon,t->tm_year,t->tm_wday,t->tm_yday,t->tm_isdst};memcpy(o,v,36);return o;}
static struct tm tmin(const int*i){struct tm t={.tm_sec=i[0],.tm_min=i[1],.tm_hour=i[2],.tm_mday=i[3],.tm_mon=i[4],.tm_year=i[5],.tm_wday=i[6],.tm_yday=i[7],.tm_isdst=i[8]};return t;}
static P c_localtime(time_t*t){struct tm r;return localtime_r(t,&r)?tmout(&r):0;} static P c_gmtime(time_t*t){struct tm r;return gmtime_r(t,&r)?tmout(&r):0;}
static time_t c_mktime(int*i){struct tm t=tmin(i);time_t r=mktime(&t);memcpy(i,tmout(&t),36);return r;} static size_t c_strftime(char*o,size_t n,const char*f,const int*i){struct tm t=tmin(i);return strftime(o,n,f,&t);}
static double c_difftime(time_t a,time_t b){return a-b;} static int c_clock(void){static Q t0;Q t=clock_gettime_nsec_np(CLOCK_UPTIME_RAW);if(!t0)t0=t;return (t-t0)/1000000;}
static int c_strtol(const char*s,char**e,int b){long r=strtol(s,e,b);return r>0x7fffffff?0x7fffffff:r<-0x80000000l?-0x7fffffff-1:r;} static U c_strtoul(const char*s,char**e,int b){Q r=strtoull(s,e,b);return *s!='-'&&r>0xffffffff?0xffffffff:r;}
static P c_amalloc(size_t n,size_t a){return mi_malloc_aligned_(n,a);} static P c_setlocale(int c,const char*l){return "C";} static int*c_errno(void){return &errno;}
// ---- start and exit of a DLL
static void c_initterm(void(**a)(void),void(**e)(void)){for(;a<e;a++)if(*a)(*a)();} static int c_initterm_e(int(**a)(void),int(**e)(void)){for(;a<e;a++)if(*a){int r=(*a)();if(r)return r;}return 0;}
typedef struct{int(**a)(void),(**n)(void),(**e)(void);}ONX;
static int c_onx_init(ONX*t){memset(t,0,sizeof*t);return 0;} static int c_onx_reg(ONX*t,int(*f)(void)){if(t->n==t->e){size_t k=t->n-t->a,c=k?2*k:32;t->a=realloc(t->a,c*8);t->n=t->a+k;t->e=t->a+c;}*t->n++=f;return 0;}
static int c_onx_run(ONX*t){while(t->n>t->a){int(*f)(void)=*--t->n;if(f)f();}free(t->a);memset(t,0,sizeof*t);return 0;} static ONX atx; static int c_atexit(int(*f)(void)){return c_onx_reg(&atx,f);} static void c_cexit(void){c_onx_run(&atx);}
static Q c_beginthreadex(P s,U st,P fn,P arg,U fl,U*id){return (Q)CreateThread_(s,st,fn,arg,fl,id);}
static void c_abort(void){die("a game DLL called abort, from %s",modname((Q)__builtin_return_address(0)));} static void c_terminate(void){die("a game DLL called terminate, from %s",modname((Q)__builtin_return_address(0)));}
static void c_purecall(void){die("pure virtual call from %s",modname((Q)__builtin_return_address(0)));} static void c_exit(int c){ExitProcess_(c);}
// ---- C++ errors
extern void RaiseException_(U,U,U,Q*); extern __thread REC_*curexc;
typedef struct{const char*what;uint8_t own;}EXD; static void c_exccopy(EXD*f,EXD*t){if(f->own&&f->what){t->what=strdup(f->what);t->own=1;}else{t->what=f->what;t->own=0;}} static void c_excfree(EXD*e){if(e->own)free((P)e->what);e->what=0;e->own=0;}
static void c_throw(P obj,P ti){Q a[4]={0x19930520,(Q)obj,(Q)ti,0};if(!obj&&!ti){if(!curexc)die("rethrow without an exception");a[1]=curexc->info[1];a[2]=curexc->info[2];a[3]=curexc->info[3];}else a[3]=modbase((Q)ti);RaiseException_(0xE06D7363,1,4,a);}
static P c_curexc(void){static __thread P p;p=curexc;return &p;}
#define XF(n,m) static void n(const char*s){die("a game DLL raised a C++ error (" m "): %s, from %s",s,modname((Q)__builtin_return_address(0)));}
XF(x_range,"out of range") XF(x_len,"length") static void x_err(int c){die("a game DLL raised a C++ system error %d, from %s",c,modname((Q)__builtin_return_address(0)));} static void x_fn(void){die("empty std::function called from %s",modname((Q)__builtin_return_address(0)));}
static void c_eptr0(Q*p){p[0]=p[1]=0;} static void c_eptrcpy(Q*a,Q*b){a[0]=b[0];a[1]=b[1];} static uint8_t c_eptrb(Q*p){return p[0]!=0;} static void c_eptrcur(Q*p){static Q some[4];p[0]=curexc?(Q)some:0;p[1]=0;if(curexc)note("an exception was stored for another thread; its details are lost");} static void c_eptrre(Q*p){die("stored exception thrown again");}
static const char*c_sysmsg(int e){return strerror(e);}
// ---- C++ threads, locks, waits. Mutex: type +0, lock +16, owner +72, count +76. Condition: +8.
static int c_mtxlock(uint8_t*m){U me=GetCurrentThreadId_();if((R32(m)&0x100)&&R32(m+72)==me){R32(m+76)++;return 0;}AcquireSRWLockExclusive_((P)(m+16));R32(m+72)=me;R32(m+76)=1;return 0;}
static int c_mtxunlock(uint8_t*m){if(--R32(m+76)==0){R32(m+72)=~0u;ReleaseSRW((P)(m+16));}return 0;}
static int c_cndwait(uint8_t*c,uint8_t*m){U n=R32(m+76);R32(m+72)=~0u;R32(m+76)=0;cvwait((Q*)(c+8),m+16,~0u,1);R32(m+72)=GetCurrentThreadId_();R32(m+76)=n;return 0;} static int c_cndcast(uint8_t*c){WakeCV((Q*)(c+8));return 0;}
static __thread struct{uint8_t*c,*m;int*r;}atend[20]; static __thread int hasend; static void c_cndreg(uint8_t*c,uint8_t*m,int*r){hasend=1;for(int i=0;i<20;i++)if(!atend[i].c){atend[i].c=c;atend[i].m=m;atend[i].r=r;return;}die("too many end-of-thread signals");}
static void c_cndunreg(uint8_t*m){for(int i=0;i<20;i++)if(atend[i].m==m)atend[i].c=atend[i].m=0;} void cndend(void){if(hasend)for(int i=0;i<20;i++)if(atend[i].c){if(atend[i].r)*atend[i].r=1;uint8_t*c=atend[i].c,*m=atend[i].m;atend[i].c=atend[i].m=0;c_mtxunlock(m);c_cndcast(c);}}
static U c_ncpu(void){return sysconf(_SC_NPROCESSORS_ONLN);} static int c_join(H*h,U id,int*r){WaitForSingleObject_(h,~0u);if(r)*r=h->code;return 0;}
static int64_t c_qpc(void){return clock_gettime_nsec_np(CLOCK_UPTIME_RAW)/100;} static int64_t c_qpf(void){return 10000000;}
static int c_atwait(P s,P cmp,size_t n,U ms){struct bucket*b=bk(s);Q d=dl(ms);int r=0;pthread_mutex_lock(&b->m);if(!memcmp(s,cmp,n))r=waitb(b,d);pthread_mutex_unlock(&b->m);if(r==ETIMEDOUT){err(1460);return 0;}return 1;} static void c_atwake(P s){struct bucket*b=bk(s);pthread_mutex_lock(&b->m);pthread_cond_broadcast(&b->c);pthread_mutex_unlock(&b->m);}
// ---- background tasks (Concurrency runtime): tasks may wait for other tasks, so a thread is added whenever none is idle (64 at most)
static struct{void(*f)(P);P a;}wq[4096]; static U wqh,wqt; static int wqn,wqidle; static pthread_mutex_t wqm=PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t wqc=PTHREAD_COND_INITIALIZER;
static Q worker(P x){for(;;){pthread_mutex_lock(&wqm);wqidle++;while(wqh==wqt)pthread_cond_wait(&wqc,&wqm);wqidle--;void(*f)(P)=wq[wqh%4096].f;P a=wq[wqh%4096].a;wqh++;pthread_mutex_unlock(&wqm);f(a);}return 0;}
static int c_chore(P*c){pthread_mutex_lock(&wqm);int k=0;if(wqt-wqh+1>(U)wqidle&&wqn<64){wqn++;k=1;}if(wqt-wqh>=4096)die("task queue full");wq[wqt%4096].f=c[1];wq[wqt%4096].a=c[2];wqt++;c[0]=(P)1;pthread_cond_signal(&wqc);pthread_mutex_unlock(&wqm);if(k)CreateThread_(0,0,worker,0,0,0);return 0;}
static void c_chorefree(P*c){c[0]=0;} static void c_incontext(P t,P*fn,U b){P*i=fn[7];if(!i)x_fn();((void(*)(P))((P*)*i)[2])(i);((void(*)(P,U))((P*)*i)[4])(i,(P)i!=(P)fn);} static P c_taskctx(Q*t){t[0]=t[1]=0;return t;}
// ---- network: present, but every attempt to open a connection is refused
static int64_t n_sock(void){err(10013);return -1;} static int n_fail(void){err(10038);return -1;} static P n_null(void){err(11001);return 0;} static int n_gai(void){return 11001;} static int n_host(char*o,int n){snprintf(o,n,"localhost");return 0;} static U n_addr(const char*s){U a,b,c,d;return sscanf(s,"%u.%u.%u.%u",&a,&b,&c,&d)==4?a|b<<8|c<<16|d<<24:~0u;} static char*n_ntoa(U a){static __thread char b[16];snprintf(b,16,"%u.%u.%u.%u",a&255,a>>8&255,a>>16&255,a>>24);return b;}
static void c_nothing(void){}
#define L(n) {#n,n}
#define WS(n,f) {"WS2_32.dll!#" #n,f}
extern U CxxFrameHandler3(P,Q,P,P); static U c_searchon(void){return 1;}
static struct{const char*n;P f;}CT[]={L(memcpy),L(memmove),L(memset),L(memcmp),L(memchr),L(strlen),L(strnlen),L(strcmp),L(strncmp),L(strcpy),L(strncpy),L(strchr),L(strrchr),L(strstr),L(toupper),L(strerror),L(malloc),L(calloc),L(free),{"_aligned_malloc",c_amalloc},{"_aligned_free",free},{"_callnewh",zero},
 L(log10f),L(fmod),L(atan2),L(frexp),L(cosh),L(sinh),L(atan),L(tanh),L(ldexp),L(acos),L(trunc),L(asin),L(tan),L(cos),L(sin),L(exp),L(log10),L(log),L(roundf),L(logf),L(cosf),L(asinf),L(atan2f),L(modff),L(round),L(fmodf),L(modf),L(acosf),L(pow),L(sinf),L(powf),L(expf),L(tanf),L(atanf),L(floor),L(ceil),L(sqrt),L(sqrtf),
 L(fwrite),L(fread),L(fgets),L(fclose),L(fflush),L(fputc),{"fopen",c_fopen},{"__p__fmode",c_fmode},{"__acrt_iob_func",c_iob},{"__stdio_common_vsprintf",c_vsprintf},{"__stdio_common_vsscanf",c_vsscanf},{"__stdio_common_vfprintf",c_vfprintf},{"strtol",c_strtol},{"strtoul",c_strtoul},
 {"_difftime64",c_difftime},{"_localtime64",c_localtime},{"_gmtime64",c_gmtime},{"_mktime64",c_mktime},{"strftime",c_strftime},{"_time64",time},{"clock",c_clock},{"setlocale",c_setlocale},{"_errno",c_errno},
 {"abort",c_abort},{"exit",c_exit},{"terminate",c_terminate},{"__std_terminate",c_terminate},{"_purecall",c_purecall},{"_seh_filter_dll",zero},{"_initterm",c_initterm},{"_initterm_e",c_initterm_e},{"_cexit",c_cexit},{"_crt_atexit",c_atexit},{"_initialize_onexit_table",c_onx_init},{"_register_onexit_function",c_onx_reg},{"_execute_onexit_table",c_onx_run},{"_initialize_narrow_environment",zero},{"_configure_narrow_argv",zero},{"_beginthreadex",c_beginthreadex},
 {"__C_specific_handler",c_searchon},{"__CxxFrameHandler3",CxxFrameHandler3},{"_CxxThrowException",c_throw},{"__current_exception",c_curexc},{"__current_exception_context",c_curexc},{"__DestructExceptionObject",c_nothing},{"__std_exception_copy",c_exccopy},{"__std_exception_destroy",c_excfree},{"__std_type_info_destroy_list",c_nothing},{"DisableThreadLibraryCalls",one},
 {"?_Throw_Cpp_error@std@@YAXH@Z",x_err},{"?_Xout_of_range@std@@YAXPEBD@Z",x_range},{"?_Xlength_error@std@@YAXPEBD@Z",x_len},{"?_Xbad_function_call@std@@YAXXZ",x_fn},{"_Query_perf_counter",c_qpc},{"_Query_perf_frequency",c_qpf},{"?_Syserror_map@std@@YAPEBDH@Z",c_sysmsg},
 {"?__ExceptionPtrCreate@@YAXPEAX@Z",c_eptr0},{"?__ExceptionPtrDestroy@@YAXPEAX@Z",c_eptr0},{"?__ExceptionPtrCopy@@YAXPEAXPEBX@Z",c_eptrcpy},{"?__ExceptionPtrAssign@@YAXPEAXPEBX@Z",c_eptrcpy},{"?__ExceptionPtrToBool@@YA_NPEBX@Z",c_eptrb},{"?__ExceptionPtrCurrentException@@YAXPEAX@Z",c_eptrcur},{"?__ExceptionPtrRethrow@@YAXPEBX@Z",c_eptrre},
 {"_Mtx_lock",c_mtxlock},{"_Mtx_unlock",c_mtxunlock},{"_Cnd_wait",c_cndwait},{"_Cnd_broadcast",c_cndcast},{"_Cnd_register_at_thread_exit",c_cndreg},{"_Cnd_unregister_at_thread_exit",c_cndunreg},{"_Cnd_do_broadcast_at_thread_exit",cndend},{"_Thrd_id",GetCurrentThreadId_},{"_Thrd_hardware_concurrency",c_ncpu},{"_Thrd_join",c_join},
 {"__std_atomic_notify_one_direct",c_atwake},{"__std_atomic_notify_all_direct",c_atwake},{"__std_atomic_wait_direct",c_atwait},
 {"?_Schedule_chore@details@Concurrency@@YAHPEAU_Threadpool_chore@12@@Z",c_chore},{"?_Release_chore@details@Concurrency@@YAXPEAU_Threadpool_chore@12@@Z",c_chorefree},{"?_ReportUnobservedException@details@Concurrency@@YAXXZ",c_terminate},{"?GetCurrentThreadId@platform@details@Concurrency@@YAJXZ",GetCurrentThreadId_},{"?_CallInContext@_ContextCallback@details@Concurrency@@QEBAXV?$function@$$A6AXXZ@std@@_N@Z",c_incontext},
 {"?_Reset@_ContextCallback@details@Concurrency@@AEAAXXZ",c_nothing},{"?_Capture@_ContextCallback@details@Concurrency@@AEAAXXZ",c_nothing},{"?ReportUnhandledError@_ExceptionHolder@details@Concurrency@@AEAAXXZ",c_nothing},{"??0task_continuation_context@Concurrency@@AEAA@XZ",c_taskctx},{"?_LogScheduleTask@_TaskEventLogger@details@Concurrency@@QEAAX_N@Z",c_nothing},{"?_LogCancelTask@_TaskEventLogger@details@Concurrency@@QEAAXXZ",c_nothing},{"?_LogTaskCompleted@_TaskEventLogger@details@Concurrency@@QEAAXXZ",c_nothing},{"?_LogTaskExecutionCompleted@_TaskEventLogger@details@Concurrency@@QEAAXXZ",c_nothing},{"?_LogWorkItemStarted@_TaskEventLogger@details@Concurrency@@QEAAXXZ",c_nothing},{"?_LogWorkItemCompleted@_TaskEventLogger@details@Concurrency@@QEAAXXZ",c_nothing},
 WS(23,n_sock),WS(1,n_sock),WS(2,n_fail),WS(3,n_fail),WS(4,n_fail),WS(5,n_fail),WS(6,n_fail),WS(7,n_fail),WS(10,n_fail),WS(13,n_fail),WS(16,n_fail),WS(17,n_fail),WS(18,n_fail),WS(19,n_fail),WS(20,n_fail),WS(21,n_fail),WS(22,n_fail),WS(151,zero),WS(51,n_null),WS(52,n_null),WS(57,n_host),WS(11,n_addr),WS(12,n_ntoa),{"getaddrinfo",n_gai},{"getnameinfo",n_gai},{"freeaddrinfo",c_nothing}};
P crt_export(const char*n){for(size_t i=0;i<sizeof CT/sizeof*CT;i++)if(!strcmp(CT[i].n,n))return CT[i].f;return 0;}
