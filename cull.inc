// ---- hidden objects: a draw is left out when every copy of the object lies outside the picture, or behind things seen a moment ago.
// The engine sorts out most objects outside the view itself, but never tests for covered ones. Included by draw.inc.
// Test 1: the object's box, placed with the same numbers the shader uses, against the edges of the current view. A box between pixel centres draws nothing either.
// Test 2 (main view only): the box against a small copy (8x8 pixels per cell, farthest and nearest depth) of the depth image of an earlier frame, from that frame's viewpoint.
//   The area looked at is widened by how far things can have shifted since then (camera movement, plus 15 cm for leaves in the wind), so nothing appears late while driving.
#define ISTRIDE 144 // bytes per row of the instance list
#define HZT 8
#define HZN 4
typedef struct{id<MTLBuffer> b;int w,h,tw,th,state;Q age;float W[16];double eye[3];}HZ; // state: 0 free, 1 on the GPU, 2 ready
static HZ hz[HZN],*hzuse; static struct{int w,h;float*lo,*hi;}hzm[9]; static int hznm,hzdone; static const void*hzdep,*hzcand; static float hzW[16]; static double hzeye[3]; static Q hzage;
// boxes of mesh parts, kept until the mesh is written again
typedef struct{P vb,ib;int st,is,n;U vv,iv;float c[3],e[3];int ok;U gen;}BOX; static BOX*btab; static U bcap,bcount; static PM meshver;
static U mver(P o){MLOCK();U v=(U)(Q)pm_get(&meshver,o);MUNLOCK();return v;}
static int posfirst(P vb){P a=*(P*)(vb+0x50),e=*(P*)(vb+0x58);for(;a<e;a+=0x18)if(R32(a+0x10)!=~0u){U ty=R8(a+0x14);return !strcasecmp(estr(a+8),"POSITION")&&ty<7&&R32(img+0x2d2e1d0+ty*4)==6;}return 0;}
static BOX*boxof(U v0fl,P vb,P ib,int start,int istart,int n){if(bcount*2>=bcap){U oc=bcap;BOX*o=btab;bcap=oc?oc*2:8192;btab=calloc(bcap,sizeof*btab);for(U i=0;i<oc;i++)if(o[i].vb){U j=(U)(fnv(1,&o[i],28)&(bcap-1));while(btab[j].vb)j=(j+1)&(bcap-1);btab[j]=o[i];}free(o);}
  BOX k;memset(&k,0,sizeof k);k.vb=vb;k.ib=ib;k.st=start;k.is=istart;k.n=n;U j=(U)(fnv(1,&k,28)&(bcap-1));while(btab[j].vb&&memcmp(&btab[j],&k,28))j=(j+1)&(bcap-1);BOX*b=btab+j;U gen=__atomic_load_n(&meshgen,__ATOMIC_ACQUIRE);if(b->vb&&b->gen==gen)return b;U vv=mver(vb),iv=mver(ib);if(b->vb&&b->vv==vv&&b->iv==iv){b->gen=gen;return b;}if(!b->vb)bcount++;
  *b=k;b->vv=vv;b->iv=iv;b->gen=gen;if(vv>64||iv>64||(!posfirst(vb)&&!(v0fl&8))||gpubuf(vb)||gpubuf(ib))return b; // changes all the time: not worth measuring
  int road=v0fl>>3&1;P v=*(P*)(vb+0x88),x=*(P*)(ib+0x50);U sz=R32(vb+0x70),nv=R32(vb+0x30);int w=R32(ib+0x30);if(!v||!x||sz<12||istart<0||(Q)istart+n>R32(ib+0x34))return b;float lo[3]={INFINITY,INFINITY,INFINITY},hi[3]={-INFINITY,-INFINITY,-INFINITY};
  for(int i=0;i<n;i++){long q=start+(long)(w?((U*)x)[istart+i]:((uint16_t*)x)[istart+i]);if(q<0||q>=nv)return b;const float*p=(float*)(v+q*sz);float t[3];if(road){const U*u=(U*)p;t[0]=(u[0]&0x1fffff)*(2048.0f/0x1fffff);t[1]=((u[0]>>21|(u[1]&0x3ff)<<11)&0x1fffff)*(2048.0f/0x1fffff);t[2]=(u[1]>>10&0x1fffff)*(2048.0f/0x1fffff);p=t;}for(int c=0;c<3;c++){lo[c]=fminf(lo[c],p[c]);hi[c]=fmaxf(hi[c],p[c]);if(!(fabsf(p[c])<1e6f))return b;}}
  for(int c=0;c<3;c++){b->c[c]=(lo[c]+hi[c])/2;b->e[c]=(hi[c]-lo[c])/2;}b->ok=1;return b;}
// ---- the small depth copy
static id<MTLComputePipelineState> hzps(void){static id<MTLComputePipelineState> p;static int t;if(!t){t=1;NSError*e=nil;id<MTLLibrary> l=[dev newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal;kernel void hz(depth2d<float,access::read> d[[texture(0)]],device float*o[[buffer(0)]],uint2 g[[thread_position_in_grid]]){uint w=d.get_width(),h=d.get_height();uint tw=(w+7)/8,th=(h+7)/8;float a=1e9,b=-1e9;for(uint y=0;y<8;y++)for(uint x=0;x<8;x++){float v=d.read(min(g*8+uint2(x,y),uint2(w-1,h-1)));a=min(a,v);b=max(b,v);}uint i=g.y*tw+g.x;o[i]=a;o[tw*th+i]=b;}" options:nil error:&e];if(l)p=[dev newComputePipelineStateWithFunction:[l newFunctionWithName:@"hz"] error:&e];if(!p)note("depth copy for hidden objects: %s",e.localizedDescription.UTF8String);}return p;}
static void hzreduce(void){id<MTLTexture> x=(__bridge id<MTLTexture>)hzcand;hzcand=0;if(hzdone||!fb||!x)return;id<MTLComputePipelineState> p=hzps();if(!p)return;HZ*s=0;for(int i=0;i<HZN;i++)if(&hz[i]!=hzuse&&__atomic_load_n(&hz[i].state,__ATOMIC_ACQUIRE)!=1&&(!s||hz[i].age<s->age))s=&hz[i];if(!s)return;hzdone=1;
  int w=(int)x.width,h=(int)x.height,tw=(w+7)/8,th=(h+7)/8;if(!s->b||s->tw*s->th!=tw*th)s->b=[dev newBufferWithLength:(Q)tw*th*8 options:0];s->w=w;s->h=h;s->tw=tw;s->th=th;memcpy(s->W,hzW,64);memcpy(s->eye,hzeye,24);s->age=++hzage;__atomic_store_n(&s->state,1,__ATOMIC_RELEASE);hzdep=(__bridge const void*)x;
  id<MTLComputeCommandEncoder> e=[fb computeCommandEncoder];[e setComputePipelineState:p];[e setTexture:x atIndex:0];[e setBuffer:s->b offset:0 atIndex:0];[e dispatchThreads:MTLSizeMake(tw,th,1) threadsPerThreadgroup:MTLSizeMake(8,8,1)];[e endEncoding];
  [fb addCompletedHandler:^(id<MTLCommandBuffer> c){__atomic_store_n(&s->state,c.status==MTLCommandBufferStatusCompleted?2:0,__ATOMIC_RELEASE);}];}
// at the start of a frame: take the newest finished copy; the whole frame uses the same one
static void hzframe(void){hzdone=0;hzcand=0;HZ*s=0;for(int i=0;i<HZN;i++)if(__atomic_load_n(&hz[i].state,__ATOMIC_ACQUIRE)==2&&(!s||hz[i].age>s->age))s=&hz[i];if(s&&s->age+4<hzage+1)s=0;if(s==hzuse)return;hzuse=s;if(!s)return;
  int w=s->tw,h=s->th;const float*f=s->b.contents;for(hznm=0;hznm<9;hznm++){__typeof__(hzm[0])*m=&hzm[hznm];if(m->w*m->h!=w*h){free(m->lo);free(m->hi);m->lo=malloc(w*h*4);m->hi=malloc(w*h*4);}m->w=w;m->h=h;
    if(!hznm){memcpy(m->lo,f,w*h*4);memcpy(m->hi,f+w*h,w*h*4);}else{__typeof__(m) q=m-1;for(int y=0;y<h;y++)for(int x=0;x<w;x++){int x0=x*2,y0=y*2,x1=MIN(x0+1,q->w-1),y1=MIN(y0+1,q->h-1);float*a=q->lo,*b=q->hi;m->lo[y*w+x]=fminf(fminf(a[y0*q->w+x0],a[y0*q->w+x1]),fminf(a[y1*q->w+x0],a[y1*q->w+x1]));m->hi[y*w+x]=fmaxf(fmaxf(b[y0*q->w+x0],b[y0*q->w+x1]),fmaxf(b[y1*q->w+x0],b[y1*q->w+x1]));}}
    if(w<=2&&h<=2){hznm++;break;}w=(w+1)/2;h=(h+1)/2;}}
#include <arm_neon.h>
// farthest and nearest depth in a rectangle of pixels
static void hzrange(int x0,int y0,int x1,int y1,float*lo,float*hi){x0/=HZT;y0/=HZT;x1/=HZT;y1/=HZT;int l=0;while(l<hznm-1&&(x1-x0>5||y1-y0>5)){x0>>=1;y0>>=1;x1>>=1;y1>>=1;l++;}*lo=1e9;*hi=-1e9;int W=hzm[l].w;x1=MIN(x1,W-1);if(x1-x0>=3&&x1-x0<=7){float32x4_t a=vdupq_n_f32(1e9),b=vdupq_n_f32(-1e9);for(int y=y0;y<=y1&&y<hzm[l].h;y++){const float*p=hzm[l].lo+y*W,*q=hzm[l].hi+y*W;a=vminnmq_f32(a,vminnmq_f32(vld1q_f32(p+x0),vld1q_f32(p+x1-3)));b=vmaxnmq_f32(b,vmaxnmq_f32(vld1q_f32(q+x0),vld1q_f32(q+x1-3)));}*lo=vminnmvq_f32(a);*hi=vmaxnmvq_f32(b);return;}for(int y=y0;y<=y1&&y<hzm[l].h;y++)for(int x=x0;x<=x1&&x<hzm[l].w;x++){*lo=fminf(*lo,hzm[l].lo[y*hzm[l].w+x]);*hi=fmaxf(*hi,hzm[l].hi[y*hzm[l].w+x]);}}
static inline void mul44(float*o,const float*a,const float*b){float32x4_t A=vld1q_f32(a),B=vld1q_f32(a+4),C=vld1q_f32(a+8),D=vld1q_f32(a+12);for(int c=0;c<4;c++){float32x4_t v=vld1q_f32(b+c*4);vst1q_f32(o+c*4,vfmaq_laneq_f32(vfmaq_laneq_f32(vfmaq_laneq_f32(vmulq_laneq_f32(A,v,0),B,v,1),C,v,2),D,v,3));}} // columns, as in the shaders
static int hztail(HZ*s,double d2,float x0,float x1,float y0,float y1,float zn,float mx,float nx,float my,float ny,int front,int bias){
  // parts outside the old picture are unknown. That matters only if they can be inside the picture now (n/m: how far the corners were from their present place)
  if(x0<-1||x1>1||y0<-1||y1>1){const float t=.0015f;if(!front||(x1>1&&mx>t)||(x0<-1&&nx<-t)||(y1>1&&my>t)||(y0<-1&&ny<-t))return 0;x0=fmaxf(x0,-1);x1=fminf(x1,1);y0=fmaxf(y0,-1);y1=fminf(y1,1);if(x0>=x1||y0>=y1)return 0;}
float X0=(x0*.5f+.5f)*s->w-2,X1=(x1*.5f+.5f)*s->w+2,Y0=(.5f-y1*.5f)*s->h-2,Y1=(.5f-y0*.5f)*s->h+2,lo,hi;
  {const float*W=s->W;hzrange(MAX((int)X0,0),MAX((int)Y0,0),MIN((int)X1,s->w-1),MIN((int)Y1,s->h-1),&lo,&hi);if(zn>=lo)return 0;float n=W[3]*W[3]+W[7]*W[7]+W[11]*W[11],A=(W[2]*W[3]+W[6]*W[7]+W[10]*W[11])/n,B=W[14]-A*W[15],k=sqrtf(W[0]*W[0]+W[4]*W[4]+W[8]*W[8])*s->w*.5f;
    float r=0;for(int i=0;i<2;i++){float v=B/(hi-A);if(!(v>.05f))return 0;r=k*(sqrtf((float)d2)*1.1f+.15f)/v;if(r>s->w*.25f)return 0;hzrange(MAX((int)(X0-r),0),MAX((int)(Y0-r),0),MIN((int)(X1+r),s->w-1),MIN((int)(Y1+r),s->h-1),&lo,&hi);}}
  return zn*(bias?1.01f:1.0005f)<lo;}
// is an image of this size the main picture? With the game's render scale (33 to 100 %) it is smaller than the window, in the same shape
static int mainview(int w,int h){if(!mainwin)return 0;int W=mainwin->w,H=mainwin->h;if(w==W&&h==H)return 1;return w<=W&&h<=H&&w*100>=W*32&&abs(w*H-h*W)<=2*MAX(W,H);}
// the eight corners of a box in view coordinates (view matrix W for a viewpoint at eye, object matrix O with an absolute position), all at once: q[0..3] = x y z w of the corners, two vectors each
typedef struct{float32x4_t a,b;}F8;
static inline F8 f8div(F8 x,F8 y){return (F8){vmulq_f32(x.a,y.a),vmulq_f32(x.b,y.b)};} // y holds 1/w
static inline float f8min(F8 x){return vminnmvq_f32(vminnmq_f32(x.a,x.b));} static inline float f8max(F8 x){return vmaxnmvq_f32(vmaxnmq_f32(x.a,x.b));}
static inline F8 f8inv(F8 w){float32x4_t o=vdupq_n_f32(1);return (F8){vdivq_f32(o,w.a),vdivq_f32(o,w.b)};}
static inline int f8over(F8 x,float v){float32x4_t t=vdupq_n_f32(v);return vminvq_u32(vandq_u32(vcgtq_f32(x.a,t),vcgtq_f32(x.b,t)))!=0;}
static inline int f8gt(F8 x,F8 y){return vminvq_u32(vandq_u32(vcgtq_f32(x.a,y.a),vcgtq_f32(x.b,y.b)))!=0;}
static inline void corners8(F8 q[4],const float*W,const double*eye,const float*O,const float*c,const float*e){float R[16],M[16];memcpy(R,O,64);for(int i=0;i<3;i++)R[12+i]=(float)(O[12+i]-eye[i]);mul44(M,W,R);
  float32x4_t X=vld1q_f32(M),Y=vld1q_f32(M+4),Z=vld1q_f32(M+8),m=vfmaq_n_f32(vfmaq_n_f32(vfmaq_n_f32(vld1q_f32(M+12),X,c[0]),Y,c[1]),Z,c[2]);X=vmulq_n_f32(X,e[0]);Y=vmulq_n_f32(Y,e[1]);Z=vmulq_n_f32(Z,e[2]);
  float32x4_t p=vsubq_f32(m,Z),n=vaddq_f32(m,Z);static const uint32_t sy[4]={1u<<31,1u<<31,0,0},sx[4]={1u<<31,0,1u<<31,0};uint32x4_t SY=vld1q_u32(sy),SX=vld1q_u32(sx);
#define SGN(v,s) vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(v),s))
#define F8C(i) {float32x4_t y=SGN(vdupq_laneq_f32(Y,i),SY),x=SGN(vdupq_laneq_f32(X,i),SX);q[i].a=vaddq_f32(vaddq_f32(vdupq_laneq_f32(p,i),y),x);q[i].b=vaddq_f32(vaddq_f32(vdupq_laneq_f32(n,i),y),x);}
  F8C(0)F8C(1)F8C(2)F8C(3)}
static inline int outside8(const F8 q[4]){F8 m={vnegq_f32(q[3].a),vnegq_f32(q[3].b)};return f8gt(q[0],q[3])||f8gt(m,q[0])||f8gt(q[1],q[3])||f8gt(m,q[1]);}
// so small that it lies between the centres of the pixels: draws nothing
static inline int tiny8(const F8 q[4],const int*vp){if(!f8over(q[3],.01f))return 0;F8 w1=f8inv(q[3]),x=f8div(q[0],w1),y=f8div(q[1],w1);float x0=f8min(x),x1=f8max(x),y0=f8min(y),y1=f8max(y);
  const float m=.02f;float w=vp[2]*.5f,h=vp[3]*.5f;return floorf((x1+1)*w-.5f+m)<ceilf((x0+1)*w-.5f-m)||floorf((1-y0)*h-.5f+m)<ceilf((1-y1)*h-.5f-m);}
static int hzhidden8(const double*eye,const float*O,const float*c,const float*e,const F8 now[4],int bias){HZ*s=hzuse;F8 q[4];double d2=0;for(int i=0;i<3;i++){double d=eye[i]-s->eye[i];d2+=d*d;}if(d2>16)return 0;corners8(q,s->W,s->eye,O,c,e);
  if(!f8over(q[3],.05f))return 0;F8 w1=f8inv(q[3]),x=f8div(q[0],w1),y=f8div(q[1],w1),z=f8div(q[2],w1);int front=f8over(now[3],.05f);float mx=-1e9,nx=1e9,my=-1e9,ny=1e9;
  float x0=f8min(x),x1=f8max(x),y0=f8min(y),y1=f8max(y);if(front&&(x0<-1||x1>1||y0<-1||y1>1)){F8 a={vsubq_f32(x.a,vdivq_f32(now[0].a,now[3].a)),vsubq_f32(x.b,vdivq_f32(now[0].b,now[3].b))},b={vsubq_f32(y.a,vdivq_f32(now[1].a,now[3].a)),vsubq_f32(y.b,vdivq_f32(now[1].b,now[3].b))};mx=f8max(a);nx=f8min(a);my=f8max(b);ny=f8min(b);}
  return hztail(s,d2,x0,x1,y0,y1,f8max(z),mx,nx,my,ny,front,bias);}
// 0 draw it, 1 outside the picture, 2 covered. ni copies starting at row bi
static int hidden(ShOut*v,ShOut*p,BD b,P ds,P vb,P ib,int start,int istart,int n,U bi,U ni,UT dep,const int*vp){
  U fl=v->wg[0];if(!(fl&1)||!vb||!ib||R32(vb+0x74)!=0)return 0;CBD*s=b->cbo[0],*pr=b->cbo[1],*in=b->cbo[2];if(!s||!pr||s->n<656||pr->n<92)return 0;const float*sc=(float*)s->p,*L=(float*)pr->p;
  const uint8_t*rows=0;if(fl&4){UB x=b->sb[spc(b,4)][3];if(!x||(Q)(bi+ni)*ISTRIDE>x.length)return 0;rows=(uint8_t*)x.contents+(Q)bi*ISTRIDE;}else{if(!in||in->n<80||ni!=1)return 0;rows=in->p;}
  BOX*k=boxof(fl,vb,ib,start,istart,n);if(!k->ok)return 0;const float*W=sc+88,*ey=sc+160,*rm=sc+120;double eye[3]={(double)ey[0]+rm[0],(double)ey[1]+rm[1],(double)ey[2]+rm[2]};
  int main=dep&&mainview((int)tinfo(dep)->w,(int)tinfo(dep)->h),on=ds&&R8(ds+0x11d)&&(!R8(ds+0x12e)||(sop(R32(ds+0x130))==MTLStencilOperationKeep&&sop(R32(ds+0x134))==MTLStencilOperationKeep)); // a covered object must leave no mark in the stencil either
 if(main&&on&&R8(ds+0x11e)&&!hzdone&&!hzcand){hzcand=(__bridge const void*)dep;memcpy(hzW,W,64);memcpy(hzeye,eye,24);}
  int hzok=main&&on&&hzuse&&(__bridge const void*)dep==hzdep&&hzuse->w==(int)tinfo(dep)->w&&hzuse->h==(int)tinfo(dep)->h&&!p->nuav,cov=0;
  for(U i=0;i<ni;i++){const float*r=(float*)(rows+(Q)i*ISTRIDE);float e[3]={k->e[0],k->e[1],k->e[2]};if(fl&2&&(r[16]||r[17]||r[18])){const float*wp=L+16;float a=1+fabsf((fabsf(k->c[2])+e[2])*wp[0]);a*=a;a=a*a-a;float g=2*fabsf(wp[2])+3*fabsf(wp[1])+2*hypotf(r[16],r[17])*a;for(int c=0;c<3;c++)e[c]+=g;} // room for swaying in the wind
    float O[16];F8 q[4];mul44(O,r,L);corners8(q,W,eye,O,k->c,e);if(outside8(q)||tiny8(q,vp))continue;if(!hzok||!hzhidden8(eye,O,k->c,e,q,*(float*)(ds+0x124)!=0||*(float*)(ds+0x128)!=0))return 0;cov=1;}
  return cov?2:1;}
