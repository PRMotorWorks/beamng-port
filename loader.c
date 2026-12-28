// Native macOS arm64 loader for BeamNG's ARM64 Windows program. The game file is only
// read; every patch below is made to the copy in memory.
#include "port.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <libkern/OSCacheControl.h>
#include <sys/mman.h>
#define PG 0x4000ull
#define UP(x) (((x)+PG-1)&~(PG-1))
void gfx_install(void);
#define WINMAIN_RVA 0x749d60u     // build 332972
uint8_t *img; Q isz; const char *gamedir; static pthread_key_t key; MOD mods[8]; int nmods; static uint8_t kuser[0x1000];
static uint8_t *thunks,*tp;
void note(const char *f,...){va_list a;va_start(a,f);fputs("[port] ",stdout);vprintf(f,a);va_end(a);putchar('\n');fflush(stdout);}
void die(const char *f,...){va_list a;va_start(a,f);fputs("STOP: ",stdout);vprintf(f,a);va_end(a);putchar('\n');fflush(stdout);_exit(3);}
uint8_t *teb(void){return pthread_getspecific(key);}
MOD*modof(Q a){for(int i=0;i<nmods;i++)if(a-(Q)mods[i].base<mods[i].size)return mods+i;return 0;} Q modbase(Q a){MOD*m=modof(a);return m?(Q)m->base:0;}
const char*modname(Q a){static __thread char b[4][80];static __thread int k;char*o=b[k++&3];MOD*m=modof(a);if(m)snprintf(o,80,"%s+0x%llx",m==mods?"image":m->name,a-(Q)m->base);else snprintf(o,80,"mac:0x%llx",a);return o;}
__attribute__((used)) static void missing(const char*n,Q lr){die("needs %s (called from %s)",n,modname(lr));}
__attribute__((naked)) static void trap(void){__asm__("mov x0,x16\n mov x1,x30\n b _missing\n");}
static void phys_end(void){P o=*(P*)(*(P*)(img+0x2a46770)+0x140);if(o)((void(*)(P))(*(P**)o)[0xc0/8])(o);}
__attribute__((used)) static void at_winmain(P inst,P prev,char*cmd,int show){
  note("*** WinMain reached: instance=%p (image=%p) prev=%p show=%d cmdline=\"%s\"",inst,img,prev,show,cmd?cmd:"(null)");
  gfx_install();
}
static void onsig(int s,siginfo_t*i,void*c){
  _STRUCT_ARM_THREAD_STATE64*r=&((ucontext_t*)c)->uc_mcontext->__ss;
  printf("SIGNAL %d pc=%s lr=%s fault=%p\n",s,modname(r->__pc),modname(r->__lr),i->si_addr);
  for(int k=0;k<29;k++)printf("x%d=%llx%c",k,r->__x[k],k%6==5?'\n':' ');
  Q fp=r->__fp; for(int k=0;k<12&&fp>0x100000000&&!(fp&7);k++){Q l=R64(fp+8);printf("\n  frame %s",modname(l));Q n=R64(fp);if(n<=fp)break;fp=n;}
  puts("");fflush(stdout);_exit(2);
}
// Thread-local data: every image has a block per thread. The list of threads is kept because a DLL can arrive after threads were started.
static Q*threads[4096]; static int nthr; static pthread_mutex_t TM=PTHREAD_MUTEX_INITIALIZER;
static void tls_block(MOD*mo,Q*arr){ if(!mo->tlsdir)return; uint8_t*d=mo->base+mo->tlsdir; Q a=R64(d),n=R64(d+8)-a; U z=R32(d+32); U al=(R32(d+36)>>20)&15; size_t A=al?1u<<(al-1):16; if(A<16)A=16;
    P m; posix_memalign(&m,A,n+z+A); memcpy(m,(P)a,n); memset((char*)m+n,0,z); arr[mo->idx]=(Q)m; }
static void tls_call(MOD*mo,int reason){ if(mo->tlsdir)for(Q*cb=(Q*)R64(mo->base+mo->tlsdir+24);cb&&*cb;cb++)((void(*)(P,U,P))*cb)(mo->base,reason,0); }
void thread_attach(int reason){
  uint8_t*t=calloc(1,0x4000); pthread_t me=pthread_self(); Q top=(Q)pthread_get_stackaddr_np(me); uint64_t id; pthread_threadid_np(0,&id);
  R64(t+8)=top; R64(t+0x10)=top-pthread_get_stacksize_np(me); R64(t+0x30)=(Q)t; R64(t+0x40)=getpid(); R64(t+0x48)=(U)id;
  static uint8_t *peb; if(!peb){peb=calloc(1,0x4000);R64(peb+0x10)=(Q)img;R64(peb+0x20)=(Q)calloc(1,0x1000);} R64(t+0x60)=(Q)peb;
  Q*arr=calloc(64,8); R64(t+0x58)=(Q)arr; pthread_setspecific(key,t);
  pthread_mutex_lock(&TM); if(nthr==4096)die("too many threads"); int me_=0; while(me_<nthr&&threads[me_])me_++; if(me_==nthr)nthr++; threads[me_]=arr; for(int i=0;i<nmods;i++)tls_block(mods+i,arr); pthread_mutex_unlock(&TM);
  for(int i=nmods-1;i>=0;i--)tls_call(mods+i,reason);
}
void thread_detach(void){ for(int i=0;i<nmods;i++)tls_call(mods+i,3); Q*arr=(Q*)R64(teb()+0x58); pthread_mutex_lock(&TM); for(int i=0;i<nthr;i++)if(threads[i]==arr)threads[i]=0; pthread_mutex_unlock(&TM); } // DLL_THREAD_DETACH
static void w(U v){R32(tp)=v;tp+=4;}
static U br(P from,P to){int64_t o=((uint8_t*)to-(uint8_t*)from)/4; if(o>=(1<<25)||o<-(1<<25))die("thunk out of range"); return 0x14000000|(o&0x3ffffff);}
static void site(uint32_t*p,int kind,int rt,int imm){   // kind 0: TEB pointer, 1: load from TEB, 2: KUSER_SHARED_DATA
  uint8_t*s=tp;
  if(kind==2){ w(0x58000040|rt); w(0x14000003); R64(tp)=(Q)kuser; tp+=8; }
  else { w(0xD53BD060|rt); w(0x927DF000|rt<<5|rt); w(0xF9400000|(U)key<<10|rt<<5|rt); if(kind) w(0xF9400000|(imm/8)<<10|rt<<5|rt); }
  w(br(tp,p+1)); while((Q)tp&7) w(0xd503201f); *p=br(p,s);
}
static uint8_t*lsh; static int lns; static Q ltsz;
static int shared(uint8_t*sh,int ns,Q o){for(int i=0;i<ns;i++){uint8_t*s=sh+40*i;if(!(R32(s+36)&0x20000000))continue;Q a=(R32(s+12)+o)&~(PG-1),e=UP(R32(s+12)+o+R32(s+8));for(int j=0;j<ns;j++){uint8_t*t=sh+40*j;Q x=R32(t+12)+o;if((R32(t+36)&0x80000000)&&x<e&&x+R32(t+8)>a)return 1;}}return 0;}
static uint8_t*map_image(const char*name){ // leaves the image writable; seal() finishes it
  char path[2048]; snprintf(path,sizeof path,"%s/BinArm64/%s",gamedir,name);
  FILE*f=fopen(path,"rb"); if(!f){perror(path);return 0;} fseek(f,0,SEEK_END); long n=ftell(f); rewind(f); uint8_t*d=malloc(n); if(fread(d,1,n,f)!=(size_t)n)die("cannot read %s",path); fclose(f);
  uint8_t*nt=d+R32(d+0x3c),*oh=nt+24,*sh=oh+R16(nt+20); int ns=R16(nt+6); if(R16(nt+4)!=0xaa64)die("%s is not ARM64",name);
  Q sz=UP(R32(oh+56)),tsz=nmods?4<<20:16<<20; uint8_t*b=mmap(0,sz+tsz+PG,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON,-1,0); if(b==MAP_FAILED)die("mmap");
  Q sh4=0;for(;sh4<4;sh4++)if(!shared(sh,ns,sh4*4096))break; if(sh4==4)die("%s: code and data share a memory page",name); b+=sh4*4096; thunks=tp=(uint8_t*)UP((Q)b+sz); // Windows sections start on 4 KB pages, Mac protection works on 16 KB
  if(!nmods){img=b;isz=sz;if(pthread_key_create(&key,0))die("tsd key");}
  memcpy(b,d,R32(oh+60)); for(int i=0;i<ns;i++){uint8_t*s=sh+40*i;U vs=R32(s+8),rs=R32(s+16);memcpy(b+R32(s+12),d+R32(s+20),rs<vs?rs:vs);}
  Q delta=(Q)b-R64(oh+24); R64(b+R32(d+0x3c)+24+24)=(Q)b; U rr=R32(oh+152),rz=R32(oh+156);
  for(U o=0;o<rz;){uint8_t*g=b+rr+o;U pg=R32(g),sz=R32(g+4);if(!sz)break;for(U k=8;k<sz;k+=2){U e=R16(g+k);if(e>>12==10)R64(b+pg+(e&0xfff))+=delta;}o+=sz;}
  MOD m={.base=b,.size=sz,.tlsdir=R32(oh+112+72),.idx=nmods,.name=name,.entry=(Q)b+R32(oh+16)}; int have=0,miss=0; if(m.tlsdir)R32(R64(b+m.tlsdir+16))=m.idx;
  for(uint8_t*im=b+R32(oh+120);R32(im+12);im+=20){char*dll=(char*)b+R32(im+12);Q*l=(Q*)(b+R32(im)),*t=(Q*)(b+R32(im+16));
    for(;*l;l++,t++){char*nm,*fn=0; if(*l>>63)asprintf(&nm,"%s!#%llu",dll,*l&0xffff);else{fn=(char*)b+(*l&0x7fffffff)+2;asprintf(&nm,"%s!%s",dll,fn);}
      P r=find_export(fn?fn:nm); if(!r&&nmods)r=crt_export(fn?fn:nm); if(r){*t=(Q)r;have++;continue;} miss++; if(nmods)note("%s: %s is missing",name,nm);
      *t=(Q)tp; w(0x58000090);w(0x580000b1);w(0xd61f0220);w(0xd503201f);R64(tp)=(Q)nm;tp+=8;R64(tp)=(Q)trap;tp+=8;}}
  int nl=0,nt_=0,nk=0;
  for(int i=0;i<ns;i++){uint8_t*s=sh+40*i;if(!(R32(s+36)&0x20000000))continue;
    for(uint32_t*p=(uint32_t*)(b+R32(s+12)),*e=p+R32(s+8)/4;p<e;p++){U v=*p,m=v&~31u,rt=v&31;
      if(rt==31)continue; if(m==0xF9402E40){site(p,1,rt,0x58);nl++;} else if(m==0xF9400A40){site(p,1,rt,0x10);nt_++;} else if(m==0xAA1203E0){site(p,0,rt,0);nt_++;}
      else if(m==0xD5384240)*p=0xD2800000|rt; /* mrs xN,CurrentEL -> 0 (user mode) */
      else if(m==0xD2AFFFC0||m==0x52AFFFC0){site(p,2,rt,0);nk++;}}}
  note("%s at %p; imports: %d implemented, %d still trapped; patched %d TLS loads, %d other x18 uses, %d shared-data reads",name,b,have,miss,nl,nt_,nk);
  lsh=sh;lns=ns;ltsz=tsz; pthread_mutex_lock(&TM); mods[nmods]=m; for(int i=0;i<nthr;i++)if(threads[i])tls_block(&mods[nmods],threads[i]); __sync_synchronize(); nmods++; pthread_mutex_unlock(&TM); return b;
}
// Physics library, copy in memory only.
// 1. The compiler left calls to functions of a single instruction inside its busiest loops: put that instruction in place of the call.
// 2. The search for close-by collision triangles imitates an Intel instruction the long way: same comparisons, shorter (tools/nearloop.s).
#include "nearloop.inc"
static void tune_physics(uint8_t*b){
  uint8_t*s=lsh;for(int i=0;i<lns&&!(R32(s+36)&0x20000000);i++)s+=40; U*lo=(U*)(b+R32(s+12)),*hi=lo+R32(s+8)/4;const U ret=0xd65f03c0;int n=0,two=0;
  for(U*p=lo;p<hi;p++)if(*p>>26==37){U*t=p+((int)(*p<<6)>>6);if(t<lo||t+2>=hi)continue;U x=*t;
    if(x==ret){*p=0xd503201f;n++;continue;}
    if(x==0xfd400010&&t[1]==0x6e180600&&t[2]==ret){*p=0x4d408400;two++;continue;} // ldr d16,[x0]; mov v0.d[1],v16.d[0] = ld1 {v0.d}[1],[x0]
    if(x==0x5e180410&&t[1]==0xfd000010&&t[2]==ret){*p=0x4d008400;two++;continue;} // mov d16,v0.d[1]; str d16,[x0] = st1 {v0.d}[1],[x0]
    if(t[1]!=ret)continue; U c=x>>25&15; if(c==10||c==11||c<4||(x&0x1f000000)==0x10000000||(x&0x3b000000)==0x18000000||(x&31)==30||(x>>5&31)==30||(x>>16&31)==30)continue; // jumps, anything relative to its own place, or using the return address
    *p=x;n++;}
  U*a=(U*)(b+0x2b614),*c=(U*)(b+0x2b8dc);int ok=a[0]==0x78c10668&&a[2]==0x6b16011f&&a[19]==0xf9403fa8&&a[62]==0xd1003268&&c[14]==0xf868db68;
  if(ok){memcpy(a,near1,sizeof near1);memcpy(c,near2,sizeof near2);} note("physics library: %d+%d calls replaced by the instruction they lead to, collision search %s",n,two,ok?"shortened":"left alone (different build)");
}
// LuaJIT's ARM64 interpreter enters a loop whose body is already compiled (JFORI) without the jump past the loop when a start value that is not a whole number lies beyond the end: the body then runs once.
// "for i = math.huge, 1" in the police chase script stopped traffic cars that way ("Error loading vehicle"). Same three instructions, other order: beyond the end -> the plain loop's exit, else -> compiled body.
#include "vec.inc"
static void fix_luajit(uint8_t*b){U*c=(U*)(b+0x2d18);if(c[0]==0x1e612000&&c[1]==0x785fe39c&&c[2]==0x54000f89&&c[3]==0x17ffffed&&R32(b+0x2c84)==0x9a958395){c[1]=0x54fffb48;c[2]=0x785fe39c;c[3]=0x1400007b;}else note("LuaJIT loop fix does not match this build");}
static void seal(uint8_t*b){
  if(mprotect(thunks,ltsz,PROT_READ|PROT_EXEC))die("mprotect thunks");
  for(int i=0;i<lns;i++){uint8_t*s=lsh+40*i;if(!(R32(s+36)&0x20000000))continue;Q a=((Q)b+R32(s+12))&~(PG-1),e=UP((Q)b+R32(s+12)+R32(s+8));if(mprotect((P)a,e-a,PROT_READ|PROT_EXEC))die("mprotect text");}
  __builtin___clear_cache((char*)b,(char*)thunks+ltsz);
}
P load_dll(const char*name){
  static pthread_mutex_t M=PTHREAD_MUTEX_INITIALIZER; pthread_mutex_lock(&M); for(int i=1;i<nmods;i++)if(!strcmp(mods[i].name,name)){pthread_mutex_unlock(&M);return mods[i].base;}
  uint8_t*b=map_image(name); if(b&&!strcmp(name,"libbeamng.arm64.dll")){tune_physics(b);fix_luajit(b);} if(b)seal(b); pthread_mutex_unlock(&M); if(!b)return 0; MOD*m=modof((Q)b); tls_call(m,1);
  U r=((U(*)(P,U,P))m->entry)(b,1,0); note("%s started: %u",name,r); return r?b:0;
}
P dll_export(MOD*m,const char*n){uint8_t*b=m->base,*e=b+R32(b+R32(b+0x3c)+24+112);U*nm=(U*)(b+R32(e+32));if((Q)n>=65536)for(U i=0;i<R32(e+24);i++)if(!strcmp((char*)b+nm[i],n))return b+R32(b+R32(e+28)+4*R16(b+R32(e+36)+2*i));return 0;}
int main(int ac,char**av){
  if(ac<2){puts("usage: loader <game folder>");return 1;} gamedir=av[1]; setvbuf(stdout,0,_IOLBF,0);
  if(!map_image("BeamNG.drive.arm64.exe"))return 1;
  // Chromium is off and its manager object is absent: four "is the browser ready?" reads (ldrb w8,[x8,#0x30]) become "no"
  static const uint32_t cef[]={0xd57244,0xd577a4,0xd58d94,0xd59794};
  for(int i=0;i<4;i++){uint32_t*c=(uint32_t*)(img+cef[i]);int k=1;while(k<6&&c[k]!=0x3940C108)k++;if(k==6)die("browser check not where expected");c[k]=0x52800008;}
  uint32_t*ty=(uint32_t*)(img+0x36a890); if(*ty!=0xD2800068)die("adapter type not where expected"); *ty=0xD2800088; // adapter type 3 (Null) -> 4 (Metal)
  uint32_t*wm=(uint32_t*)(img+WINMAIN_RVA); if(*wm!=0xa9ba53f3)die("WinMain not where expected: different game build");
  { uint8_t*s=tp; w(0xa9bf07e0);w(0xa9bf0fe2);w(0xa9bf7bfd);w(0x910003fd); w(0x58000050);w(0x14000003);R64(tp)=(Q)at_winmain;tp+=8; w(0xd63f0200);
    w(0xa8c17bfd);w(0xa8c10fe2);w(0xa8c107e0); w(*wm); w(br(tp,wm+1)); *wm=br(wm,s); }
  kuser[0x274+34]=1; /* ARMv8.1 atomics */ R32(kuser+0x26c)=10; R32(kuser+0x260)=22631; // NtMajorVersion, NtBuildNumber
  // Level shutdown calls the physics interface ([0x2a46770]+0x140, vtable +0xc0) without checking that it exists.
  { U*c=(U*)(img+0x1432c8); if(c[2]==0xf940a100&&c[3]==0xf9400008&&c[4]==0xf9406108&&c[5]==0xd63f0100){ // ldr x0,[x8,#0x140]; ldr x8,[x0]; ldr x8,[x8,#0xc0]; blr x8
      c[0]=0x58000090;c[1]=0xd63f0200;c[2]=0x14000004;c[3]=0xd503201f;R64(c+4)=(Q)phys_end; } // ldr x16,phys_end; blr x16; b past
    else note("physics shutdown patch does not match this build"); }
  // ModuleCEF shutdown uses the browser manager without checking that it exists: move its code down one instruction (the later re-check makes room) and test first.
  { U*c=(U*)(img+0xd3a328); if(c[0]==0xf9401d00&&c[1]==0xf9400008&&c[2]==0xf9400908&&c[3]==0xd63f0100&&c[6]==0xb4000320){
      memmove(c+1,c,24); c[0]=0xb4000000|(0x7c/4)<<5|8; } // cbz x8, 0xd3a3a4
    else note("browser shutdown patch does not match this build"); }
  // The menu layer has no picture until the web UI is ported; the game would write "Gui texture invalid" for every frame.
  // smaller texture copies: "use the Windows imaging library?" always answers no, so the game's own built-in code does it
  { U*c=(U*)(img+0x13d1088); if(c[0]==0xa9bf7bfd&&c[2]==0x37e00441){c[0]=0x52800000;c[1]=0xd65f03c0;} else note("mipmap patch does not match this build"); }
  // The game lets its overlay (minimap, tools) open windows of its own unless it runs full screen; we have one window, so always take the full-screen way: b.ne -> nop
  { U*c=(U*)(img+0xd5f4d0); if(c[0]==0x7100091f&&c[1]==0x54000081)c[1]=0xd503201f; else note("overlay window patch does not match this build"); }
  { U*c=(U*)(img+0xd39ab8); if(c[0]==(0x94000000|((0xe4ff58-0xd39ab8)/4&0x3ffffff))&&c[-1]==0x528008a0)c[0]=0xd503201f; else note("menu message patch does not match this build"); }
  // The page manager is ours (gauge.inc); the loading screen keeps skipping its extra redraws, which are made for Chromium: cbz x10 -> b
  fix_luajit(img); vecpatch(img);
  { U*c=(U*)(img+0x3beb80); if(c[0]==0xb4000b8a)c[0]=0x14000000|(0x170/4); else note("loading screen patch does not match this build: %08x",c[0]); }
  seal(img);
  static uint8_t alt[1<<17]; stack_t ss={.ss_sp=alt,.ss_size=sizeof alt}; sigaltstack(&ss,0);
  struct sigaction sa={.sa_sigaction=onsig,.sa_flags=SA_SIGINFO|SA_ONSTACK}; int sg[]={SIGSEGV,SIGBUS,SIGILL,SIGTRAP}; for(int i=0;i<4;i++)sigaction(sg[i],&sa,0);
  thread_attach(1); note("thread data ready, calling entry point");
  Q r=((Q(*)(P))mods[0].entry)(0); note("entry returned %llu",r); return 0;
}
