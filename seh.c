// Windows ARM64 structured exception handling, written from Microsoft's published
// .pdata/.xdata unwind format. Native Mac frames are never unwound: the two places where the
// loader calls game code during an exception leave a record saying where to resume.
#include "port.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{uint8_t b[0x390];}CTX;
#define CX(c,i) (*(Q*)((c)->b+8+8*(i)))      // x0..x28, 29=fp, 30=lr
#define CSP(c) (*(Q*)((c)->b+0x100))
#define CPC(c) (*(Q*)((c)->b+0x108))
#define CD(c,i) (*(Q*)((c)->b+0x110+16*(i)))
#define CFL(c) (*(U*)(c)->b)
#define TOCALL 0x20000000u
typedef REC_ REC; __thread REC_*curexc;
typedef struct{Q pc,base;uint32_t*fn;Q frame,target;CTX*ctx;P handler,data,hist;U scope;uint8_t unwound;P nv,res;}DC;
typedef struct{Q gp[11],fp[8];}NV;
typedef struct BND{struct BND*up;CTX*resume;}BND; static __thread BND*bnd;
// ---- register capture, restore, and the one trampoline used to call game handlers
#define SAVE "stp x0,x1,[x17,#8]\n stp x2,x3,[x17,#24]\n stp x4,x5,[x17,#40]\n stp x6,x7,[x17,#56]\n stp x8,x9,[x17,#72]\n stp x10,x11,[x17,#88]\n stp x12,x13,[x17,#104]\n stp x14,x15,[x17,#120]\n str x16,[x17,#136]\n stp x19,x20,[x17,#160]\n stp x21,x22,[x17,#176]\n stp x23,x24,[x17,#192]\n stp x25,x26,[x17,#208]\n stp x27,x28,[x17,#224]\n stp x29,x30,[x17,#240]\n str x30,[x17,#0x108]\n" \
 "stp q0,q1,[x17,#0x110]\n stp q2,q3,[x17,#0x130]\n stp q4,q5,[x17,#0x150]\n stp q6,q7,[x17,#0x170]\n stp q8,q9,[x17,#0x190]\n stp q10,q11,[x17,#0x1b0]\n stp q12,q13,[x17,#0x1d0]\n stp q14,q15,[x17,#0x1f0]\n stp q16,q17,[x17,#0x210]\n stp q18,q19,[x17,#0x230]\n stp q20,q21,[x17,#0x250]\n stp q22,q23,[x17,#0x270]\n stp q24,q25,[x17,#0x290]\n stp q26,q27,[x17,#0x2b0]\n stp q28,q29,[x17,#0x2d0]\n stp q30,q31,[x17,#0x2f0]\n" \
 "mov w16,#7\n movk w16,#0x2040,lsl #16\n str w16,[x17]\n str wzr,[x17,#4]\n"
__attribute__((naked)) void RtlCaptureContext_(CTX*c){__asm__("mov x17,x0\n mov x16,sp\n str x16,[x17,#0x100]\n" SAVE "ret\n");}
__attribute__((naked)) void RaiseException_(U code,U fl,U n,Q*a){__asm__("sub x17,sp,#0x3a0\n mov x16,sp\n str x16,[x17,#0x100]\n" SAVE "mov sp,x17\n mov x4,x17\n b _raise_c\n");}
__attribute__((naked)) void RtlUnwindEx_(P frame,P ip,REC*r,P ret,CTX*c,P hist){__asm__("sub x17,sp,#0x3a0\n mov x16,sp\n str x16,[x17,#0x100]\n" SAVE "mov sp,x17\n mov x5,x17\n b _unwind_c\n");}
__attribute__((naked)) void RtlUnwind_(P frame,P ip,REC*r,P ret){__asm__("sub x17,sp,#0x3a0\n mov x16,sp\n str x16,[x17,#0x100]\n" SAVE "mov sp,x17\n mov x4,#0\n mov x5,x17\n b _unwind_c\n");}
__attribute__((naked,noreturn)) static void loadctx(CTX*c){__asm__("mov x17,x0\n ldp q0,q1,[x17,#0x110]\n ldp q2,q3,[x17,#0x130]\n ldp q4,q5,[x17,#0x150]\n ldp q6,q7,[x17,#0x170]\n ldp q8,q9,[x17,#0x190]\n ldp q10,q11,[x17,#0x1b0]\n ldp q12,q13,[x17,#0x1d0]\n ldp q14,q15,[x17,#0x1f0]\n ldp q16,q17,[x17,#0x210]\n ldp q18,q19,[x17,#0x230]\n ldp q20,q21,[x17,#0x250]\n ldp q22,q23,[x17,#0x270]\n ldp q24,q25,[x17,#0x290]\n ldp q26,q27,[x17,#0x2b0]\n ldp q28,q29,[x17,#0x2d0]\n ldp q30,q31,[x17,#0x2f0]\n"
 "ldp x0,x1,[x17,#8]\n ldp x2,x3,[x17,#24]\n ldp x4,x5,[x17,#40]\n ldp x6,x7,[x17,#56]\n ldp x8,x9,[x17,#72]\n ldp x10,x11,[x17,#88]\n ldp x12,x13,[x17,#104]\n ldp x14,x15,[x17,#120]\n ldp x19,x20,[x17,#160]\n ldp x21,x22,[x17,#176]\n ldp x23,x24,[x17,#192]\n ldp x25,x26,[x17,#208]\n ldp x27,x28,[x17,#224]\n ldp x29,x30,[x17,#240]\n ldr x16,[x17,#0x100]\n ldr x17,[x17,#0x108]\n mov sp,x16\n br x17\n");}
__attribute__((naked)) static Q callgame(P fn,P a,Q b,P c,P d){__asm__("stp x29,x30,[sp,#-16]!\n mov x29,sp\n mov x16,x0\n mov x0,x1\n mov x1,x2\n mov x2,x3\n mov x3,x4\n blr x16\n .globl _callgame_ret\n_callgame_ret:\n ldp x29,x30,[sp],#16\n ret\n");}
extern uint8_t callgame_ret[];
// ---- function table lookup
static U fnlen(uint8_t*b,uint32_t*f){U u=f[1];return (u&3)?(u>>2&0x7ff)*4:(R32(b+u)&0x3ffff)*4;}
P RtlLookupFunctionEntry_(Q pc,Q*base,P hist){MOD*m=modof(pc);if(!m){*base=0;return 0;}Q r=pc-(Q)m->base;*base=(Q)m->base;uint8_t*oh=m->base+R32(m->base+0x3c)+24;U n=R32(oh+112+28)/8;uint32_t*t=(uint32_t*)(m->base+R32(oh+112+24));
  U lo=0,hi=n;while(lo<hi){U k=(lo+hi)/2;if(t[2*k]<=r)lo=k+1;else hi=k;}if(!lo)return 0;uint32_t*f=t+2*(lo-1);return r<f[0]+fnlen(m->base,f)?f:0;}
// ---- unwinding one frame (always from the function body: exceptions here come only from calls)
static void rx(CTX*c,int reg,int cnt,int pos){Q*s=(Q*)CSP(c)+(pos>0?pos:0);for(int i=0;i<cnt;i++)CX(c,19+reg+i)=s[i];if(pos<0)CSP(c)-=8*(int64_t)pos;}
static void rd(CTX*c,int reg,int cnt,int pos){Q*s=(Q*)CSP(c)+(pos>0?pos:0);for(int i=0;i<cnt;i++)CD(c,8+reg+i)=s[i];if(pos<0)CSP(c)-=8*(int64_t)pos;}
static void codes(CTX*c,uint8_t*p,uint8_t*e){int pair=2;while(p<e){U b=*p,v=p+1<e?b<<8|p[1]:0;int z=v&63,k=2;
  if(b<0x20){CSP(c)+=16*b;k=1;}else if(b<0x40){rx(c,0,pair,-(int)(b&31));pair=2;k=1;}else if(b<0x80){rx(c,10,2,b&63);k=1;}else if(b<0xc0){rx(c,10,2,-(int)(b&63)-1);k=1;}
  else if(b<0xc8)CSP(c)+=16*(v&0x7ff);else if(b<0xcc){rx(c,v>>6&15,pair,z);pair=2;}else if(b<0xd0){rx(c,v>>6&15,pair,-z-1);pair=2;}else if(b<0xd4)rx(c,v>>6&15,1,z);else if(b<0xd6)rx(c,v>>5&15,1,-(int)(v&31)-1);
  else if(b<0xd8){Q*s=(Q*)CSP(c)+z;CX(c,19+2*(v>>6&7))=s[0];CX(c,30)=s[1];}else if(b<0xda){rd(c,v>>6&7,pair,z);pair=2;}else if(b<0xdc){rd(c,v>>6&7,pair,-z-1);pair=2;}else if(b<0xde)rd(c,v>>6&7,1,z);else if(b==0xde)rd(c,v>>5&7,1,-(int)(v&31)-1);
  else if(b==0xe0){CSP(c)+=16*(p[1]<<16|p[2]<<8|p[3]);k=4;}else if(b==0xe1){CSP(c)=CX(c,29);k=1;}else if(b==0xe2)CSP(c)=CX(c,29)-8*p[1];else if(b==0xe3||b==0xe5)k=1;else if(b==0xe4)return;else if(b==0xe6){pair+=2;k=1;}else if(b==0xfc){CX(c,30)&=0x7fffffffffffull;k=1;}
  else die("unwind code 0x%x not supported",b);p+=k;}}
P RtlVirtualUnwind_(U type,Q base,Q pc,uint32_t*f,CTX*c,P*data,Q*frame,P nvp){P h=0;*data=0;
  if(f&&(f[1]&3)){U u=f[1];int F=u>>13&7,I=u>>16&15,H=u>>20&1,R=u>>21&3,fs=(u>>23&0x1ff)*16,is=I*8+(R==1?8:0),ds=F?F*8+8:0,sv=(is+ds+64*H+15)&~15;
    if(R>=2){CSP(c)=CX(c,29);Q*s=(Q*)CSP(c);CX(c,29)=s[0];CX(c,30)=s[1]&0x7fffffffffffull;}CSP(c)+=fs-sv;Q*s=(Q*)CSP(c);for(int i=0;i<I;i++)CX(c,19+i)=s[i];if(R==1)CX(c,30)=s[I];for(int i=0;i<ds/8;i++)CD(c,8+i)=s[is/8+i];CSP(c)+=sv;}
  else if(f){uint32_t*x=(uint32_t*)(base+f[1]);U w=*x++,ep=w>>22&31,cw=w>>27;if(!ep&&!cw){ep=*x&0xffff;cw=*x>>16&255;x++;}if(!(w>>21&1))x+=ep;codes(c,(uint8_t*)x,(uint8_t*)(x+cw));if((w>>20&1)&&(type&3)){x+=cw;h=(P)(base+*x);*data=x+1;}}
  CPC(c)=CX(c,30);CFL(c)|=TOCALL;*frame=CSP(c);return h;}
static int step(DC*d,CTX*c,NV*nv,U type){ // returns 0 at the end of the game's stack
  while(CPC(c)==(Q)callgame_ret){BND*b=bnd;while(b&&(Q)b<CSP(c))b=b->up;if(!b)die("exception lost its resume record");*c=*b->resume;}
  Q pc=CPC(c);if(!modof(pc))return 0;d->pc=pc;d->scope=0;d->unwound=(CFL(c)&TOCALL)!=0;for(int i=0;i<11;i++)nv->gp[i]=CX(c,19+i);for(int i=0;i<8;i++)nv->fp[i]=CD(c,8+i);d->nv=nv;
  if(d->unwound)pc-=4;d->fn=RtlLookupFunctionEntry_(pc,&d->base,0);d->handler=RtlVirtualUnwind_(type,d->base,pc,d->fn,c,&d->data,&d->frame,0);return 1;}
static void unhandled(REC*r,Q where){if(r->code==0xE06D7363&&r->n>=4){uint8_t*b=(P)r->info[3],*ti=(P)r->info[2],*ca=b+R32(ti+12),*ct=b+R32(ca+4);const char*nm=(char*)b+R32(ct+4)+16;
    die("uncaught C++ exception %s%s%s, thrown near %s",nm,strstr(nm,"error@std")||strstr(nm,"exception@std")?": ":"",strstr(nm,"error@std")||strstr(nm,"exception@std")?(R64(r->info[1]+8)?(char*)R64(r->info[1]+8):""):"",modname(r->addr));}
  die("uncaught exception 0x%x raised near %s, search ended at image+0x%llx",r->code,modname(r->addr),where-(Q)img);}
__attribute__((used)) void raise_c(U code,U fl,U n,Q*a,CTX*org){REC r={.code=code,.flags=fl&1,.addr=CPC(org),.n=n>15?15:n};if(a)memcpy(r.info,a,8*r.n);
  CTX c=*org;DC d={0};NV nv;BND b={bnd,org};d.ctx=&c;
  while(step(&d,&c,&nv,1)){again:if(!d.handler)continue;bnd=&b;Q v=callgame(d.handler,&r,d.frame,org,&d);bnd=b.up;
    if((U)v==0){if(fl&1)die("handler tried to continue a fatal exception");loadctx(org);}if((U)v==3){Q f;RtlVirtualUnwind_(0,d.base,d.pc-(d.unwound?4:0),d.fn,&c,&d.data,&f,0);goto again;}}
  unhandled(&r,CPC(&c));}
void RtlRestoreContext_(CTX*c,REC*r){Q sp=CSP(c);
  if(r&&r->code==0x80000029&&r->n>=1){CTX k=*c;BND b={bnd,&k};bnd=&b;Q pc=callgame((P)r->info[0],r,0,0,0);bnd=b.up;CPC(&k)=pc;while(bnd&&(Q)bnd<sp)bnd=bnd->up;loadctx(&k);}
  while(bnd&&(Q)bnd<sp)bnd=bnd->up;loadctx(c);}
__attribute__((used)) void unwind_c(Q end,Q ip,REC*r,Q ret,CTX*c,CTX*here){CTX lc;if(!c)c=&lc;*c=*here;CTX n=*c;REC own={.code=0xC0000027,.addr=CPC(c)};if(!r)r=&own;r->flags|=2|(end?0:4);
  DC d={0};NV nv;d.target=ip;d.ctx=c;BND b={bnd,c};
  while(step(&d,&n,&nv,2)){
    if(d.handler){if(end&&d.frame>end)die("unwind passed its target frame");if(d.frame==end)r->flags|=0x20;bnd=&b;Q v=callgame(d.handler,r,d.frame,c,&d);bnd=b.up;if((U)v!=1)die("unwind handler returned %u",(U)v);}
    if(d.frame==end)break;*c=n;}
  if(d.frame!=end&&end)die("unwind target not found");
  if(r->code!=0x80000029)CPC(c)=ip;else if(r->n>10&&r->info[10]==~0ull)r->info[10]=(Q)&nv;CX(c,0)=ret;RtlRestoreContext_(c,r);}
// ---- C++ exceptions inside the DLLs (the program has its own copy of this in its built-in runtime)
__attribute__((naked)) static Q funclet(P fn,Q*nv){__asm__("stp x29,x30,[sp,#-96]!\n stp x19,x20,[sp,#16]\n stp x21,x22,[sp,#32]\n stp x23,x24,[sp,#48]\n stp x25,x26,[sp,#64]\n stp x27,x28,[sp,#80]\n mov x16,x0\n mov x17,x1\n ldp x19,x20,[x17]\n ldp x21,x22,[x17,#16]\n ldp x23,x24,[x17,#32]\n ldp x25,x26,[x17,#48]\n ldp x27,x28,[x17,#64]\n ldr x29,[x17,#80]\n blr x16\n ldp x19,x20,[sp,#16]\n ldp x21,x22,[sp,#32]\n ldp x23,x24,[sp,#48]\n ldp x25,x26,[sp,#64]\n ldp x27,x28,[sp,#80]\n ldp x29,x30,[sp],#96\n ret\n");}
typedef struct{U magic,nstate,umap,ntry,tmap,nip,ipmap;int help;U es,fl;}FI; typedef struct{int to;U fn;}UW; typedef struct{int lo,hi,chi;U n,h;}TB; typedef struct{U adj,type;int obj;U fn,frame;}HT;
static int fstate(DC*d,FI*f){U pc=d->pc-d->base-(d->unwound?4:0);U*m=(U*)(d->base+f->ipmap);int s=-1;if(f->nip&&d->fn[0]>m[2*(f->nip-1)])return -1;for(U i=0;i<f->nip&&m[2*i]<=pc;i++)s=m[2*i+1];int h=*(int*)(d->frame+f->help);return h==-2?s:h;}
static void cleanup(DC*d,FI*f,Q*nv,int to){int s=fstate(d,f);UW*u=(UW*)(d->base+f->umap);while(s!=to&&s>=0&&s<(int)f->nstate){U fn=u[s].fn;s=u[s].to;*(int*)(d->frame+f->help)=s;if(fn)funclet((P)(d->base+fn),nv);}}
static Q runcatch(REC*r){Q frame=r->info[1];REC*o=(REC*)r->info[6];REC*was=curexc;curexc=o;Q ip=funclet((P)r->info[2],(Q*)r->info[10]);curexc=was;*(int*)(frame+r->info[4])=-2;
  Q tb=o->info[3];U dt=R32(o->info[2]+4);if(dt&&!(was&&was->info[1]==o->info[1]))((void(*)(P))(tb+dt))((P)o->info[1]);return ip;}
U CxxFrameHandler3(REC*r,Q frame,CTX*c,DC*d){FI*f=(FI*)(d->base+*(U*)d->data);Q*nv=((NV*)d->nv)->gp;
  if(r->flags&0x66){if(f->nstate&&!((r->flags&0x20)&&r->code!=0x80000029)){int to=(r->flags&0x20)?(int)r->info[3]:-1;cleanup(d,f,nv,to);if(r->flags&0x20)*(int*)(frame+f->help)=((UW*)(d->base+f->umap))[to].to;}else if(f->nstate)cleanup(d,f,nv,-1);return 1;}
  if(r->code!=0xE06D7363||!f->ntry)return 1;int s=fstate(d,f);TB*t=(TB*)(d->base+f->tmap);Q tb=r->info[3];U*ca=(U*)(tb+R32(r->info[2]+12));
  for(U i=0;i<f->ntry;i++,t++){if(s<t->lo||s>t->hi)continue;HT*h=(HT*)(d->base+t->h);for(U j=0;j<t->n;j++,h++){U*ct=0;char*want=h->type?(char*)d->base+h->type+16:"";
      if(*want){for(U k=0;k<ca[0]&&!ct;k++){U*x=(U*)(tb+ca[1+k]);if(!strcmp((char*)tb+x[1]+16,want))ct=x;}if(!ct)continue;}
      if(*want&&h->obj){P*o=(P*)(frame+h->obj);uint8_t*src=(P)r->info[1];if(ct[0]&1){src=*(P*)src;}else if(!(h->adj&8)&&!ct[6]){memcpy(o,src,ct[5]);goto go;}
        if(src){if((int)ct[3]>=0){src+=(int)ct[3];src+=*(int*)(*(uint8_t**)src+(int)ct[4]);}src+=(int)ct[2];}if((ct[0]&1)||(h->adj&8))*o=src;else((void(*)(P,P))(tb+ct[6]))(o,src);}
      go:;REC u={.code=0x80000029,.flags=1,.n=15};u.info[0]=(Q)runcatch;u.info[1]=frame;u.info[2]=d->base+h->fn;u.info[3]=t->lo;u.info[4]=(Q)(int64_t)f->help;u.info[6]=(Q)r;u.info[10]=~0ull;
      CTX k;RtlUnwindEx_((P)frame,(P)d->pc,&u,0,&k,0);}}
  return 1;}
