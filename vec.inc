// ---- Vector maths of the game program. It was written for Intel's vector instructions; the ARM64 build runs a few of them through small imitation
// functions of up to 60 instructions each (stack check included). The M4 has the same operations as single instructions. Results are the same bit for bit;
// only which "not a number" comes out can differ. Changed in the memory copy only.
#pragma clang fp contract(off)
#include <arm_neon.h>
// 0x23c75c: is a box outside one of the planes i..n-1? b: smallest x y z, largest x y z. A plane: normal and distance
static U boxoutside(P self,const float*b,U i,U n){
  const float*p=*(const float**)(self+8); float32x4_t lo=vld1q_f32(b),hi={b[3],b[4],b[5],0},c=vaddq_f32(hi,lo),e=vsubq_f32(hi,lo);
  do{ float32x4_t q=vld1q_f32(p+4*(Q)i),s=vaddq_f32(vmulq_f32(c,q),vmulq_f32(e,vabsq_f32(q))); float r=(s[0]+s[1])+s[2],d=q[3]*-2.0f; if(!(r>=d))return 1; }while(++i<n);
  return 0;}
#define IN "fmov d17,x0\n mov v17.d[1],x1\n fmov d16,x2\n mov v16.d[1],x3\n"
#define OUT "fmov x0,d17\n mov x1,v17.d[1]\n ret\n"
#define VF(n,body) __asm__(".text\n.p2align 2\n_" #n ":\n" body "_" #n "_e:\n"); extern const uint8_t n[],n##_e[];
VF(v_add,IN "fadd v17.4s,v17.4s,v16.4s\n" OUT) VF(v_sub,IN "fsub v17.4s,v17.4s,v16.4s\n" OUT) VF(v_mul,IN "fmul v17.4s,v17.4s,v16.4s\n" OUT) VF(v_div,IN "fdiv v17.4s,v17.4s,v16.4s\n" OUT)
VF(v_adds,IN "fadd s18,s17,s16\n mov v17.s[0],v18.s[0]\n" OUT)
VF(v_mins,IN "fcmp s17,s16\n fcsel s18,s17,s16,mi\n mov v17.s[0],v18.s[0]\n" OUT) VF(v_maxs,IN "fcmp s17,s16\n fcsel s18,s17,s16,gt\n mov v17.s[0],v18.s[0]\n" OUT)
VF(v_sqrts,"fmov d17,x0\n mov v17.d[1],x1\n fsqrt s18,s17\n mov v17.s[0],v18.s[0]\n" OUT)
VF(v_shuf,"sub sp,sp,#32\n stp x0,x1,[sp]\n stp x2,x3,[sp,#16]\n add x12,sp,#16\n and x8,x4,#3\n ldr w0,[sp,x8,lsl #2]\n ubfx x9,x4,#2,#2\n ldr w9,[sp,x9,lsl #2]\n ubfx x10,x4,#4,#2\n ldr w1,[x12,x10,lsl #2]\n ubfx x11,x4,#6,#2\n ldr w11,[x12,x11,lsl #2]\n orr x0,x0,x9,lsl #32\n orr x1,x1,x11,lsl #32\n add sp,sp,#32\n ret\n")
static const struct{U at,room;const uint8_t*a,*e;const char*n;}vf[]={{0x106aa48,0x240,v_add,v_add_e,"add"},{0x106ac88,0xc8,v_adds,v_adds_e,"add one"},{0x106ad50,0x290,v_div,v_div_e,"divide"},{0x106afe0,0xd0,v_maxs,v_maxs_e,"larger"},{0x106b0b0,0xd0,v_mins,v_mins_e,"smaller"},{0x106b180,0x220,v_mul,v_mul_e,"multiply"},{0x106b5d0,0x80,v_shuf,v_shuf_e,"shuffle"},{0x106b650,0x90,v_sqrts,v_sqrts_e,"root"},{0x106b6e0,0x240,v_sub,v_sub_e,"subtract"}};
#define NVF 9
static void vecpatch(uint8_t*b){
  U*c=(U*)(b+0x23c75c); if(c[0]!=0xa9ba53f3||R32(b+0x23c970)!=0x80000000){note("vector maths patch does not match this build: %08x",c[0]);return;}
  for(int i=0;i<NVF;i++){U*f=(U*)(b+vf[i].at);if(f[0]!=0xd503237f||f[1]!=0xa9bf7bfd||(f[3]>>26)!=0x25||(Q)(vf[i].e-vf[i].a)>vf[i].room){note("vector maths patch does not match this build (%s)",vf[i].n);return;}}
  for(int i=0;i<NVF;i++)memcpy(b+vf[i].at,vf[i].a,vf[i].e-vf[i].a);
  c[0]=0x58000050;c[1]=0xd61f0200;R64(c+2)=(Q)boxoutside; } // ldr x16,[pc+8]; br x16
#pragma clang fp contract(on)
