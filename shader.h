// Shader pipeline: the engine's HLSL -> SPIR-V (native Microsoft compiler) -> Metal source (SPIRV-Cross)
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { char semantic[32]; uint32_t location; } ShIn;
typedef struct { char stage; char name[200]; uint32_t*spv; size_t words; char*msl; ShIn in[16]; int nin; char err[400];
  uint32_t cbsize[14]; struct{uint32_t reg;int kind;uint32_t space,count,idx;}tex[32]; int ntex; // idx = place in Metal; count > 1 for texture lists
  // kind: 1 2D, 2 2D array, 3 3D, 4 cube, 5 depth 2D, 0 other
  struct{uint32_t reg,idx;int rw;uint32_t space;}buf[16]; int nbuf; struct{uint32_t reg;int kind;}uav[16]; int nuav,npush; uint32_t wg[3]; uint32_t smpmask; void*fn; char texname[32][64]; } ShOut; // stage: v, p, c
extern __thread ShOut*sh_done[4]; extern __thread int sh_ndone;   // compiled on this thread since last reset
uint32_t DxcCreateInstance_(const void*clsid,const void*iid,void**out);
// Metal buffer indices: b0..b13 -> 0..13, read/write and structured buffers -> 14..27, vertex data -> 30, push constants -> 29
#define VTXBUF 30
#ifdef __cplusplus
}
#endif
