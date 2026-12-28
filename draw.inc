// Drawing: engine state -> Metal render passes. Included by mac.m.
// Covers: draws, indexed and instanced draws, depth, stencil, scissor, several color targets, compute, whole-resource copies, constant and data buffers, 2D/array/3D textures, samplers, blend and cull state.
// Not yet: several vertex streams, push constants, drawing into mips or cube faces.
#include <pthread.h>
#define NULLTEX 0x1c8ed48
#define NULLRT  0x1c8e5d8
#define NULLCBUF 0x1c8ef68
#define NULLSTB 0x1c8f088
#define NULLVB 0x1c8f1d0
#define NULLPB 0x1c8f260
#define VT(o,v) (*(P*)(o)==(P)(img+(v)))
static PM arrmap,stbmap={.own=3},texmap={.own=3},cbmap,smpmap={.own=3};
static void noted(PM*m,const void*o){if(m==&smpmap)__atomic_add_fetch(&mapgen,1,__ATOMIC_RELEASE);else notice(o);}
static NSMutableDictionary*psos; static id<MTLCommandBuffer> fb; static id<MTLTexture> wintex; static id<MTLSamplerState> defsmp;
static int ndraws; // since the start
// something was left out: each different reason is written to the log once
static void skip(const char*f,...){static char seen[64][120];static int n;static os_unfair_lock l=OS_UNFAIR_LOCK_INIT;char b[120];va_list a;va_start(a,f);vsnprintf(b,120,f,a);va_end(a);os_unfair_lock_lock(&l);int i=0;while(i<n&&strcmp(seen[i],b))i++;int fresh=i==n&&n<64;if(fresh)strcpy(seen[n++],b);os_unfair_lock_unlock(&l);if(fresh)note("left out: %s",b);}
static id<MTLRenderCommandEncoder> renc; typedef struct{const void*dep,*col[8];U lay[8],nc,pad;}RKey; static RKey renckey; // the open drawing pass; anything else that uses the frame closes it first
static const void*keeplast;static const void*hzcand;static void hzreduce(void);static void qdrain(void);static void endpass(void){if(renc){qdrain();[renc endEncoding];renc=nil;if(hzcand)hzreduce();}}
// A frame goes to the GPU in several pieces, between passes: it starts on the first ones while this thread still works on the rest, and shadow geometry of one frame overlaps the last effects of the one before.
static int pieceat,ndisp;
static void piece(void){id<MTLCommandBuffer> b=fb;fb=nil;pieceat=ndraws+ndisp*50;if(b)[b commit];}
static id<MTLCommandBuffer> frame0(void){endpass();if(fb&&ndraws+ndisp*50-pieceat>=700)piece();if(!fb)fb=[queue commandBuffer];return fb;}
// Clears wait for the next pass that draws into the same image, which then starts from the cleared value instead of loading it. Any other use of the frame carries them out first.
typedef struct{id<MTLTexture> x;U slice,st;int dep;MTLClearColor c;double z;}CLR; static CLR clr[24]; static int nclr;
static void clearinto(MTLRenderPassDescriptor*d,int i,const CLR*c){if(!c->dep){MTLRenderPassColorAttachmentDescriptor*a=d.colorAttachments[i];a.texture=c->x;a.slice=c->slice;a.loadAction=MTLLoadActionClear;a.storeAction=MTLStoreActionStore;a.clearColor=c->c;return;}
  d.depthAttachment.texture=c->x;d.depthAttachment.loadAction=MTLLoadActionClear;d.depthAttachment.storeAction=MTLStoreActionStore;d.depthAttachment.clearDepth=c->z;if(c->x.pixelFormat==MTLPixelFormatDepth32Float_Stencil8){d.stencilAttachment.texture=c->x;d.stencilAttachment.loadAction=MTLLoadActionClear;d.stencilAttachment.storeAction=MTLStoreActionStore;d.stencilAttachment.clearStencil=c->st;}}
static void clrout(int i){MTLRenderPassDescriptor*d=[MTLRenderPassDescriptor new];clearinto(d,0,&clr[i]);[[fb renderCommandEncoderWithDescriptor:d] endEncoding];}
static id<MTLCommandBuffer> frame(void){frame0();for(int i=0;i<nclr;i++){clrout(i);clr[i].x=nil;}nclr=0;return fb;}
// For work that touches only these images: other clears go on waiting for the pass that draws there. A shadow image emptied in a pass of its own makes
// the whole next pass, its geometry too, wait for the end of the previous frame; emptied by the drawing pass itself it does not.
static id<MTLCommandBuffer> frameuse(const __unsafe_unretained id<MTLTexture>*x,int n){frame0();for(int i=0;i<nclr;){int u=0;for(int k=0;k<n;k++)u|=x[k]==clr[i].x;if(!u){i++;continue;}clrout(i);for(int k=i+1;k<nclr;k++)clr[k-1]=clr[k];clr[--nclr].x=nil;}return fb;}
static id<MTLCommandBuffer> frame2(id<MTLTexture> a,id<MTLTexture> b){const __unsafe_unretained id<MTLTexture> x[2]={a,b};return frameuse(x,2);}
static U clrgen=1,clrseen;
static void clearlater(CLR c){endpass();for(int i=0;i<nclr;i++)if(clr[i].x==c.x&&clr[i].slice==c.slice){clr[i]=c;return;}if(nclr==24)frame();clr[nclr++]=c;clrgen++;}
static MTLPixelFormat dxfmt(int d){switch(d){case 2:return MTLPixelFormatRGBA32Float;case 10:return MTLPixelFormatRGBA16Float;case 11:return MTLPixelFormatRGBA16Unorm;case 16:return MTLPixelFormatRG32Float;case 24:return MTLPixelFormatRGB10A2Unorm;case 26:return MTLPixelFormatRG11B10Float;
  case 28:return MTLPixelFormatRGBA8Unorm;case 29:return MTLPixelFormatRGBA8Unorm_sRGB;case 34:return MTLPixelFormatRG16Float;case 35:return MTLPixelFormatRG16Unorm;case 41:return MTLPixelFormatR32Float;case 42:return MTLPixelFormatR32Uint;case 49:return MTLPixelFormatRG8Unorm;case 54:return MTLPixelFormatR16Float;case 56:return MTLPixelFormatR16Unorm;case 61:return MTLPixelFormatR8Unorm;case 65:return MTLPixelFormatA8Unorm;case 87:return MTLPixelFormatBGRA8Unorm;case 88:return MTLPixelFormatBGRA8Unorm;case 91:return MTLPixelFormatBGRA8Unorm_sRGB;case 85:return MTLPixelFormatB5G6R5Unorm;case 86:return MTLPixelFormatBGR5A1Unorm;case 67:return MTLPixelFormatRGB9E5Float;
  case 71:return MTLPixelFormatBC1_RGBA;case 72:return MTLPixelFormatBC1_RGBA_sRGB;case 74:return MTLPixelFormatBC2_RGBA;case 75:return MTLPixelFormatBC2_RGBA_sRGB;case 77:return MTLPixelFormatBC3_RGBA;case 78:return MTLPixelFormatBC3_RGBA_sRGB;case 80:return MTLPixelFormatBC4_RUnorm;case 81:return MTLPixelFormatBC4_RSnorm;case 83:return MTLPixelFormatBC5_RGUnorm;case 84:return MTLPixelFormatBC5_RGSnorm;case 95:return MTLPixelFormatBC6H_RGBUfloat;case 96:return MTLPixelFormatBC6H_RGBFloat;case 98:return MTLPixelFormatBC7_RGBAUnorm;case 99:return MTLPixelFormatBC7_RGBAUnorm_sRGB;
  case 55:return MTLPixelFormatDepth16Unorm;case 40:return MTLPixelFormatDepth32Float;case 20:case 45:return MTLPixelFormatDepth32Float_Stencil8;}return MTLPixelFormatInvalid;}
static int texdx(P o){U f=R32(o+0xb8);return f<48?(int)R32(img+0x2f718e0+f*4):-1;}
static void clearpass(id<MTLTexture> x,float r,float g,float b,float a){clearlater((CLR){.x=x,.c=MTLClearColorMake(r,g,b,a)});}
// the Metal texture behind an engine texture; made on first use
static int isdepth(MTLPixelFormat f){return f==MTLPixelFormatDepth16Unorm||f==MTLPixelFormatDepth32Float||f==MTLPixelFormatDepth32Float_Stencil8;}
static void cleardepth(id<MTLTexture> x,float z,U st){clearlater((CLR){.x=x,.dep=1,.z=z,.st=st});}
// "Writable by compute" switches off the chip's lossless compression of an image (measured: a pass over it takes three times as long). So images start without it and get it when a compute step first writes to them (writable, below).
static __thread int plainimg;
static id<MTLTexture> mkmips(MTLPixelFormat f,MTLTextureType ty,int w,int h,int d,int arr,int mips){MTLTextureDescriptor*t=[MTLTextureDescriptor new];t.textureType=ty;t.pixelFormat=f;t.width=w;t.height=h;t.depth=d;t.arrayLength=arr;t.mipmapLevelCount=mips>1?mips:1;t.storageMode=MTLStorageModePrivate;
  t.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead|(isdepth(f)||plainimg?0:MTLTextureUsageShaderWrite)|(!plainimg&&f==MTLPixelFormatR32Uint&&ty==MTLTextureType2D?MTLTextureUsageShaderAtomic:0);id<MTLTexture> x=[dev newTextureWithDescriptor:t];if(!x)return nil;
  if(isdepth(f)){MTLRenderPassDescriptor*r=[MTLRenderPassDescriptor new];CLR c={.x=x,.dep=1};clearinto(r,0,&c);[[frame() renderCommandEncoderWithDescriptor:r] endEncoding];return x;}int n=ty==MTLTextureTypeCube?6:ty==MTLTextureType3D?d:arr;for(int l=0;l<(int)x.mipmapLevelCount;l++)for(int i=0;i<(ty==MTLTextureType3D?MAX(n>>l,1):n);i++){MTLRenderPassDescriptor*r=[MTLRenderPassDescriptor new];r.colorAttachments[0].texture=x;r.colorAttachments[0].level=l;if(ty==MTLTextureType3D)r.colorAttachments[0].depthPlane=i;else r.colorAttachments[0].slice=i;r.colorAttachments[0].loadAction=MTLLoadActionClear;r.colorAttachments[0].storeAction=MTLStoreActionStore;r.colorAttachments[0].clearColor=MTLClearColorMake(0,0,0,0);[[frame() renderCommandEncoderWithDescriptor:r] endEncoding];}return x;}
static int isbc(MTLPixelFormat f); static int rowbytes(MTLPixelFormat f,int w),nrows(MTLPixelFormat f,int h),lvl(int x,int l);
// an empty image (or list of images) in a compressed format; the engine copies its contents in later
static id<MTLTexture> blankbc(MTLPixelFormat f,int w,int h,int arr,int mips){MTLTextureDescriptor*t=[MTLTextureDescriptor new];t.textureType=arr>1?MTLTextureType2DArray:MTLTextureType2D;t.pixelFormat=f;t.width=w;t.height=h;t.arrayLength=arr;t.mipmapLevelCount=mips;t.storageMode=MTLStorageModePrivate;t.usage=MTLTextureUsageShaderRead;
  id<MTLTexture> x=[dev newTextureWithDescriptor:t];if(!x)return nil;NSUInteger z=(NSUInteger)rowbytes(f,w)*nrows(f,h);id<MTLBuffer> b=[dev newBufferWithLength:z options:MTLResourceStorageModePrivate];id<MTLBlitCommandEncoder> e=[frame() blitCommandEncoder];[e fillBuffer:b range:NSMakeRange(0,z) value:0];
  for(int l=0;l<mips;l++)for(int i=0;i<arr;i++){int lw=lvl(w,l),lh=lvl(h,l);[e copyFromBuffer:b sourceOffset:0 sourceBytesPerRow:rowbytes(f,lw) sourceBytesPerImage:(NSUInteger)rowbytes(f,lw)*nrows(f,lh) sourceSize:MTLSizeMake(lw,lh,1) toTexture:x destinationSlice:i destinationLevel:l destinationOrigin:MTLOriginMake(0,0,0)];}[e endEncoding];return x;}
static id<MTLTexture> mktex(MTLPixelFormat f,MTLTextureType ty,int w,int h,int d,int arr){return mkmips(f,ty,w,h,d,arr,1);}
// Binding lists keep plain pointers, which can outlive the image or buffer. Direct3D keeps its own copy alive; here a deleted object simply reads as "nothing".
static PM dead; static void deadset(P o,int on){MLOCK();if(on)pm_put(&dead,o,(P)1);else pm_del(&dead,o);if(!VT(o,NULLVB)&&!VT(o,NULLPB))notice(o);MUNLOCK();}
static int isdead(P o){MLOCK();int r=pm_get(&dead,o)!=0;MUNLOCK();return r;}
static struct{P prof;U f,w,h;}wrk[256]; static int nwrk; // kinds of images that compute writes to: the next one of the kind starts writable
static int wrkind(P o,U f,int add){P pr=*(P*)(o+0xb0);U w=R32(o+0x80),h=R32(o+0x84);int r=0;MLOCK();for(int i=0;i<nwrk&&!r;i++)r=wrk[i].prof==pr&&wrk[i].f==f&&wrk[i].w==w&&wrk[i].h==h;if(!r&&add&&nwrk<256)wrk[nwrk++]=(__typeof__(wrk[0])){pr,f,w,h};MUNLOCK();return r;}
static id<MTLTexture> gettex(P o){if(!o)return nil;if(VT(o,0x1c8f120)||VT(o,0x20cc390)){MLOCK();id<MTLTexture> x=(__bridge id<MTLTexture>)(void*)pm_get(&texmap,o);MUNLOCK();return x;}if(!VT(o,NULLTEX)||isdead(o))return nil;int w=R32(o+0x80),h=R32(o+0x84),d=R32(o+0x88);MTLPixelFormat f=dxfmt(texdx(o));if(w<1||h<1||f==MTLPixelFormatInvalid)return nil;if(d<1)d=1;
  MLOCK();id<MTLTexture> x=(__bridge id<MTLTexture>)(void*)pm_get(&texmap,o);int arr=(int)(Q)(void*)pm_get(&arrmap,o);MUNLOCK();if(arr<1)arr=1;if(x&&x.width==w&&x.height==h&&x.depth==d&&x.arrayLength==arr&&x.pixelFormat==f)return x;
  {int m=R32(o+0x90),mx=1;while(MAX(w,MAX(h,d))>>mx)mx++;x=isbc(f)?(d>1?nil:blankbc(f,w,h,arr,MAX(MIN(m,mx),1))):(plainimg=!wrkind(o,(U)f,0),mkmips)(f,d>1?MTLTextureType3D:arr>1?MTLTextureType2DArray:MTLTextureType2D,w,h,d,arr,m<mx?m:mx);plainimg=0;}if(!x)return nil;MLOCK();pm_put(&texmap,o,(__bridge P)x);MUNLOCK();return x;}
// Direct3D reads an empty texture slot as zero; these do the same. kind as in shader.h
static id<MTLTexture> zerotex(int kind){static id<MTLTexture> z[6];if(!z[kind])z[kind]=kind==5?mktex(MTLPixelFormatDepth32Float,MTLTextureType2D,1,1,1,1):mktex(MTLPixelFormatRGBA8Unorm,kind==2?MTLTextureType2DArray:kind==3?MTLTextureType3D:kind==4?MTLTextureTypeCube:MTLTextureType2D,1,1,1,1);return z[kind];}
static int kindok(id<MTLTexture> x,int k){if(!x)return 0;MTLTextureType t=x.textureType;return k==1?t==MTLTextureType2D:k==2?t==MTLTextureType2DArray:k==3?t==MTLTextureType3D:k==4?t==MTLTextureTypeCube:k==5?t==MTLTextureType2D&&isdepth(x.pixelFormat):0;}
static U kinds(id<MTLTexture> x){if(!x)return 0;switch(x.textureType){case MTLTextureType2D:return 1<<1|(isdepth(x.pixelFormat)?1<<5:0);case MTLTextureType2DArray:return 1<<2;case MTLTextureType3D:return 1<<3;case MTLTextureTypeCube:return 1<<4;default:return 0;}} // the same for all kinds at once
#include "tex.inc"
// ---- data buffers
// Vertex and index buffers become GPU-owned the first time a copy or a compute shader touches them (a car's bent body); they start from the CPU's data, if there is any, and stay until the engine locks them again.
static PM gpumesh={.own=4}; static id<MTLBuffer> gpubuf(P o){MLOCK();id<MTLBuffer> x=(__bridge id<MTLBuffer>)(void*)pm_get(&gpumesh,o);MUNLOCK();return x;}
static id<MTLBuffer> meshgpu(P o){int v=VT(o,NULLVB);Q z=v?(Q)R32(o+0x30)*R32(o+0x70):(Q)R32(o+0x34)*(R32(o+0x30)?4:2);if(!z)return nil;id<MTLBuffer> x=gpubuf(o);if(x&&x.length>=z)return x;P data=*(P*)(o+(v?0x88:0x50));Q cap=(z+255)&~255ull;x=[dev newBufferWithLength:cap options:MTLResourceStorageModeShared];memset(x.contents,0,cap);if(data)memcpy(x.contents,data,z);
  MLOCK();pm_put(&gpumesh,o,(__bridge P)x);MUNLOCK();return x;}
static id<MTLBuffer> getbuf(P o){if(o&&(VT(o,NULLVB)||VT(o,NULLPB)))return isdead(o)?nil:meshgpu(o);if(!o||!VT(o,NULLSTB)||isdead(o))return nil;U z=(R32(o+0x30)+255)&~255;MLOCK();id<MTLBuffer> x=(__bridge id<MTLBuffer>)(void*)pm_get(&stbmap,o);if(!x||x.length<z){x=[dev newBufferWithLength:z?z:256 options:MTLResourceStorageModeShared];memset(x.contents,0,x.length);pm_put(&stbmap,o,(__bridge P)x);}MUNLOCK();return x;}
static P (*o_newstb)(P,P*,U,U,U,P,U*);static P newstb(P t,P*o,U z,U stride,U w,P data,U*fl){P r=o_newstb(t,o,z,stride,w,data,fl);if(*o)deadset(*o,0);if(data&&*o)@autoreleasepool{memcpy(getbuf(*o).contents,data,z);}return r;}
static P stb_read(P o){id<MTLBuffer> b=getbuf(o);return b?(P)b.contents:0;}
static void stb_readend(P o){}
// GPU-finished markers: a fence remembers the command buffer it was issued in
#define NULLFENCE 0x1c8f3d8
static NSMapTable*fencemap;
static void fc_issue(P o){@autoreleasepool{id<MTLCommandBuffer> c=frameuse(0,0);MLOCK();if(!fencemap)fencemap=[NSMapTable mapTableWithKeyOptions:NSPointerFunctionsOpaqueMemory|NSPointerFunctionsOpaquePersonality valueOptions:NSPointerFunctionsStrongMemory];[fencemap setObject:c forKey:(__bridge id)(P)o];MUNLOCK();}}
static id<MTLCommandBuffer> fc_get(P o){MLOCK();id<MTLCommandBuffer> c=fencemap?[fencemap objectForKey:(__bridge id)(P)o]:nil;MUNLOCK();return c;}
static U fc_status(P o){@autoreleasepool{id<MTLCommandBuffer> c=fc_get(o);static U asked;if(!c||c!=fb)asked=0;else if(++asked>50){asked=0;frame();fb=nil;[c commit];} // the game waits in a loop (its screenshots do): hand the work over, or it never ends
  return !c?0:c.status>=MTLCommandBufferStatusCompleted?2:1;}} // 0 not issued, 1 waiting, 2 done
static void fc_block(P o){@autoreleasepool{id<MTLCommandBuffer> c=fc_get(o);if(!c)return;if(c==fb){frame();fb=nil;[c commit];}if(c.status>=MTLCommandBufferStatusCommitted)[c waitUntilCompleted];}}
static P(*o_fcdel)(P,U);static P fc_del(P o,U f){MLOCK();[fencemap removeObjectForKey:(__bridge id)(P)o];MUNLOCK();return o_fcdel(o,f);}
static void stb_upload(P o,P cmd,P data,U off,U z){if(!data)return;@autoreleasepool{id<MTLBuffer> b=getbuf(o);U n=R32(o+0x30);if(z&&z<n)n=z;if((Q)off+n>b.length)return;if(!off&&n==R32(o+0x30)&&!(n&3)){ // all of it is new: a fresh buffer in the shared memory takes its place. Copying over the old one would wait for the previous frame, which still reads it, and hold up what comes after
    id<MTLBuffer> x=[dev newBufferWithLength:b.length options:MTLResourceStorageModeShared];if(x){memcpy(x.contents,data,n);if(b.length>n)memset((char*)x.contents+n,0,b.length-n);MLOCK();pm_put(&stbmap,o,(__bridge P)x);MUNLOCK();return;}}id<MTLBuffer> s=[dev newBufferWithBytes:data length:n options:0];id<MTLBlitCommandEncoder> e=[frameuse(0,0) blitCommandEncoder];[e copyFromBuffer:s sourceOffset:0 toBuffer:b destinationOffset:off size:n&~3u];[e endEncoding];}} // in order with the frame's other work
static P (*o_stbdel)(P,U);static P stbdel(P o,U f){deadset(o,1);MLOCK();pm_del(&stbmap,o);MUNLOCK();return o_stbdel(o,f);}
static id<MTLTexture> win(void){int w=mainwin?mainwin->w:1,h=mainwin?mainwin->h:1;if(wintex&&wintex.width==w&&wintex.height==h)return wintex;endpass();MTLTextureDescriptor*t=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w height:h mipmapped:NO];t.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;t.storageMode=MTLStorageModePrivate;wintex=[dev newTextureWithDescriptor:t];clearpass(wintex,0,0,0,1);return wintex;}
// the overlay's picture for the layer above the pages; emptied at its first draw of a frame
static id<MTLTexture> ovtex;static int ovused;
static id<MTLTexture> overtex(void){id<MTLTexture> w=win();if(!ovtex||ovtex.width!=w.width||ovtex.height!=w.height){endpass();MTLTextureDescriptor*t=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w.width height:w.height mipmapped:NO];t.usage=MTLTextureUsageRenderTarget|MTLTextureUsageShaderRead;t.storageMode=MTLStorageModePrivate;ovtex=[dev newTextureWithDescriptor:t];}if(!ovused){ovused=1;clearpass(ovtex,0,0,0,0);}return ovtex;}
static P (*o_cbdel)(P,U),(*o_smpdel)(P,U);
typedef struct CBD{struct CBD*next;uint8_t*p;U n,cap,z,stamp;const void*buf;NSUInteger off;const char*mem;}CBD; // stamp: the frame in which buf+off holds these bytes, 0 = changed since
static CBD*cbq,**cbqt=&cbq; static U cbqn; // deleted blocks rest here a long time before reuse, because binding lists may still point at them
static CBD*cbnew(U n){CBD*c=0;if(cbqn>4096){c=cbq;cbq=c->next;cbqn--;c->next=0;}else c=calloc(1,sizeof*c);if(c->cap<n){free(c->p);c->p=malloc(n);c->cap=n;}memset(c->p,0,n);c->n=n;c->stamp=0;return c;}
static P cbdel(P o,U f){MLOCK();CBD*c=(CBD*)pm_del(&cbmap,o);if(c){c->next=0;*cbqt=c;cbqt=&c->next;cbqn++;}MUNLOCK();return o_cbdel(o,f);}
// ---- constant buffers
static CBD*cbdata(P o){MLOCK();CBD*d=(CBD*)pm_get(&cbmap,o);if(!d){d=cbnew(R32(o+0x30));pm_put(&cbmap,o,d);}MUNLOCK();return d;}
static void cb_upload(P o,P cmd,P data){if(data){CBD*c=cbdata(o);U n=R32(o+0x30);if(n>c->n)n=c->n;if(memcmp(c->p,data,n)){memcpy(c->p,data,n);c->stamp=0;}}}
static P (*o_newcb)(P,P*,U,U,P); static P newcb(P t,P*out,U size,U a,P data){P r=o_newcb(t,out,size,a,data);if(data&&*out)cb_upload(*out,0,data);return r;}
// ---- samplers: an engine-shaped object, with the Metal sampler kept beside it
static MTLSamplerAddressMode addr(U v){switch(v<8?R32(img+0x2d2e1b8+v*4):3){case 1:return MTLSamplerAddressModeRepeat;case 2:return MTLSamplerAddressModeMirrorRepeat;case 4:return MTLSamplerAddressModeClampToBorderColor;case 5:return MTLSamplerAddressModeMirrorClampToEdge;}return MTLSamplerAddressModeClampToEdge;}
static id<MTLSamplerState> mksampler1(U*d){static NSMutableDictionary*c;NSData*k=[NSData dataWithBytes:d length:28];@synchronized(psos){if(!c)c=[NSMutableDictionary new];id<MTLSamplerState> x=c[k];if(x)return x;
  MTLSamplerDescriptor*s=[MTLSamplerDescriptor new];s.sAddressMode=addr(d[0]);s.tAddressMode=addr(d[1]);s.rAddressMode=addr(d[2]);s.magFilter=d[3]==1?MTLSamplerMinMagFilterNearest:MTLSamplerMinMagFilterLinear;s.minFilter=d[4]==1?MTLSamplerMinMagFilterNearest:MTLSamplerMinMagFilterLinear;s.mipFilter=d[5]==1?MTLSamplerMipFilterNearest:MTLSamplerMipFilterLinear;
  if(d[3]>2||d[4]>2)s.maxAnisotropy=d[6]<1?1:d[6]>16?16:d[6];x=[dev newSamplerStateWithDescriptor:s];c[k]=x;return x;}}
static const void*mksampler(U*d){static struct{U d[7];const void*x;}c[256];static os_unfair_lock l=OS_UNFAIR_LOCK_INIT;os_unfair_lock_lock(&l);Q h=0;for(int i=0;i<7;i++)h=(h^d[i])*0x9e3779b97f4a7c15ull;h>>=56;const void*x=c[h].x&&!memcmp(c[h].d,d,28)?c[h].x:0;if(!x){x=(__bridge const void*)mksampler1(d);memcpy(c[h].d,d,28);c[h].x=x;}os_unfair_lock_unlock(&l);return x;} // mksampler1 keeps every sampler for good
// "Is it hidden?" queries: always answered "visible" (4), as the engine itself does when such queries are switched off
#define OCCQ 0x20ced28
static P newocc(P dev){P o=((P(*)(Q))(img+0xe40100))(0x50);if(o){memset(o,0,0x50);((P(*)(P,P))(img+0xc86440))(o,dev);}return o;} static void occ_none(void){} static U occ_state(P t,U wait,Q*n){if(n)*n=1;return 4;}
static P newsampler(P t,U*d){@autoreleasepool{P o=((P(*)(Q))(img+0xe40100))(0x38);if(!o)return 0;memset(o,0,0x38);((void(*)(P))(img+0xe2c988))(o);*(P*)o=img+0x20cdf48;*(P*)(o+0x30)=0;
  const void*x=mksampler(d);MLOCK();pm_put(&smpmap,o,x);MUNLOCK();return o;}}
static P smpdel(P o,U f){MLOCK();pm_del(&smpmap,o);MUNLOCK();return o_smpdel(o,f);}
// ---- engine object -> Metal object, remembered per object until a table changes. Plain references: removed objects are kept for the rest of the frame
typedef __unsafe_unretained id<MTLTexture> UT; typedef __unsafe_unretained id<MTLBuffer> UB; typedef __unsafe_unretained id<MTLSamplerState> USM;
typedef struct{P o;Q a;U b,gen,k;const void*t,*bf;}RC; // k: kinds this image can serve as, one bit each (see kindok)
static inline Q thisthread(void){Q r;__asm__("mrs %0, tpidrro_el0":"=r"(r));return r;} // cheaper than pthread_self
static RC*rcs; static Q rcmine; // the table belongs to the drawing thread
static int npresent; static U rstamp=1; // rises whenever something looked up before may have changed: a new frame, an object made or removed
static U chgseen; static void forget(void); static inline void changes(void){if(__atomic_load_n(&chgn,__ATOMIC_ACQUIRE)!=chgseen)forget();}
static inline U stampnow(void){static U g,f;changes();U n=__atomic_load_n(&mapgen,__ATOMIC_ACQUIRE);if(n!=g||f!=(U)npresent){g=n;f=(U)npresent;rstamp++;}return rstamp;} // drawing thread only
// size and format of an image, asked for several times per draw
typedef struct{const void*x;U st,w,h,f;}TI; static TI*tinfo(UT x){static TI t[64];TI*e=&t[((Q)(__bridge const void*)x*0x9e3779b97f4a7c15ull)>>58];U s=stampnow();if(e->x!=(__bridge const void*)x||e->st!=s)*e=(TI){(__bridge const void*)x,s,(U)x.width,(U)x.height,(U)x.pixelFormat};return e;}
static RC*resolve2(P o){static RC none,tmp,*rc;static pthread_t who;if(!o)return &none;if(!rc){rcs=rc=calloc(8192,sizeof*rc);who=pthread_self();rcmine=thisthread();}int own=pthread_equal(who,pthread_self());if(!own){static __thread RC t;t=(RC){0};id<MTLTexture> x=gettex(o);t.t=(__bridge const void*)x;for(int k=1;k<6;k++)t.k|=kindok(x,k)<<k;if(!x)t.bf=(__bridge const void*)getbuf(o);return &t;}
  changes();RC*e=rc+(((Q)o>>4)*0x9e3779b97f4a7c15ull>>51),*e1=rc+((e-rc)^1);if(e->o!=o&&(e1->o==o||!e1->o||e1->gen!=mapgen))e=e1;U gen=__atomic_load_n(&mapgen,__ATOMIC_ACQUIRE);int tx=VT(o,NULLTEX);Q a=tx?*(Q*)(o+0x80):0;U b=tx?R32(o+0xb8):R32(o+0x30);if(e->o==o&&e->gen==gen&&e->a==a&&e->b==b)return e;
  @autoreleasepool{id<MTLTexture> x=gettex(o);id<MTLBuffer> y=x?nil:getbuf(o);RC r={o,a,b,__atomic_load_n(&mapgen,__ATOMIC_ACQUIRE),0,(__bridge const void*)x,(__bridge const void*)y};r.k=kinds(x);if((!x&&!y&&!(tx||VT(o,NULLSTB)))||VT(o,NULLVB)||VT(o,NULLPB)){tmp=r;return &tmp;}changes();*e=r;}return e;}
static inline RC*resolve(P o){if(o&&rcmine==thisthread()){changes();RC*e=rcs+(((Q)o>>4)*0x9e3779b97f4a7c15ull>>51);if(e->o!=o)e=rcs+((e-rcs)^1);if(e->o==o&&e->gen==__atomic_load_n(&mapgen,__ATOMIC_ACQUIRE)){int tx=VT(o,NULLTEX);if(e->a==(tx?*(Q*)(o+0x80):0)&&e->b==(tx?R32(o+0xb8):R32(o+0x30)))return e;}}return resolve2(o);}
// ---- what is bound on each engine command buffer
#define IROWS 29127 // most instance rows in one list, as in the engine
#define NSP 5 // register spaces 0-4
@interface Bind:NSObject{@public CBD*cbo[16],own[16];uint8_t push[256];int pushed;UT tex[NSP][128];uint8_t tk[NSP][128];P texo[NSP][128];U ts[NSP][128];struct{P o;U slot,pad;}last[NSP][128];U lastn[NSP],lastts[NSP];struct{P o;U slot,pad;}smplast[16];U smpn,smpts;UB sb[NSP][128],ub[16];int used[NSP];int sci[4];UT ut[16];USM smp[16];}@end @implementation Bind @end
static P bindkey[16]; static Bind*binds[16][2]; // [0] graphics, [1] compute
typedef __unsafe_unretained Bind*BD; // these live as long as the program
static Bind*bindof2(P t,int cs){MLOCK();int i=0;while(i<15&&bindkey[i]&&bindkey[i]!=t)i++;if(!bindkey[i]){bindkey[i]=t;binds[i][0]=[Bind new];binds[i][1]=[Bind new];}Bind*b=binds[i][cs];MUNLOCK();return b;}
static const void*bindp(P t,int cs){static P l;static const void*k[2];if(rcmine!=thisthread())return (__bridge const void*)bindof2(t,cs);if(l!=t){for(int i=0;i<2;i++)k[i]=(__bridge const void*)bindof2(t,i);l=t;}return k[cs];}
#define bindof(t,cs) ((__bridge BD)bindp(t,cs))
// what was looked up for a changed object is out of date; the rest stays (drawing thread only)
static void forgetone(P o){RC*e=rcs+(((Q)o>>4)*0x9e3779b97f4a7c15ull>>51),*e1=rcs+((e-rcs)^1);if(e->o==o)e->o=0;if(e1->o==o)e1->o=0;
  for(int i=0;i<16&&bindkey[i];i++)for(int j=0;j<2;j++){BD b=(__bridge BD)(__bridge const void*)binds[i][j];for(int s=0;s<NSP;s++)if(b->used[s]){U hit=0;for(int k=0;k<128;k++)hit|=b->texo[s][k]==o;if(hit){for(int k=0;k<128;k++)if(b->texo[s][k]==o)b->ts[s][k]=0;b->lastts[s]=0;}}}}
static void forget(void){if(!rcs||rcmine!=thisthread())return;MLOCK();U n=chgn-chgseen;if(n>NCHG)__atomic_add_fetch(&mapgen,1,__ATOMIC_RELEASE);else for(U i=0;i<n;i++)forgetone(chg[(chgseen+i)%NCHG]);chgseen=chgn;MUNLOCK();}
static void binds_clean(void){keeplast=0;rstamp++;static P*mine[2];static U cap[2];U n[2];MLOCK();for(int g=0;g<2;g++){__typeof__(grave[0]) t=grave[g];grave[g].a=mine[g];grave[g].cap=cap[g];grave[g].n=0;mine[g]=t.a;cap[g]=t.cap;n[g]=t.n;}MUNLOCK();
  if(n[1]){static PM s;for(U i=0;i<n[1];i++)pm_put(&s,mine[1][i],(P)1);for(int i=0;i<16&&bindkey[i];i++)for(int j=0;j<2;j++){Bind*b=binds[i][j];
#define DROP(f) {const void*q=(__bridge const void*)f;if(q&&pm_get(&s,q))f=nil;}
      for(int a=0;a<NSP;a++)for(int k=0;k<128;k++){DROP(b->tex[a][k])DROP(b->sb[a][k])}for(int k=0;k<16;k++){DROP(b->ut[k])DROP(b->ub[k])DROP(b->smp[k])}}
    memset(s.k,0,s.cap*8);s.n=0;}
  for(int g=0;g<2;g++)for(U i=0;i<n[g];i++)CFRelease(mine[g][i]);}
typedef struct{P o;U slot,pad;}BE;
// a compute step wants to write to this image: swap it for a writable one with the same contents
static id<MTLTexture> writable(P o,id<MTLTexture> x){if(!x||x.usage&MTLTextureUsageShaderWrite||isdepth(x.pixelFormat)||isbc(x.pixelFormat)||!VT(o,NULLTEX))return x;@autoreleasepool{wrkind(o,(U)x.pixelFormat,1);
  id<MTLTexture> y=mkmips(x.pixelFormat,x.textureType,(int)x.width,(int)x.height,(int)x.depth,(int)x.arrayLength,(int)x.mipmapLevelCount);if(!y)return x;id<MTLBlitCommandEncoder> e=[frame2(x,y) blitCommandEncoder];[e copyFromTexture:x toTexture:y];[e endEncoding];
  const void*q=(__bridge const void*)x;for(int i=0;i<16&&bindkey[i];i++)for(int j=0;j<2;j++){BD b=(__bridge BD)(__bridge const void*)binds[i][j];for(int s=0;s<NSP;s++)if(b->used[s])for(int k=0;k<128;k++)if((__bridge const void*)b->tex[s][k]==q)b->tex[s][k]=y;for(int k=0;k<16;k++)if((__bridge const void*)b->ut[k]==q)b->ut[k]=y;}
  MLOCK();pm_put(&texmap,o,(__bridge P)y);MUNLOCK();if(rcs&&rcmine==thisthread())forgetone(o);return y;}}
static void setb(BD b,int sp,BE*c,Q nc,BE*x,Q nx,BE*s,Q ns,BE*u,Q nu){
  for(Q i=0;i<nc;i++)if(c[i].slot<16){U k=c[i].slot;b->cbo[k]=c[i].o&&VT(c[i].o,NULLCBUF)?cbdata(c[i].o):0;}
  U ts=rcmine==thisthread()?stampnow():0;
  if(ts&&nx&&b->lastts[sp]==ts&&b->lastn[sp]==nx&&!memcmp(b->last[sp],x,nx*sizeof*x));else{if(nx){b->lastts[sp]=nx<=128?ts:0;b->lastn[sp]=(U)nx;if(nx<=128)memcpy(b->last[sp],x,nx*sizeof*x);} // the same list as last time: nothing to look up
  for(Q i=0;i<nx;i++)if(x[i].slot<128){U k=x[i].slot;b->used[sp]=1;if(ts&&b->ts[sp][k]==ts&&b->texo[sp][k]==x[i].o)continue;b->ts[sp][k]=ts;b->texo[sp][k]=x[i].o;RC*r=resolve(x[i].o);b->tex[sp][k]=(__bridge UT)r->t;b->tk[sp][k]=r->k;b->sb[sp][k]=(__bridge UB)r->bf;}}
  for(Q i=0;i<nu;i++)if(u[i].slot<16){U k=u[i].slot;RC*r=resolve(u[i].o);b->ub[k]=(__bridge UB)(r->t?0:r->bf);UT ux=(__bridge UT)r->t;b->ut[k]=ux?writable(u[i].o,ux):nil;}
  if(ts&&ns&&ns<=16&&b->smpts==ts&&b->smpn==ns&&!memcmp(b->smplast,s,ns*sizeof*s))return;if(ns){b->smpts=ns<=16?ts:0;b->smpn=(U)ns;if(ns<=16)memcpy(b->smplast,s,ns*sizeof*s);}
  for(Q i=0;i<ns;i++)if(s[i].slot<16){MLOCK();const void*q=pm_get(&smpmap,s[i].o);MUNLOCK();b->smp[s[i].slot]=(__bridge USM)q;}}
// stage 2 = graphics, anything else = compute (the D3D11 version sends 2 to VSSet/PSSet and the rest to CSSet)
static void cb_bind(P t,int stage,int x,P*d){@autoreleasepool{setb(bindof(t,stage!=2),x<0||x>=NSP?0:x,(BE*)d[0],(Q)d[1],(BE*)d[2],(Q)d[3],(BE*)d[4],(Q)d[5],(BE*)d[6],(Q)d[7]);}}
static void cb_bindset(P t,int stage,int x,P s){if(!s)return;if(!VT(s,0x20cf5d8)){static int n;if(n++<3)note("binding list of another kind: image+0x%llx",*(Q*)s-(Q)img);return;}
  @autoreleasepool{BE*a=*(BE**)(s+0xb8),*e=*(BE**)(s+0xc0),*u=*(BE**)(s+0xd0),*ue=*(BE**)(s+0xd8);setb(bindof(t,stage!=2),x<0||x>=NSP?0:x,(BE*)(s+0x30),R32(s+0xb0),a,e-a,(BE*)(s+0x70),R32(s+0xb4),u,ue-u);}}
static int spc(BD b,U sp){return sp<NSP&&b->used[sp]?sp:0;}
static SHADER*shof(P sh){static P last;static SHADER*ls;static U lg;U g=__atomic_load_n(&shgen,__ATOMIC_ACQUIRE);if(sh==last&&g==lg)return ls;[shlock lock];SHADER*s=sh?(SHADER*)pm_get(&shaders,sh):0;[shlock unlock];last=sh;ls=s;lg=g;return s;} // drawing thread only
static void cb_const(P t,U idx,P data,U size){if(data&&size&&size<=256){static int ver;ver++;for(int i=0;i<2;i++){BD b=bindof(t,i);memcpy(b->push,data,size);memset(b->push+size,0,256-size);b->pushed=ver;}} // the shaders declare these as push constants
  SHADER*s=shof(cur_sh);if(!s||idx>13||!data)return;U z=0;if(s->v)z=s->v->cbsize[idx];if(s->p&&s->p->cbsize[idx]>z)z=s->p->cbsize[idx];if(s->c&&s->c->cbsize[idx]>z)z=s->c->cbsize[idx];if(!z)return;for(int i=0;i<2;i++){BD b=bindof(t,i);CBD*c=&b->own[idx];if(c->cap<z){free(c->p);c->p=malloc(z);c->cap=z;}memcpy(c->p,data,z);c->n=z;c->stamp=0;b->cbo[idx]=c;}}
// ---- clears and draws
static id<MTLTexture> target(P t,int*isw){P rt=((P(*)(P))(*(P**)t)[20])(t);*isw=0;if(!rt)return nil;if(VT(rt,NULLWT)){*isw=1;return layer?win():nil;}return VT(rt,NULLRT)?gettex(*(P*)(rt+0x38)):nil;}
static id<MTLFunction> fn(ShOut*s){if(!s->fn){NSError*e=nil;NSString*src=@(s->msl);MTLCompileOptions*co=[MTLCompileOptions new];
  // Meshes are drawn twice (depth first, then colour only where the depth is EQUAL): both vertex shaders must round alike
  if([src containsString:@"\nvertex "]){src=[[src stringByReplacingOccurrencesOfString:@"[[position]]" withString:@"[[position, invariant]]"] stringByReplacingOccurrencesOfString:@"using namespace metal;" withString:@"using namespace metal;\n#pragma METAL fp contract(off)"];co.preserveInvariance=YES;co.mathMode=MTLMathModeSafe;}
  id<MTLLibrary> l=[dev newLibraryWithSource:src options:co error:&e];id<MTLFunction> f=[l newFunctionWithName:@"main0"];if(!f){note("Metal refused %s: %.300s",s->name,e.localizedDescription.UTF8String);s->fn=(void*)1;}else s->fn=(void*)CFBridgingRetain(f);}return s->fn==(void*)1?nil:(__bridge id<MTLFunction>)s->fn;}
static const char*estr(P s){return ((const char*(*)(P))(img+0x22b078))(s);}
static const struct{int dx;MTLVertexFormat f;int z;}vfm[]={{41,MTLVertexFormatFloat,4},{16,MTLVertexFormatFloat2,8},{6,MTLVertexFormatFloat3,12},{2,MTLVertexFormatFloat4,16},{28,MTLVertexFormatUChar4Normalized,4},{42,MTLVertexFormatUInt,4},{7,MTLVertexFormatUInt3,12}};
typedef struct{const void*v,*p;Q lay;U nc,dep,col[8];struct{U en,m,sc,dc,oc,sa,da,oa;}bl[8];}PKey; // what decides a pipeline
typedef struct{PKey k;Q h;const void*ps;}PEnt; static PEnt*ptab; static U pcap,pcount;
static Q fnv(Q h,const void*p,size_t n){const uint8_t*c=p;while(n>=8){h=(h^*(const Q*)c)*0x9e3779b97f4a7c15ull;h^=h>>32;c+=8;n-=8;}while(n--)h=(h^*c++)*0x100000001b3ull;return h;}
static PEnt*pfind(const PKey*k){size_t kz=offsetof(PKey,bl)+k->nc*sizeof k->bl[0];if(pcount*2>=pcap){U oc=pcap;PEnt*o=ptab;pcap=oc?oc*2:1024;ptab=calloc(pcap,sizeof*ptab);for(U i=0;i<oc;i++)if(o[i].h){U j=o[i].h&(pcap-1);while(ptab[j].h)j=(j+1)&(pcap-1);ptab[j]=o[i];}free(o);}
  Q h=fnv(0xcbf29ce484222325ull,k,kz);if(!h)h=1;U j=h&(pcap-1);while(ptab[j].h&&(ptab[j].h!=h||memcmp(&ptab[j].k,k,kz)))j=(j+1)&(pcap-1);if(!ptab[j].h){ptab[j].h=h;ptab[j].k=*k;pcount++;}return ptab+j;}
static Q layhash1(P vb){Q h=0x1234567;for(P a=*(P*)(vb+0x38+0x18),e=*(P*)(vb+0x38+0x20);a<e;a+=0x18){const char*s=estr(a+8);U x[2]={R32(a+0x10),R8(a+0x14)};h=fnv(fnv(h,x,8),s,strlen(s)+1);}U st=R32(vb+0x70);return fnv(h,&st,4);}
static int nelem1(P vb){int n=0;for(P a=*(P*)(vb+0x38+0x18),e=*(P*)(vb+0x38+0x20);a<e;a+=0x18)n+=R32(a+0x10)!=~0u;return n;}
typedef struct{P a,e;U st;int n;Q h;}LAY; static PM laymap; // cleared with the buffer
static LAY*layof(P vb){MLOCK();LAY*l=(LAY*)pm_get(&laymap,vb);if(!l){l=calloc(1,sizeof*l);pm_put(&laymap,vb,l);}MUNLOCK();P a=*(P*)(vb+0x50),e=*(P*)(vb+0x58);U st=R32(vb+0x70);if(l->a!=a||l->e!=e||l->st!=st||!l->h){l->a=a;l->e=e;l->st=st;l->n=nelem1(vb);l->h=layhash1(vb);}return l;}
static int nelem(P vb){return layof(vb)->n;} static Q layhash(P vb){return layof(vb)->h;}
// vb2: a second list with one entry per copy of the object (distant trees, lines); used only when the first list lacks inputs, since the engine leaves old ones bound
#define INSTBUF 28
static MTLVertexDescriptor*layout(ShOut*v,P vb,P vb2){MTLVertexDescriptor*d=[MTLVertexDescriptor new];if(!v->nin)return d;if(!vb){skip("%s: no vertex buffer",v->name);return nil;}int found=0;P e=0;
  for(int s=0;s<(vb2?2:1);s++){P u=s?vb2:vb,a=*(P*)(u+0x38+0x18);int off=0;e=*(P*)(u+0x38+0x20);for(;a<e;a+=0x18){if(R32(a+0x10)==~0u)continue;U ty=R8(a+0x14);int dx=ty<7?R32(img+0x2d2e1d0+ty*4):0,k=0;while(k<7&&vfm[k].dx!=dx)k++;if(k==7){skip("%s: vertex type %u unknown",v->name,ty);return nil;}
    char n[64],n0[64];const char*sem=estr(a+8);{static const char*own[]={"POSITION","NORMAL","TANGENT","BINORMAL","COLOR","TEXCOORD","BLENDINDICES","BLENDWEIGHT",0};int o=0;while(own[o]&&strcasecmp(own[o],sem))o++;if(!own[o])sem="TEXCOORD";} // the engine treats every name of its own as a texture coordinate
    snprintf(n0,64,"%s",sem);snprintf(n,64,"%s%u",sem,R32(a+0x10));for(int i=0;i<v->nin;i++)if(!strcasecmp(v->in[i].semantic,n)||(!R32(a+0x10)&&!strcasecmp(v->in[i].semantic,n0))){U l=v->in[i].location;d.attributes[l].format=vfm[k].f;d.attributes[l].offset=off;d.attributes[l].bufferIndex=s?INSTBUF:VTXBUF;found++;}
    off+=vfm[k].z;}}
  if(found<v->nin){static int n;if(n++<6){note("vertex inputs of %s not all found (%d of %d); the buffer has:",v->name,found,v->nin);e=*(P*)(vb+0x58);for(P q=*(P*)(vb+0x50);q<e;q+=0x18)note("   %s index %u type %u",estr(q+8),R32(q+0x10),R8(q+0x14));for(int i=0;i<v->nin;i++)note("   shader wants %s",v->in[i].semantic);}skip("%s: vertex inputs not all found",v->name);return nil;}
  d.layouts[VTXBUF].stride=R32(vb+0x70);if(vb2){d.layouts[INSTBUF].stride=R32(vb2+0x70);d.layouts[INSTBUF].stepFunction=MTLVertexStepFunctionPerInstance;}return d;}
static MTLBlendFactor bf(U d){static const MTLBlendFactor m[]={MTLBlendFactorZero,MTLBlendFactorZero,MTLBlendFactorOne,MTLBlendFactorSourceColor,MTLBlendFactorOneMinusSourceColor,MTLBlendFactorSourceAlpha,MTLBlendFactorOneMinusSourceAlpha,MTLBlendFactorDestinationAlpha,MTLBlendFactorOneMinusDestinationAlpha,MTLBlendFactorDestinationColor,MTLBlendFactorOneMinusDestinationColor,MTLBlendFactorSourceAlphaSaturated};return d<12?m[d]:MTLBlendFactorOne;}
static MTLBlendOperation bo(U d){return d>=1&&d<=5?(MTLBlendOperation)(d-1):MTLBlendOperationAdd;}
#define TB(t,v) ((v)<16?R32(img+(t)+(v)*4):0)
// everything a shader reads or writes, in one place: 1 = all there, 0 = skipped with a reason
static int ready(ShOut*h,BD b){if(h->npush&&!b->pushed){skip("%s: small constants never set",h->name);return 0;}
  for(int i=0;i<14;i++)if(h->cbsize[i]&&!b->cbo[i]){skip("%s: constants b%d never set",h->name,i);return 0;}
  for(int i=0;i<h->ntex;i++)if(h->tex[i].reg+h->tex[i].count>128||h->tex[i].idx+h->tex[i].count>64||!h->tex[i].kind){skip("%s: texture kind not written yet",h->name);return 0;}
  for(int i=0;i<h->nbuf;i++){U r=h->buf[i].reg;if(r>127||(h->buf[i].rw&&r>15)||!(h->buf[i].rw?b->ub[r]:b->sb[spc(b,h->buf[i].space)][r])){skip("%s: data buffer %c%u not set",h->name,h->buf[i].rw?'u':'t',r);return 0;}}
  for(int i=0;i<h->nuav;i++){U r=h->uav[i].reg;if(r>15||!kindok(b->ut[r],h->uav[i].kind)||isdepth(b->ut[r].pixelFormat)){skip("%s: output image u%u not available",h->name,r);return 0;}}return 1;}
static id<MTLTexture> texfor(ShOut*h,Bind*b,int i,int j){U r=h->tex[i].reg+j;int sp=spc(b,h->tex[i].space);id<MTLTexture> x=b->tex[sp][r];
  if(kindok(x,h->tex[i].kind))return x;
  if(b->texo[sp][r])skip("(ran) %s: t%u read as zero, %s",h->name,r,!VT(b->texo[sp][r],NULLTEX)?"object kind not written yet":x?({static char q[60];snprintf(q,60,"kind differs (wants %d, is %d)",h->tex[i].kind,(int)x.textureType);q;}):"no contents or unknown format");return zerotex(h->tex[i].kind);}
static int textures(ShOut*h,BD b,UT*tx){int n=0;for(int i=0;i<h->ntex;i++)for(int j=0;j<(int)h->tex[i].count;j++){int sp=spc(b,h->tex[i].space),r=h->tex[i].reg+j;UT y=b->tex[sp][r];tx[h->tex[i].idx+j]=y;if(!(b->tk[sp][r]>>h->tex[i].kind&1&&y)){static const void*zt[6];int k=h->tex[i].kind;if(!b->texo[sp][r]&&!y&&k>=0&&k<6){if(!zt[k])zt[k]=(__bridge const void*)zerotex(k);tx[h->tex[i].idx+j]=(__bridge UT)zt[k];}else tx[h->tex[i].idx+j]=texfor(h,b,i,j);}if((int)h->tex[i].idx+j+1>n)n=h->tex[i].idx+j+1;}return n;} // places are handed out without gaps
// Shader constants are copied into big shared blocks, one after the other. A block is used again only when the GPU has finished the frame after the one that filled it.
#define BLK (4<<20)
static NSMutableArray*blkfree,*blkused,*blkprev; static id<MTLBuffer> blk; static NSUInteger blkpos; static char*blkmem;
static id<MTLBuffer> room(NSUInteger z,NSUInteger*off){z=(z+255)&~255ul;if(z>BLK){*off=0;return [dev newBufferWithLength:z options:0];}
  if(!blk||blkpos+z>BLK){if(!blkfree){blkfree=[NSMutableArray new];blkused=[NSMutableArray new];}id<MTLBuffer> x;@synchronized(blkfree){x=blkfree.lastObject;if(x)[blkfree removeLastObject];}if(!x)x=[dev newBufferWithLength:BLK options:0];[blkused addObject:x];blk=x;blkpos=0;blkmem=x.contents;}
  *off=blkpos;blkpos+=z;return blk;}
static U blkstamp=1; static void blkframe(id<MTLCommandBuffer> c){if(!++blkstamp)blkstamp=1;NSArray*old=blkprev;blkprev=blkused;blkused=[NSMutableArray new];blk=nil;if(old.count){NSMutableArray*f=blkfree;[c addCompletedHandler:^(id<MTLCommandBuffer> x){@synchronized(f){[f addObjectsFromArray:old];}}];}}
static const void*keepf(id<MTLBuffer> x){const void*q=(__bridge const void*)x;if(q!=keeplast){keeplast=q;MLOCK();bury(2,(P)CFRetain(q));MUNLOCK();}return q;} // stays until the next frame start
static const void*cbuf(ShOut*h,BD b,int i,NSUInteger*off){CBD*d=b->cbo[i];if(d->stamp==blkstamp&&d->z>=h->cbsize[i]){*off=d->off;return d->buf;}U n=d->n,z=n>h->cbsize[i]?n:h->cbsize[i];id<MTLBuffer> x=room(z,off);char*p=(char*)x.contents+*off;memcpy(p,d->p,n);if(z>n)memset(p+n,0,z-n);if(z<=BLK){d->buf=(__bridge const void*)x;d->off=*off;d->mem=p;d->z=z;d->stamp=blkstamp;}return keepf(x);}
static const void*smpfor(BD b,P ds,int i){return b->smp[i]?(__bridge const void*)b->smp[i]:ds?mksampler((U*)(ds+0x158+i*0x48)):(__bridge const void*)defsmp;} // like the D3D11 version: samplers may come with the state block
static void cb_dispatch(P t,U x,U y,U z){@autoreleasepool{SHADER*s=shof(cur_sh);if(!s||!s->c||!s->c->msl){skip("dispatch without a compute stage");return;}ShOut*h=s->c;BD b=bindof(t,1);if(!x||!y||!z)return;P sb=*(P*)(t+0xa8);P ds=sb?sb+0x30:0;
  id<MTLFunction> f=fn(h);if(!f){skip("%s: Metal refused it",h->name);return;}id ps=psos[@((Q)h)];if(!ps){NSError*e=nil;ps=[dev newComputePipelineStateWithFunction:f error:&e];if(!ps){note("Metal compute pipeline for %s failed: %.300s",h->name,e.localizedDescription.UTF8String);ps=NSNull.null;}psos[@((Q)h)]=ps;}
  if(ps==NSNull.null){skip("%s: pipeline failed",h->name);return;}if(!ready(h,b))return;
  if(h->nbuf==1&&!h->ntex&&!h->nuav&&h->buf[0].rw&&h->cbsize[0]&&h->cbsize[0]<=256&&strstr(h->name,"/cluster_aabbs")){ // depends on nothing but its constants, and nothing else writes the list
    static id<MTLBuffer> lb;static U ln;static char lc[256];CBD*c=b->cbo[0];UB o=b->ub[h->buf[0].reg];U z=MIN(c->n,h->cbsize[0]);if(lb==o&&ln==z&&!memcmp(lc,c->p,z))return;lb=o;ln=z;memcpy(lc,c->p,z);}
  UT tx[64];int nt=textures(h,b,tx);__unsafe_unretained id<MTLTexture> use[80];int nu=0;for(int i=0;i<nt;i++)use[nu++]=tx[i];for(int i=0;i<h->nuav&&nu<80;i++)use[nu++]=b->ut[h->uav[i].reg];id<MTLCommandBuffer> cb=frameuse(use,nu);
  id<MTLComputeCommandEncoder> e=[cb computeCommandEncoder];[e setComputePipelineState:ps];
  for(int i=0;i<14;i++)if(h->cbsize[i]){NSUInteger o;const void*x=cbuf(h,b,i,&o);[e setBuffer:(__bridge UB)x offset:o atIndex:i];}
  for(int i=0;i<nt;i++)[e setTexture:tx[i] atIndex:i];if(h->npush)[e setBytes:b->push length:256 atIndex:29];
  for(int i=0;i<h->nuav;i++)[e setTexture:b->ut[h->uav[i].reg] atIndex:64+h->uav[i].reg];
  for(int i=0;i<h->nbuf;i++)[e setBuffer:h->buf[i].rw?b->ub[h->buf[i].reg]:b->sb[spc(b,h->buf[i].space)][h->buf[i].reg] offset:0 atIndex:h->buf[i].idx];
  for(int i=0;i<16;i++)if(h->smpmask>>i&1)[e setSamplerState:(__bridge USM)smpfor(b,ds,i) atIndex:i];
  [e dispatchThreadgroups:MTLSizeMake(x,y,z) threadsPerThreadgroup:MTLSizeMake(h->wg[0],h->wg[1],h->wg[2])];[e endEncoding];ndisp++;}}
// image to image; formats may differ (for example the window's BGRA order), then a small shader of ours does it
// Copying an image that is only waiting to be cleared: the other one gets the same clear. The game does this with the window image at the start of a frame, which would otherwise wait for the end of the last one
static int copyclear(id<MTLTexture> d,id<MTLTexture> s){if(!d||!s||d==s)return 0;for(int k=0;k<2;k++){id<MTLTexture> x=k?s:d;MTLPixelFormat f=x.pixelFormat;if(x.textureType!=MTLTextureType2D||x.mipmapLevelCount!=1||!(x.usage&MTLTextureUsageRenderTarget)||(f!=MTLPixelFormatBGRA8Unorm&&f!=MTLPixelFormatRGBA8Unorm))return 0;}
  endpass();for(int i=0;i<nclr;i++)if(clr[i].x==s&&!clr[i].dep&&!clr[i].slice){CLR c=clr[i];c.x=d;clearlater(c);return 1;}return 0;}
static int imgcopy(id<MTLTexture> d,id<MTLTexture> s){if(!d||!s||d==s||d.width!=s.width||d.height!=s.height||d.depth!=s.depth||d.arrayLength!=s.arrayLength)return 0;if(copyclear(d,s))return 1;
  if(d.pixelFormat==s.pixelFormat){id<MTLBlitCommandEncoder> e=[frame2(s,d) blitCommandEncoder];[e copyFromTexture:s toTexture:d];[e endEncoding];}
  else{if(isdepth(d.pixelFormat)||isdepth(s.pixelFormat)||d.textureType!=MTLTextureType2D)return 0;static id<MTLLibrary> l;NSError*er=nil;if(!l)l=[dev newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal;vertex float4 v(uint i [[vertex_id]]){return float4(i==1?3:-1,i==2?3:-1,0,1);}fragment float4 f(float4 p [[position]],texture2d<float> t [[texture(0)]]){return t.read(uint2(p.xy));}" options:nil error:&er];
    id k=[NSString stringWithFormat:@"copy%lu",(unsigned long)d.pixelFormat];id ps=psos[k];if(!ps){MTLRenderPipelineDescriptor*p=[MTLRenderPipelineDescriptor new];p.vertexFunction=[l newFunctionWithName:@"v"];p.fragmentFunction=[l newFunctionWithName:@"f"];p.colorAttachments[0].pixelFormat=d.pixelFormat;ps=[dev newRenderPipelineStateWithDescriptor:p error:&er];if(!ps)return 0;psos[k]=ps;}
    MTLRenderPassDescriptor*r=[MTLRenderPassDescriptor new];r.colorAttachments[0].texture=d;r.colorAttachments[0].loadAction=MTLLoadActionDontCare;r.colorAttachments[0].storeAction=MTLStoreActionStore;id<MTLRenderCommandEncoder> e=[frame2(s,d) renderCommandEncoderWithDescriptor:r];[e setRenderPipelineState:ps];[e setFragmentTexture:s atIndex:0];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];[e endEncoding];}
  return 1;}
static void wt_resolve(P t,P o){@autoreleasepool{if(o&&layer){id<MTLTexture> w=win();if(!imgcopy(gettex(o),w))skip("window image not copied to a %ux%u image, format %u",R32(o+0x80),R32(o+0x84),R32(o+0xb8));}}}
static void rt_resolve(P t,P o){@autoreleasepool{if(o&&!imgcopy(gettex(o),gettex(*(P*)(t+0x38))))skip("target not copied to a %ux%u image, format %u",VT(o,NULLTEX)?R32(o+0x80):0,VT(o,NULLTEX)?R32(o+0x84):0,VT(o,NULLTEX)?R32(o+0xb8):0);}}
static void cb_copy(P t,P d,P s){if(!d||!s)return;@autoreleasepool{id<MTLBuffer> bd=getbuf(d),bs=getbuf(s);id<MTLTexture> td=gettex(d),ts=gettex(s);if(bd&&bs){NSUInteger n=MIN(bd.length,bs.length);id<MTLBlitCommandEncoder> e=[frameuse(0,0) blitCommandEncoder];[e copyFromBuffer:bs sourceOffset:0 toBuffer:bd destinationOffset:0 size:n];[e endEncoding];}
  else if(imgcopy(td,ts));
  else skip("copy between images that do not match (formats %d and %d)",VT(d,NULLTEX)?R32(d+0xb8):-1,VT(s,NULLTEX)?R32(s+0xb8):-1);}}
// slot 14: whole image into another one, stretched if the sizes differ. The Direct3D version draws a full-screen piece for that
static void cb_stretch(P t,P s,P d){if(!d||!s)return;@autoreleasepool{id<MTLTexture> a=gettex(s),b=gettex(d);if(imgcopy(b,a)||copyclear(b,a))return;
  if(!a||!b||a==b||isdepth(a.pixelFormat)||isdepth(b.pixelFormat)||a.textureType!=MTLTextureType2D||b.textureType!=MTLTextureType2D){skip("stretched copy not possible (formats %d to %d)",a?(int)a.pixelFormat:-1,b?(int)b.pixelFormat:-1);return;}
  static id<MTLLibrary> l;NSError*er=nil;if(!l)l=[dev newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal;struct V{float4 p [[position]];float2 u;};vertex V v(uint i [[vertex_id]]){V o;o.p=float4(i==1?3:-1,i==2?-3:1,0,1);o.u=float2(i==1?2:0,i==2?2:0);return o;}fragment float4 f(V i [[stage_in]],texture2d<float> t [[texture(0)]]){constexpr sampler s(filter::linear);return t.sample(s,i.u,level(0));}" options:nil error:&er];
  id k=[NSString stringWithFormat:@"stretch%lu",(unsigned long)b.pixelFormat];id ps=psos[k];if(!ps){MTLRenderPipelineDescriptor*p=[MTLRenderPipelineDescriptor new];p.vertexFunction=[l newFunctionWithName:@"v"];p.fragmentFunction=[l newFunctionWithName:@"f"];p.colorAttachments[0].pixelFormat=b.pixelFormat;ps=[dev newRenderPipelineStateWithDescriptor:p error:&er];if(!ps){skip("stretched copy: no pipeline for format %lu",(unsigned long)b.pixelFormat);return;}psos[k]=ps;}
  MTLRenderPassDescriptor*r=[MTLRenderPassDescriptor new];r.colorAttachments[0].texture=b;r.colorAttachments[0].loadAction=MTLLoadActionDontCare;r.colorAttachments[0].storeAction=MTLStoreActionStore;id<MTLRenderCommandEncoder> e=[frame2(a,b) renderCommandEncoderWithDescriptor:r];[e setRenderPipelineState:ps];[e setFragmentTexture:a atIndex:0];[e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];[e endEncoding];
  }}
typedef struct{int l,t,f,r,b,k;}Box;
// Metal's plain buffer copy only takes multiples of 4 bytes; Direct3D takes any, so odd ones go through a small shader
static void bytecopy(id<MTLBuffer> s,NSUInteger a,id<MTLBuffer> d,NSUInteger b,NSUInteger n){static id<MTLComputePipelineState> ps;if(!ps){NSError*e=nil;id<MTLLibrary> l=[dev newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal;kernel void bytecopy(device const uchar*s[[buffer(0)]],device uchar*d[[buffer(1)]],constant uint2&o[[buffer(2)]],uint i[[thread_position_in_grid]]){d[o.y+i]=s[o.x+i];}" options:nil error:&e];if(l)ps=[dev newComputePipelineStateWithFunction:[l newFunctionWithName:@"bytecopy"] error:&e];if(!ps){skip("byte copy shader failed");return;}}
  uint32_t o[2]={(uint32_t)a,(uint32_t)b};id<MTLComputeCommandEncoder> e=[frameuse(0,0) computeCommandEncoder];[e setComputePipelineState:ps];[e setBuffer:s offset:0 atIndex:0];[e setBuffer:d offset:0 atIndex:1];[e setBytes:o length:8 atIndex:2];[e dispatchThreads:MTLSizeMake(n,1,1) threadsPerThreadgroup:MTLSizeMake(MIN(n,ps.maxTotalThreadsPerThreadgroup),1,1)];[e endEncoding];}
static void cb_copypart(P t,P d,int*at,P s,Box*bx,U dl,U ds,U sl,U ss){if(!d||!s)return;@autoreleasepool{id<MTLBuffer> bd=getbuf(d),bs=getbuf(s);if(bd&&bs){NSUInteger a=bx?bx->l:0,n=bx?bx->r-bx->l:bs.length;if(!n)return;if(at[0]>=0&&a+n<=bs.length&&at[0]+n<=bd.length&&(a|n|at[0])&3){bytecopy(bs,a,bd,at[0],n);return;}if(at[0]<0||a+n>bs.length||at[0]+n>bd.length){skip("partial buffer copy outside its bounds: from %lu size %lu of %lu to %d of %lu, object kinds %llx %llx",(unsigned long)a,(unsigned long)n,(unsigned long)bs.length,at[0],(unsigned long)bd.length,*(Q*)s-(Q)img,*(Q*)d-(Q)img);return;}id<MTLBlitCommandEncoder> e=[frameuse(0,0) blitCommandEncoder];[e copyFromBuffer:bs sourceOffset:a toBuffer:bd destinationOffset:at[0] size:n];[e endEncoding];return;}
  id<MTLTexture> x=gettex(s),y=gettex(d);if(!x||!y||x.pixelFormat!=y.pixelFormat||sl>=x.mipmapLevelCount||dl>=y.mipmapLevelCount){skip("partial copy not possible (formats %d to %d, mips %u %u)",x?(int)x.pixelFormat:-1,y?(int)y.pixelFormat:-1,sl,dl);return;}
  int w=lvl((int)x.width,sl),h=lvl((int)x.height,sl),z=lvl((int)x.depth,sl);Box b=bx?*bx:(Box){0,0,0,w,h,z};if(b.r>w)b.r=w;if(b.b>h)b.b=h;if(b.k>z)b.k=z;int cw=MIN(b.r-b.l,lvl((int)y.width,dl)-at[0]),ch=MIN(b.b-b.t,lvl((int)y.height,dl)-at[1]),cz=MIN(b.k-b.f,lvl((int)y.depth,dl)-at[2]);if(cw<1||ch<1||cz<1){skip("partial copy of nothing");return;}
  id<MTLBlitCommandEncoder> e=[frame2(x,y) blitCommandEncoder];[e copyFromTexture:x sourceSlice:ss sourceLevel:sl sourceOrigin:MTLOriginMake(b.l,b.t,b.f) sourceSize:MTLSizeMake(cw,ch,cz) toTexture:y destinationSlice:ds destinationLevel:dl destinationOrigin:MTLOriginMake(at[0],at[1],at[2])];[e endEncoding];}}
// ---- vertex and index buffers. The Null objects keep the data in plain memory (vertex +0x88, index +0x50); this keeps a Metal copy until the engine locks them again
static PM meshmap={.own=2},persist; // persist: buffers the engine writes to at any time, never cached
 static P (*o_vbdel)(P,U),(*o_pbdel)(P,U); static void (*o_vblock)(P,P,U,U,P*),(*o_vbplock)(P,P,U,U,P*),(*o_pblock)(P,P,U,U,P*,P,P);
static PM meshver;static U meshgen=1; // rises with every changed mesh
static void meshdrop(P o){MLOCK();__atomic_add_fetch(&meshgen,1,__ATOMIC_RELEASE);pm_put(&meshver,o,(P)((Q)pm_get(&meshver,o)+1));pm_del(&gpumesh,o);pm_del(&meshmap,o);MUNLOCK();}
static PM laymap;static P vbdel(P o,U f){deadset(o,1);meshdrop(o);MLOCK();{Q*l=(Q*)pm_get(&laymap,o);if(l)l[3]=0;}pm_del(&persist,o);MUNLOCK();return o_vbdel(o,f);} static P pbdel(P o,U f){deadset(o,1);meshdrop(o);return o_pbdel(o,f);}
static void vblock(P o,P a,U b,U c,P*r){meshdrop(o);o_vblock(o,a,b,c,r);} static void vbplock(P o,P a,U b,U c,P*r){meshdrop(o);MLOCK();pm_put(&persist,o,(P)1);MUNLOCK();o_vbplock(o,a,b,c,r);} static void vbunlock(P o){meshdrop(o);}
static void pblock(P o,P a,U b,U c,P*r,P x,P y){meshdrop(o);o_pblock(o,a,b,c,r,x,y);} static void pbunlock(P o){meshdrop(o);}
static const void*meshbuf(P o,P data,Q z){MLOCK();const void*g=pm_get(&gpumesh,o);if(!g&&(g=pm_get(&meshmap,o))&&((__bridge UB)g).length<z)g=0;MUNLOCK();if(g)return g;if(!data||!z)return 0;const void*x=CFBridgingRetain([dev newBufferWithBytes:data length:z options:0]);MLOCK();if(!pm_get(&persist,o))pm_put(&meshmap,o,x);bury(2,(P)x);MUNLOCK();return x;} // our own hold ends with the next frame
static P (*o_newvb)(P,U,P,U,U,U,P);static P newvb(P t,U n,P fmt,U st,U ty,U a,P data){P o=o_newvb(t,n,fmt,st,ty,a,data);deadset(o,0);if(o&&data&&n&&st){P r=0;o_vblock(o,0,0,n,&r);if(r)memcpy(r,data,(Q)n*st);}return o;}
static P (*o_newpb)(P,U,U,U,P,U,P,P);static P newpb(P t,U n,U np,U ty,P nm,U it,P data,P fl){P o=o_newpb(t,n,np,ty,nm,it,data,fl);deadset(o,0);if(o&&data&&n){P r=0,i=0;o_pblock(o,0,0,n,&r,&i,0);if(r)memcpy(r,data,(Q)n*(it?4:2));}return o;}
// ---- targets: the Null version remembers only the first color image, so all attachments are kept here
typedef struct{P o[9];U layer[9];}RT; // [0] depth, [1..8] color
static PM rtmap; static void hold(P*slot,P o){((void(*)(P*,P))(img+0xea008))(slot,o);}
static NSUInteger slices(id<MTLTexture> x){return x.textureType==MTLTextureTypeCube?6:x.arrayLength;}
static P (*o_newrt)(P,P,Q);static P newrt(P t,P list,Q n){P o=o_newrt(t,list,n);if(!o)return o;RT*r=calloc(1,sizeof*r);for(Q i=0;i<n;i++){P e=list+i*0x18;U k=R32(e+8);if(k<9&&*(P*)e){hold(&r->o[k],*(P*)e);r->layer[k]=R32(e+0xc);}}MLOCK();pm_put(&rtmap,o,r);MUNLOCK();return o;}
static P (*o_rtdel)(P,U);static P rtdel(P o,U f){MLOCK();RT*r=(void*)pm_get(&rtmap,o);pm_del(&rtmap,o);MUNLOCK();if(r){for(int i=0;i<9;i++)hold(&r->o[i],0);free(r);}return o_rtdel(o,f);}
static id<MTLTexture> windepth;
static id<MTLTexture> depthof(P rt){if(!rt)return nil;if(VT(rt,NULLWT)){if(!layer)return nil;id<MTLTexture> w=win();if(!windepth||windepth.width!=w.width||windepth.height!=w.height)(endpass()),windepth=mktex(MTLPixelFormatDepth32Float_Stencil8,MTLTextureType2D,(int)w.width,(int)w.height,1,1);return windepth;}
  RT*r=VT(rt,NULLRT)?(void*)pm_get(&rtmap,rt):0;id<MTLTexture> x=r?gettex(r->o[0]):nil;return x&&isdepth(x.pixelFormat)?x:nil;}
static P curtarget(P t){return ((P(*)(P))(*(P**)t)[20])(t);}
static void clear_depth(P t,U flags,float z,U st){id<MTLTexture> x=depthof(curtarget(t));if(x&&(flags&2))cleardepth(x,z,st);}
static void cb_scissor(P t,int*r){memcpy(bindof(t,0)->sci,r,16);}
static MTLCompareFunction cmpf(U v){U d=TB(0x2d2e160,v);return d>=1&&d<=8?(MTLCompareFunction)(d-1):MTLCompareFunctionAlways;}
static MTLStencilOperation sop(U v){static const MTLStencilOperation m[]={0,MTLStencilOperationKeep,MTLStencilOperationZero,MTLStencilOperationReplace,MTLStencilOperationIncrementClamp,MTLStencilOperationDecrementClamp,MTLStencilOperationInvert,MTLStencilOperationIncrementWrap,MTLStencilOperationDecrementWrap};U d=TB(0x2d2e140,v);return d<9?m[d]:0;}
static id<MTLDepthStencilState> depthstate(P ds,int have,int hs){static struct{U k[10];id<MTLDepthStencilState> x;}c[256];static int nc;int on=have&&ds&&R8(ds+0x11d),st=hs&&ds&&R8(ds+0x12e);
  U k[10]={on,on&&R8(ds+0x11e),on?R32(ds+0x120):0,st,0};if(st)memcpy(k+4,ds+0x130,16),k[8]=R32(ds+0x144),k[9]=R32(ds+0x148);for(int i=0;i<nc;i++)if(!memcmp(c[i].k,k,sizeof k))return c[i].x;id<MTLDepthStencilState> x;
  MTLDepthStencilDescriptor*d=[MTLDepthStencilDescriptor new];d.depthCompareFunction=on?cmpf(k[2]):MTLCompareFunctionAlways;d.depthWriteEnabled=k[1]!=0;
  if(st){MTLStencilDescriptor*s=[MTLStencilDescriptor new];s.stencilFailureOperation=sop(k[4]);s.depthFailureOperation=sop(k[5]);s.depthStencilPassOperation=sop(k[6]);s.stencilCompareFunction=cmpf(k[7]);s.readMask=k[8]>255?255:k[8];s.writeMask=k[9]>255?255:k[9];d.frontFaceStencil=d.backFaceStencil=s;}
  x=[dev newDepthStencilStateWithDescriptor:d];if(nc<256){memcpy(c[nc].k,k,sizeof k);c[nc++].x=x;}return x;}
#include "cull.inc"
// start = first vertex (or the number added to every index); idx: 1 = indexed, from index istart
static struct{const void*tex[2][64],*smp[2][16],*ps,*ds,*cb[2][32];const char*mem[2][32];NSUInteger co[2][32];int cz[2][32];int vp[4],push[2],have,cull,fill,clip;U sref;float db,ss;MTLScissorRect sr;}sent; // what the open pass already has
// the last draw waits here, so that following ones can join it
static struct{const void*ib;Q off;int n,isz;U ni,bi;}pend;
// Metal calls of the open drawing pass go through a queue to a second thread: this thread works out what to draw, that one tells Metal.
// Objects in the queue stay alive because removed ones are only freed at the next frame start; whoever ends the pass waits for the queue to be empty first.
enum{Q_PS,Q_VBUF,Q_VOFF,Q_FBUF,Q_FOFF,Q_VTEX,Q_FTEX,Q_VSMP,Q_FSMP,Q_VIEW,Q_SCIS,Q_DS,Q_SREF,Q_CULL,Q_FILL,Q_CLIP,Q_BIAS,Q_DRAWI,Q_DRAW};
typedef struct{U op,i;const void*p;Q o;union{int r[6];U u[6];};}QE; // 48 bytes
#define QN 32768u
static QE qe[QN]; static _Alignas(128) Q qw; static _Alignas(128) Q ql; static _Alignas(128) Q qr; static _Alignas(128) int qsleep; static dispatch_semaphore_t qsem; static int qstarted; static __unsafe_unretained id<MTLRenderCommandEncoder> qenc;
static void qrun(const QE*x){__unsafe_unretained id<MTLRenderCommandEncoder> e=qenc;switch(x->op){
  case Q_PS:[e setRenderPipelineState:(__bridge id)x->p];break;case Q_VBUF:[e setVertexBuffer:(__bridge UB)x->p offset:x->o atIndex:x->i];break;case Q_VOFF:[e setVertexBufferOffset:x->o atIndex:x->i];break;
  case Q_FBUF:[e setFragmentBuffer:(__bridge UB)x->p offset:x->o atIndex:x->i];break;case Q_FOFF:[e setFragmentBufferOffset:x->o atIndex:x->i];break;case Q_VTEX:[e setVertexTexture:(__bridge UT)x->p atIndex:x->i];break;case Q_FTEX:[e setFragmentTexture:(__bridge UT)x->p atIndex:x->i];break;
  case Q_VSMP:[e setVertexSamplerState:(__bridge USM)x->p atIndex:x->i];break;case Q_FSMP:[e setFragmentSamplerState:(__bridge USM)x->p atIndex:x->i];break;case Q_VIEW:[e setViewport:(MTLViewport){x->r[0],x->r[1],x->r[2],x->r[3],0,1}];break;
  case Q_SCIS:[e setScissorRect:(MTLScissorRect){x->r[0],x->r[1],x->r[2],x->r[3]}];break;case Q_DS:[e setDepthStencilState:(__bridge id)x->p];break;case Q_SREF:[e setStencilReferenceValue:x->i];break;case Q_CULL:[e setCullMode:x->i];break;case Q_FILL:[e setTriangleFillMode:x->i];break;case Q_CLIP:[e setDepthClipMode:x->i];break;
  case Q_BIAS:[e setDepthBias:((float*)x->r)[0] slopeScale:((float*)x->r)[1] clamp:0];break;
  case Q_DRAWI:[e drawIndexedPrimitives:x->i indexCount:x->u[0] indexType:x->u[1]==4?MTLIndexTypeUInt32:MTLIndexTypeUInt16 indexBuffer:(__bridge UB)x->p indexBufferOffset:x->o instanceCount:x->u[2] baseVertex:0 baseInstance:x->u[3]];break;
  case Q_DRAW:[e drawPrimitives:x->i vertexStart:0 vertexCount:x->u[0] instanceCount:x->u[2] baseInstance:x->u[3]];break;}}
static void*qmain(void*a){pthread_setname_np("Metal calls");pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0);Q r=0;for(;;){Q w=__atomic_load_n(&qw,__ATOMIC_ACQUIRE);if(r==w){int k=0;while(k++<2000&&__atomic_load_n(&qw,__ATOMIC_ACQUIRE)==r)__builtin_arm_yield();if(k<2000)continue;
      __atomic_store_n(&qsleep,1,__ATOMIC_SEQ_CST);if(__atomic_load_n(&qw,__ATOMIC_SEQ_CST)==r)dispatch_semaphore_wait(qsem,DISPATCH_TIME_FOREVER);else if(!__atomic_exchange_n(&qsleep,0,__ATOMIC_SEQ_CST))dispatch_semaphore_wait(qsem,DISPATCH_TIME_FOREVER);continue;}
    @autoreleasepool{for(;r<w;){qrun(&qe[r%QN]);__atomic_store_n(&qr,++r,__ATOMIC_RELEASE);}}}return 0;}
static void qstart(void){qstarted=1;qsem=dispatch_semaphore_create(0);pthread_t t;pthread_create(&t,0,qmain,0);pthread_detach(t);}
static void flushdraw(void);
static void qshow(void){__atomic_store_n(&qw,ql,__ATOMIC_SEQ_CST);if(__atomic_load_n(&qsleep,__ATOMIC_SEQ_CST)&&__atomic_exchange_n(&qsleep,0,__ATOMIC_SEQ_CST))dispatch_semaphore_signal(qsem);}
static inline void qgo(void){ql++;if(ql-qw>=512)qshow();}
static inline QE*q(U op,U i,const void*p,Q o){if(pend.n)flushdraw();if(ql-__atomic_load_n(&qr,__ATOMIC_ACQUIRE)>=QN){qshow();while(ql-__atomic_load_n(&qr,__ATOMIC_ACQUIRE)>=QN)__builtin_arm_yield();}QE*x=&qe[ql%QN];x->op=op;x->i=i;x->p=p;x->o=o;return x;}
static inline void qq(U op,U i,const void*p,Q o){q(op,i,p,o);qgo();}
static void qdraw(U op,U ty,const void*ib,Q off,U n,U isz,U ni,U bi){pend.n=0;QE*x=q(op,ty,ib,off);x->u[0]=n;x->u[1]=isz;x->u[2]=ni;x->u[3]=bi;qgo();}
static void flushdraw(void){if(pend.n)qdraw(Q_DRAWI,MTLPrimitiveTypeTriangle,pend.ib,pend.off,pend.n,pend.isz,pend.ni,pend.bi);}
static void qdrain(void){flushdraw();if(!qstarted)return;if(ql!=qw)qshow();if(__atomic_load_n(&qr,__ATOMIC_ACQUIRE)==qw)return;int k=0;while(__atomic_load_n(&qr,__ATOMIC_ACQUIRE)!=qw){if(k++<20000)__builtin_arm_yield();else sched_yield();}}
static void encode_draw(P t,int ty,int start,int prims,int idx,int istart,int inst0){
  SHADER*s=shof(cur_sh);if(!s||!s->v||!s->v->msl||(s->p&&!s->p->msl)){skip("shader without vertex stage");return;}static ShOut nop;ShOut*v=s->v,*p=s->p?s->p:&nop;if(!s->p&&!nop.name[0])snprintf(nop.name,200,"/(depth only)");
  P rt=curtarget(t);if(!rt){skip("%s: no target",v->name);return;}int isw=VT(rt,NULLWT);UT col[8]={0},dep=nil;U lay[8]={0};int nc=0;RT*rr=isw?0:VT(rt,NULLRT)?(void*)pm_get(&rtmap,rt):0;
  if(isw){if(!layer)return;col[0]=ovl&&strstr(p->name,"/uiComposite_fragment")?overtex():win();nc=1;}else if(rr){for(int i=0;i<8;i++)if(rr->o[i+1]){col[i]=(__bridge UT)resolve(rr->o[i+1])->t;lay[i]=rr->layer[i+1];if(!col[i]||(lay[i]&&lay[i]>=slices(col[i]))){skip("%s: color target %d not supported yet",p->name,i);return;}nc=i+1;}}
  P sb=*(P*)(t+0xa8);P ds=sb?sb+0x30:0;dep=isw&&!(ds&&(R8(ds+0x11d)||R8(ds+0x12e)))?nil:isw?depthof(rt):rr&&rr->o[0]?(__bridge UT)resolve(rr->o[0])->t:nil;TI*di=dep?tinfo(dep):0;if(di&&!isdepth(di->f)){dep=nil;di=0;}U df=di?di->f:0;if(!nc&&!dep){skip("%s: target not supported yet",p->name);return;}int full=ty==3&&prims==1&&!v->nin&&nc;if(ty==3&&prims==1&&nc&&dep&&!(ds&&(R8(ds+0x11d)||R8(ds+0x12e)))&&!(renc&&renckey.dep==(__bridge const void*)dep&&renckey.col[0]==(__bridge const void*)col[0])){dep=nil;di=0;df=0;} // a single triangle that does not use depth (screen effects): leave the depth image out
  UT to=nc?col[0]:dep;int hs=df==MTLPixelFormatDepth32Float_Stencil8;TI ti=*tinfo(to);
  static const MTLPrimitiveType pt[]={MTLPrimitiveTypePoint,MTLPrimitiveTypeLine,MTLPrimitiveTypeLineStrip,MTLPrimitiveTypeTriangle,MTLPrimitiveTypeTriangleStrip};if(ty<0||ty>4)return;int n=ty==0?prims:ty==1?prims*2:ty==2?prims+1:ty==3?prims*3:prims+2;if(n<1||prims<1)return;
  BD b=bindof(t,0);P vb=*(P*)(t+0xb8),vb2=*(P*)(t+0xc0);if(!v->nin||!vb||nelem(vb)>=v->nin)vb2=0;
  U ni=R32(t+0xdc);if(ni<1||ni>1000000)ni=1;U bi=inst0>0&&inst0<IROWS?inst0:0;
  if(idx&&ty==3&&!vb2&&hidden(v,p,b,ds,vb,*(P*)(t+0x100),start,istart,n,bi,ni,dep,(int*)(t+0x13c)))return;
  if(v->nin&&!vb){layout(v,vb,0);return;}PKey key;memset(&key,0,sizeof key);key.v=v;key.p=p;key.nc=nc;key.dep=df;for(int i=0;i<nc;i++)key.col[i]=col[i]?tinfo(col[i])->f:0;if(v->nin)key.lay=layhash(vb);if(vb2)key.lay=key.lay*0x9e3779b97f4a7c15ull^layhash(vb2);
  if(!ready(v,b)||!ready(p,b))return;UT tx[2][64];int nt[2];nt[0]=textures(v,b,tx[0]);nt[1]=textures(p,b,tx[1]);
  // blend: entry i of each list counts only where its "defined" byte is set, else entry 0. Metal write mask order: red 8, green 4, blue 2, alpha 1
  __typeof__(&key.bl[0]) bl=key.bl;
  for(int i=0;i<nc;i++){if(!ds){bl[i].m=15;continue;}int a=R8(ds+i)?i:0,c=R8(ds+0x70+i)?i:a,w=R8(ds+0xe0+i)?i:0;bl[i].m=(R8(ds+0xe8+w)?8:0)|(R8(ds+0xf8+w)?4:0)|(R8(ds+0xf0+w)?2:0)|(R8(ds+0x100+w)?1:0);
    if((bl[i].en=R8(ds+8+a))){int sep=R8(ds+0x78+c);bl[i].sc=TB(0x2d2e0c8,R32(ds+0x10+4*a));bl[i].dc=TB(0x2d2e0c8,R32(ds+0x30+4*a));bl[i].oc=TB(0x2d2e128,R32(ds+0x50+4*a));bl[i].sa=sep?TB(0x2d2e0c8,R32(ds+0x80+4*c)):TB(0x2d2e0f8,R32(ds+0x10+4*a));bl[i].da=sep?TB(0x2d2e0c8,R32(ds+0xa0+4*c)):TB(0x2d2e0f8,R32(ds+0x30+4*a));bl[i].oa=sep?TB(0x2d2e128,R32(ds+0xc0+4*c)):bl[i].oc;}
  }
  PEnt*pe=pfind(&key);id ps=(__bridge id)pe->ps;if(!ps){MTLVertexDescriptor*vd=layout(v,vb,vb2);if(!vd)return;id<MTLFunction> vf=fn(v),pf=s->p?fn(p):nil;NSError*e=nil;if(vf&&(pf||!s->p)){MTLRenderPipelineDescriptor*d=[MTLRenderPipelineDescriptor new];d.vertexFunction=vf;d.fragmentFunction=pf;if(v->nin)d.vertexDescriptor=vd;
      for(int i=0;i<nc;i++)if(col[i]){MTLRenderPipelineColorAttachmentDescriptor*c=d.colorAttachments[i];c.pixelFormat=col[i].pixelFormat;c.writeMask=bl[i].m;if(bl[i].en){c.blendingEnabled=YES;c.sourceRGBBlendFactor=bf(bl[i].sc);c.destinationRGBBlendFactor=bf(bl[i].dc);c.rgbBlendOperation=bo(bl[i].oc);c.sourceAlphaBlendFactor=bf(bl[i].sa);c.destinationAlphaBlendFactor=bf(bl[i].da);c.alphaBlendOperation=bo(bl[i].oa);}}
      if(dep)d.depthAttachmentPixelFormat=dep.pixelFormat;if(hs)d.stencilAttachmentPixelFormat=dep.pixelFormat;ps=[dev newRenderPipelineStateWithDescriptor:d error:&e];}
    if(!ps){note("Metal pipeline for %s failed: %.300s",p->name,e.localizedDescription.UTF8String);ps=NSNull.null;}pe->ps=CFBridgingRetain(ps);}
  if(ps==NSNull.null){skip("%s: pipeline failed",p->name);return;}
  UB v2=nil;NSUInteger v2o=0;
  if(vb2){P q=*(P*)(vb2+0x88);Q st=R32(vb2+0x70),z=(Q)R32(vb2+0x30)*st;bi=inst0>0?inst0:0;if((!q&&!gpubuf(vb2))||(Q)(bi+ni)*st>z){skip("%s: list of copies not filled in",p->name);return;}
    if(R32(vb2+0x74)==0||R32(vb2+0x74)==3||gpubuf(vb2)){v2=(__bridge UB)meshbuf(vb2,q,z);v2o=bi*st;}else{v2=(__bridge UB)keepf(room(ni*st,&v2o));memcpy((char*)v2.contents+v2o,q+bi*st,ni*st);}bi=0;}
  UB vbuf=nil,ibuf=nil;Q voff=0,ioff=0;int isz=2;if(v->nin){P q=*(P*)(vb+0x88);Q st=R32(vb+0x70),z=(Q)R32(vb+0x30)*st;if((!q&&!gpubuf(vb))||start<0||(Q)start*st>=z||(!idx&&(Q)(start+n)*st>z)){skip("%s: vertices not filled in",p->name);return;}voff=(Q)start*st;
    if(R32(vb+0x74)==0||R32(vb+0x74)==3||idx||gpubuf(vb))vbuf=(__bridge UB)meshbuf(vb,q,z);else{NSUInteger o;Q w=(Q)n*st;const void*k=keepf(room(w,&o));vbuf=(__bridge UB)k;memcpy((char*)vbuf.contents+o,q+voff,w);voff=o;}}
  if(idx){P pb=*(P*)(t+0x100);if(!pb||(!*(P*)(pb+0x50)&&!gpubuf(pb))){skip("%s: index list not filled in",p->name);return;}isz=R32(pb+0x30)?4:2;Q z=(Q)R32(pb+0x34)*isz;ioff=(Q)istart*isz;if(istart<0||ioff+(Q)n*isz>z){skip("%s: index range outside its list",p->name);return;}ibuf=(__bridge UB)meshbuf(pb,*(P*)(pb+0x50),z);}
  int*vp=(int*)(t+0x13c);MTLScissorRect sr={0,0,ti.w,ti.h};if(ds&&R8(ds+0x5dc)){int*r=b->sci,x0=MAX(r[0],0),y0=MAX(r[1],0),x1=MIN(r[0]+r[2],(int)ti.w),y1=MIN(r[1]+r[3],(int)ti.h);if(x1<=x0||y1<=y0)return;sr=(MTLScissorRect){x0,y0,x1-x0,y1-y0};}
  RKey rk;memset(&rk,0,sizeof rk);rk.dep=(__bridge const void*)dep;for(int i=0;i<nc;i++){rk.col[i]=(__bridge const void*)col[i];rk.lay[i]=lay[i];}rk.nc=nc;
  if(nclr){int u=0;__unsafe_unretained id<MTLTexture> use[144];int nu=0;int all=clrseen!=clrgen;clrseen=clrgen;for(int st=0;st<2;st++)for(int i=0;i<nt[st];i++)if(all||(__bridge const void*)tx[st][i]!=sent.tex[st][i])use[nu++]=tx[st][i];if(all||v->nuav||p->nuav)for(int i=0;i<16;i++)use[nu++]=b->ut[i];for(int k=0;k<nclr;k++)for(int i=0;i<nu;i++)u|=use[i]==clr[k].x;if(u)frameuse(use,nu);} // about to be read
  if(!renc||memcmp(&rk,&renckey,sizeof rk)){MTLRenderPassDescriptor*r=[MTLRenderPassDescriptor new];for(int i=0;i<nc;i++)if(col[i]){r.colorAttachments[i].texture=col[i];r.colorAttachments[i].slice=lay[i];r.colorAttachments[i].loadAction=MTLLoadActionLoad;r.colorAttachments[i].storeAction=MTLStoreActionStore;}
    if(dep){r.depthAttachment.texture=dep;r.depthAttachment.loadAction=MTLLoadActionLoad;r.depthAttachment.storeAction=MTLStoreActionStore;}if(hs){r.stencilAttachment.texture=dep;r.stencilAttachment.loadAction=MTLLoadActionLoad;r.stencilAttachment.storeAction=MTLStoreActionStore;}
    if(full&&nc==1&&col[0]&&!bl[0].en&&bl[0].m==15&&!dep&&!sr.x&&!sr.y&&sr.width==ti.w&&sr.height==ti.h&&(vp[2]<=0||vp[3]<=0||(vp[0]<=0&&vp[1]<=0&&vp[0]+vp[2]>=(int)ti.w&&vp[1]+vp[3]>=(int)ti.h))&&p->msl&&!strstr(p->msl,"discard_fragment"))r.colorAttachments[0].loadAction=MTLLoadActionDontCare; // every pixel is overwritten
    endpass();for(int k=0;k<nclr;){int at=-1;if(clr[k].dep){if(clr[k].x==dep)at=0;}else for(int i=0;i<nc;i++)if(clr[k].x==col[i]&&clr[k].slice==lay[i])at=i;if(at<0){k++;continue;}clearinto(r,at,&clr[k]);clr[k]=clr[--nclr];clr[nclr].x=nil;}
    renc=[frame0() renderCommandEncoderWithDescriptor:r];renckey=rk;memset(&sent,0,sizeof sent);if(!qstarted)qstart();qenc=renc;}
  if(sent.ps!=pe->ps){qq(Q_PS,0,(__bridge const void*)ps,0);sent.ps=pe->ps;}if(vbuf&&(sent.cb[0][30]!=(__bridge const void*)vbuf||sent.co[0][30]!=voff)){qq(sent.cb[0][30]==(__bridge const void*)vbuf?Q_VOFF:Q_VBUF,VTXBUF,(__bridge const void*)vbuf,voff);sent.cb[0][30]=(__bridge const void*)vbuf;sent.co[0][30]=voff;}if(v2)qq(Q_VBUF,INSTBUF,(__bridge const void*)v2,v2o);
  int fresh=!sent.have;sent.have=1;if(fresh||memcmp(sent.vp,vp,16)){memcpy(sent.vp,vp,16);{int*r=q(Q_VIEW,0,0,0)->r;if(vp[2]>0&&vp[3]>0)memcpy(r,vp,16);else{r[0]=r[1]=0;r[2]=(int)to.width;r[3]=(int)to.height;}qgo();};}if(fresh||memcmp(&sent.sr,&sr,sizeof sr)){sent.sr=sr;{int*r=q(Q_SCIS,0,0,0)->r;r[0]=(int)sr.x;r[1]=(int)sr.y;r[2]=(int)sr.width;r[3]=(int)sr.height;qgo();};}
  if(dep){id<MTLDepthStencilState> q=depthstate(ds,1,hs);if(sent.ds!=(__bridge const void*)q){qq(Q_DS,0,(__bridge const void*)q,0);sent.ds=(__bridge const void*)q;}if(hs){U rv=ds?R32(ds+0x140)&255:0;if(sent.sref!=rv+1){sent.sref=rv+1;qq(Q_SREF,rv,0,0);}}}
  U cu=ds?TB(0x2d2e180,R32(ds+0x118)):1;int cm=cu==2?MTLCullModeFront:cu==3?MTLCullModeBack:MTLCullModeNone,fm=ds&&TB(0x2d2e190,R32(ds+0x150))==2?MTLTriangleFillModeLines:MTLTriangleFillModeFill,dm=ds&&R8(ds+0x12c)?MTLDepthClipModeClamp:MTLDepthClipModeClip;float db=ds?ceilf(*(float*)(ds+0x124)):0,ss=ds?*(float*)(ds+0x128):0;
  if(fresh||sent.cull!=cm)qq(Q_CULL,(U)(sent.cull=cm),0,0);if(fresh||sent.fill!=fm)qq(Q_FILL,(U)(sent.fill=fm),0,0);if(fresh||sent.clip!=dm)qq(Q_CLIP,(U)(sent.clip=dm),0,0);if(fresh||sent.db!=db||sent.ss!=ss){float*r=(float*)q(Q_BIAS,0,0,0)->r;r[0]=sent.db=db;r[1]=sent.ss=ss;qgo();};
  if(v->npush&&sent.push[0]!=b->pushed){{NSUInteger o;id<MTLBuffer> x=room(256,&o);keepf(x);memcpy((char*)x.contents+o,b->push,256);qq(Q_VBUF,29,(__bridge const void*)x,o);};sent.push[0]=b->pushed;}if(p->npush&&sent.push[1]!=b->pushed){{NSUInteger o;id<MTLBuffer> x=room(256,&o);keepf(x);memcpy((char*)x.contents+o,b->push,256);qq(Q_FBUF,29,(__bridge const void*)x,o);};sent.push[1]=b->pushed;}
  for(int st=0;st<2;st++){ShOut*h=st?p:v;for(int i=0;i<14;i++)if(h->cbsize[i]){NSUInteger o;const void*q=cbuf(h,b,i,&o);UB x=(__bridge UB)q;CBD*cd=b->cbo[i];const char*cm=cd->stamp==blkstamp?cd->mem:0;if(sent.cb[st][i]&&!(sent.cb[st][i]==q&&sent.co[st][i]==o)&&sent.cz[st][i]>=h->cbsize[i]&&!(sent.mem[st][i]&&cm?memcmp(sent.mem[st][i],cm,h->cbsize[i]):memcmp((char*)((__bridge UB)sent.cb[st][i]).contents+sent.co[st][i],(char*)x.contents+o,h->cbsize[i])))continue;sent.cz[st][i]=h->cbsize[i];if(sent.cb[st][i]==q){if(sent.co[st][i]!=o){qq(st?Q_FOFF:Q_VOFF,i,0,o);}}else qq(st?Q_FBUF:Q_VBUF,i,(__bridge const void*)x,o);sent.cb[st][i]=q;sent.co[st][i]=o;sent.mem[st][i]=cm;}}
  for(int st=0;st<2;st++){ShOut*h=st?p:v;
    for(int i=0;i<nt[st];i++)if(sent.tex[st][i]==(__bridge const void*)tx[st][i])continue;else if(sent.tex[st][i]=(__bridge const void*)tx[st][i],1)qq(st?Q_FTEX:Q_VTEX,i,sent.tex[st][i],0);
    for(int i=0;i<h->nuav;i++)qq(st?Q_FTEX:Q_VTEX,64+h->uav[i].reg,(__bridge const void*)b->ut[h->uav[i].reg],0);
    for(int i=0;i<h->nbuf;i++){UB x=h->buf[i].rw?b->ub[h->buf[i].reg]:b->sb[spc(b,h->buf[i].space)][h->buf[i].reg];U z=h->buf[i].idx;if(z<28){if(sent.cb[st][z]==(__bridge const void*)x)continue;sent.cb[st][z]=(__bridge const void*)x;}qq(st?Q_FBUF:Q_VBUF,h->buf[i].idx,(__bridge const void*)x,0);}
    for(int i=0;i<16;i++)if(h->smpmask>>i&1){const void*q=smpfor(b,ds,i);if(sent.smp[st][i]==q)continue;sent.smp[st][i]=q;USM x=(__bridge USM)q;qq(st?Q_FSMP:Q_VSMP,i,(__bridge const void*)x,0);}}
  // parts drawn one after the other with nothing changed, whose triangles follow each other in the same list, become one draw
  if(idx&&ty==3){const void*ib=(__bridge const void*)ibuf;if(pend.n&&pend.ib==ib&&pend.isz==isz&&pend.off+(Q)pend.n*isz==ioff&&pend.ni==ni&&pend.bi==bi)pend.n+=n;else{flushdraw();pend=(__typeof__(pend)){ib,ioff,n,isz,ni,bi};}ndraws++;return;}
  flushdraw();
  if(idx)qdraw(Q_DRAWI,(U)pt[ty],(__bridge const void*)ibuf,ioff,n,isz,ni,bi);else qdraw(Q_DRAW,(U)pt[ty],0,0,n,0,ni,bi);
  ndraws++;}
// a target's size comes from its first image of any kind; the Null version answers 1x1 for the depth-only shadow targets
// (a target can also be one face of a cube image, whose object has another layout)
static RT*rtof(P o){MLOCK();RT*r=(void*)pm_get(&rtmap,o);MUNLOCK();return r;}
static P rt_size(P o,int*z){RT*r=rtof(o);P x=0;if(r)for(int i=1;i<10&&!x;i++)x=r->o[i%9];z[0]=z[1]=1;if(x&&VT(x,NULLTEX)){z[0]=R32(x+0x80);z[1]=R32(x+0x84);}else if(x){id<MTLTexture> c=gettex(x);if(c){z[0]=(int)c.width;z[1]=(int)c.height;}}return z;}
static U cubefmt(P o); static U rt_fmt(P o){RT*r=rtof(o);P x=r?r->o[1]:0;return !x?0xb:VT(x,NULLTEX)?R32(x+0xb8):cubefmt(x);}
static P rt_color(P o,int i){RT*r=rtof(o);return r&&i>=0&&i<8?r->o[i+1]:0;} static P rt_depth(P o){RT*r=rtof(o);return r?r->o[0]:0;}
static void mesh_install(void){
#define HOOK(o,vt,i,f) o=(__typeof__(o))SLOT(vt,i);SLOT(vt,i)=(P)f
  HOOK(o_vbdel,NULLVB,0,vbdel);HOOK(o_vblock,NULLVB,13,vblock);HOOK(o_vbplock,NULLVB,14,vbplock);SLOT(NULLVB,15)=(P)vbunlock;HOOK(o_pbdel,NULLPB,0,pbdel);HOOK(o_pblock,NULLPB,13,pblock);SLOT(NULLPB,14)=(P)pbunlock;
  HOOK(o_newvb,NULLDEV,28,newvb);HOOK(o_newpb,NULLDEV,30,newpb);HOOK(o_newrt,NULLDEV,34,newrt);HOOK(o_rtdel,NULLRT,0,rtdel);SLOT(NULLRT,1)=img+0x13f9c0;SLOT(NULLRT,11)=(P)rt_size;SLOT(NULLRT,12)=(P)rt_fmt;SLOT(NULLRT,16)=(P)rt_color;SLOT(NULLRT,17)=(P)rt_depth;SLOT(NULLCB,27)=(P)cb_scissor;SLOT(NULLSH,13)=img+0xc8a800;} // shader slot 13: the engine's plain binding list; contains no Direct3D
// the engine offers a list of pixel formats; take the first that exists here (the Null device takes the first, whatever it is)
static U pickfmt(P t,P prof,U**list){U*a=list[0],*e=list[1];for(U*p=a;p<e;p++)if(*p<48&&R32(img+0x2f718e0+*p*4))return *p;return a<e?*a:0x2c;}
static P newset(P t,P lay){return ((P(*)(P,P))(img+0xc834a0))(t,lay);}
// the Null device drops the requested blend/depth/sampler settings and keeps defaults; put them in, as the D3D11 version does
static P (*o_newsb)(P,P*,P);static P newsb(P t,P*o,P desc){P r=o_newsb(t,o,desc);if(*o&&desc)memcpy(*o+0x30,desc,0x5e0);return r;}
// ---- per-instance data (position, colors, flags). The Null device's manager drops it; this does what InstanceDataManagerVK does:
// append each batch to a big list, hand back its binding (t3), first row and count. A page is reused three frames later.
typedef struct{Q z;P set;U first,pad;P data;U n,pad2;}INST;
typedef struct IPAGE{P stb,set;struct IPAGE*next;}IPAGE;
static IPAGE*ipg[4],*ifree;static U iused;static pthread_mutex_t ilock=PTHREAD_MUTEX_INITIALIZER;
static IPAGE*inst_page(void){IPAGE*p=ifree;if(p){ifree=p->next;return p;}p=calloc(1,sizeof*p);P t=*(P*)(img+0x2a7c770);U fl[4]={0};
  ((P(*)(P,P*,U,U,U,P,U*,U))SLOT(NULLDEV,45))(t,&p->stb,IROWS*ISTRIDE,ISTRIDE,0,0,fl,0x2c);p->set=newset(t,0);if(!p->stb||!p->set){note("instance list could not be made");free(p);return 0;}
  __atomic_add_fetch((int*)(p->set+0x10),1,__ATOMIC_SEQ_CST);BE e={p->stb,3,0};Q d[10]={0};d[2]=(Q)&e;d[3]=1;((void(*)(P,P,Q*))(*(P**)p->set)[13])(p->set,0,d);return p;}
static INST*inst_add(P m,INST*o,P data,U n){pthread_mutex_lock(&ilock);memset(o,0,sizeof*o);o->data=data;if(!n||n>IROWS||!data)goto out;
  if(!ipg[0]||iused+n>IROWS){IPAGE*p=inst_page();if(!p)goto out;p->next=ipg[0];ipg[0]=p;iused=0;}
  @autoreleasepool{memcpy((char*)getbuf(ipg[0]->stb).contents+(Q)iused*ISTRIDE,data,(Q)n*ISTRIDE);}
  o->set=ipg[0]->set;o->first=iused;o->n=n;iused+=n;
out:pthread_mutex_unlock(&ilock);return o;}
static void inst_reset(P m){pthread_mutex_lock(&ilock);IPAGE*p=ipg[3];while(p){IPAGE*q=p->next;p->next=ifree;ifree=p;p=q;}ipg[3]=ipg[2];ipg[2]=ipg[1];ipg[1]=ipg[0];ipg[0]=0;iused=0;pthread_mutex_unlock(&ilock);}
#define NULLINST 0x1c8ec90
static void draw_install(void){tex_install();SLOT(NULLINST,2)=(P)inst_add;SLOT(NULLINST,4)=(P)inst_add;SLOT(NULLINST,5)=(P)inst_reset;mesh_install();o_newsb=(P(*)(P,P*,P))SLOT(NULLDEV,23);SLOT(NULLDEV,23)=(P)newsb;SLOT(NULLDEV,22)=(P)pickfmt;
  ((void(*)(void))(img+0xc85ea8))();((void(*)(P))(img+0xd1e568))(img+0x2f718e0); // the engine's own number tables (formats, blend, compare); plain data
  psos=[NSMutableDictionary new];
  MTLSamplerDescriptor*s=[MTLSamplerDescriptor new];s.minFilter=s.magFilter=MTLSamplerMinMagFilterLinear;defsmp=[dev newSamplerStateWithDescriptor:s];
  o_cbdel=(P(*)(P,U))SLOT(NULLCBUF,0);SLOT(NULLCBUF,0)=(P)cbdel;SLOT(NULLCBUF,13)=(P)cb_upload;o_smpdel=(P(*)(P,U))SLOT(0x20cdf48,0);SLOT(0x20cdf48,0)=(P)smpdel;
  SLOT(NULLDEV,54)=(P)newocc;SLOT(OCCQ,3)=SLOT(OCCQ,4)=SLOT(OCCQ,11)=SLOT(OCCQ,12)=(P)occ_none;SLOT(OCCQ,13)=(P)occ_state;
  o_newcb=(P(*)(P,P*,U,U,P))SLOT(NULLDEV,44);SLOT(NULLDEV,44)=(P)newcb;SLOT(NULLDEV,58)=(P)newsampler;SLOT(NULLDEV,42)=(P)newset; // the engine's plain binding list; contains no Direct3D
  SLOT(NULLCB,3)=(P)cb_bindset;SLOT(NULLCB,52)=(P)cb_bind;SLOT(NULLCB,5)=(P)cb_const;SLOT(NULLCB,29)=(P)cb_dispatch;SLOT(NULLCB,12)=(P)cb_copy;SLOT(NULLCB,13)=(P)cb_copypart;SLOT(NULLCB,14)=(P)cb_stretch;SLOT(NULLWT,15)=(P)wt_resolve;SLOT(NULLRT,15)=(P)rt_resolve;
  o_newstb=(P(*)(P,P*,U,U,U,P,U*))SLOT(NULLDEV,45);SLOT(NULLDEV,45)=(P)newstb;SLOT(NULLSTB,14)=(P)stb_upload;SLOT(NULLSTB,16)=(P)stb_read;SLOT(NULLSTB,17)=(P)stb_readend;o_fcdel=(void*)SLOT(NULLFENCE,0);SLOT(NULLFENCE,0)=(P)fc_del;SLOT(NULLFENCE,11)=(P)fc_issue;SLOT(NULLFENCE,12)=(P)fc_status;SLOT(NULLFENCE,13)=(P)fc_block;o_stbdel=(P(*)(P,U))SLOT(NULLSTB,0);SLOT(NULLSTB,0)=(P)stbdel;}
