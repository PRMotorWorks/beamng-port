// Image contents: files loaded by the engine, cube images, later changes to images. Included by draw.inc.
// The engine reads and unpacks the files itself. It then passes a table with one entry per mip level and array layer.
#define NULLCUBE 0x1c8f120
typedef struct{P mem;U pitch,slice;} TexData; // the engine's (and Direct3D's) table entry
static NSMapTable*cpucopy,*cubefmts;
static int maxmips(int w,int h,int d){int m=MAX(w,MAX(h,d)),n=0;while(m){n++;m>>=1;}return n?n:1;}
static int isbc(MTLPixelFormat f){return f>=MTLPixelFormatBC1_RGBA&&f<=MTLPixelFormatBC7_RGBAUnorm_sRGB;}
// bytes per pixel, or per 4x4 block
static int unitbytes(MTLPixelFormat f){switch(f){case MTLPixelFormatR8Unorm:case MTLPixelFormatA8Unorm:case MTLPixelFormatR8Snorm:case MTLPixelFormatR8Uint:return 1;case MTLPixelFormatRG8Unorm:case MTLPixelFormatRG8Snorm:case MTLPixelFormatR16Float:case MTLPixelFormatR16Unorm:case MTLPixelFormatR16Uint:case MTLPixelFormatB5G6R5Unorm:case MTLPixelFormatBGR5A1Unorm:case MTLPixelFormatDepth16Unorm:return 2;
  case MTLPixelFormatRGBA16Float:case MTLPixelFormatRGBA16Unorm:case MTLPixelFormatRG32Float:case MTLPixelFormatBC1_RGBA:case MTLPixelFormatBC1_RGBA_sRGB:case MTLPixelFormatBC4_RUnorm:case MTLPixelFormatBC4_RSnorm:return 8;case MTLPixelFormatRGBA32Float:return 16;default:return isbc(f)?16:4;}}
static int rowbytes(MTLPixelFormat f,int w){return isbc(f)?(w+3)/4*unitbytes(f):w*unitbytes(f);}
static int nrows(MTLPixelFormat f,int h){return isbc(f)?(h+3)/4:h;}
static int lvl(int v,int l){v>>=l;return v<1?1:v;}
// the profile's color flags choose between the plain and the sRGB version of a format, as in the Direct3D 11 backend
static U srgbfmt(U f,P prof){if(!prof)return f;U fl=R32(prof+0xc);static const U a[5]={11,29,32,35,42},b[5]={12,30,33,36,43};
  if(fl>>14&1){if(f==14)return 12;for(int i=0;i<5;i++)if(f==a[i])return b[i];}else if(fl>>15&1)for(int i=0;i<5;i++)if(f==b[i])return a[i];return f;}
static id<MTLTexture> datatex(MTLPixelFormat f,MTLTextureType ty,int w,int h,int d,int arr,int mips){MTLTextureDescriptor*t=[MTLTextureDescriptor new];t.textureType=ty;t.pixelFormat=f;t.width=w;t.height=h;t.depth=d;t.arrayLength=arr;t.mipmapLevelCount=mips;t.storageMode=MTLStorageModeShared;
  t.usage=MTLTextureUsageShaderRead|(isbc(f)?0:isdepth(f)?MTLTextureUsageRenderTarget:MTLTextureUsageRenderTarget|MTLTextureUsageShaderWrite);return [dev newTextureWithDescriptor:t];}
static id<MTLTexture> loadtex(U fmt,int w,int h,int d,int arr,int mips,TexData*s);
// 24-bit images have no GPU format; a fourth, opaque channel is added
static id<MTLTexture> loadrgb(U fmt,int w,int h,int d,int arr,int mips,TexData*s){if(d>1)return nil;int n=(arr<1?1:arr)*(mips>0?mips:1);NSMutableArray*keep=[NSMutableArray new];TexData*t=calloc(n,sizeof*t);
  for(int i=0;i<n;i++){int l=mips>0?i%mips:0,lw=lvl(w,l),lh=lvl(h,l);if(!s[i].mem)continue;if((int)s[i].pitch<lw*3){free(t);return nil;}NSMutableData*m=[NSMutableData dataWithLength:(Q)lw*lh*4];[keep addObject:m];uint8_t*o=m.mutableBytes;for(int y=0;y<lh;y++){uint8_t*p=s[i].mem+(Q)y*s[i].pitch;for(int x=0;x<lw;x++,o+=4,p+=3){o[0]=p[0];o[1]=p[1];o[2]=p[2];o[3]=255;}}t[i]=(TexData){m.mutableBytes,lw*4,lw*4*lh};}
  id<MTLTexture> x=loadtex(fmt,w,h,d,arr,mips,t);free(t);return x;}
// a new image with its contents; the GPU has not seen it yet, so the bytes can be written directly, from any thread
static id<MTLTexture> loadtex(U fmt,int w,int h,int d,int arr,int mips,TexData*s){
MTLPixelFormat f=fmt<48?dxfmt(R32(img+0x2f718e0+fmt*4)):MTLPixelFormatInvalid;if(f==MTLPixelFormatInvalid||isdepth(f)||w<1||h<1)return nil;if(d<1)d=1;if(arr<1)arr=1;
  int full=maxmips(w,h,d),given=mips>0?mips:1,make=mips==0&&d==1&&!isbc(f)&&full>1;if(given>full)given=full;
  id<MTLTexture> x=datatex(f,d>1?MTLTextureType3D:arr>1?MTLTextureType2DArray:MTLTextureType2D,w,h,d,arr,make?full:given);if(!x)return nil;
  for(int a=0;a<arr;a++)for(int l=0;l<given;l++){TexData*e=s+a*(mips>0?mips:1)+l;if(!e->mem)continue;int lw=lvl(w,l),lh=lvl(h,l),ld=lvl(d,l),rows=nrows(f,lh);Q img1=(Q)e->pitch*rows;
    if((int)e->pitch<rowbytes(f,lw))return nil;[x replaceRegion:MTLRegionMake3D(0,0,0,lw,lh,ld) mipmapLevel:l slice:a withBytes:e->mem bytesPerRow:e->pitch bytesPerImage:d>1?img1:0];}
  if(make){id<MTLCommandBuffer> c=[queue commandBuffer];id<MTLBlitCommandEncoder> e=[c blitCommandEncoder];[e generateMipmapsForTexture:x];[e endEncoding];[c commit];}
  return x;}
static void texput(P o,id<MTLTexture> x){MLOCK();pm_put(&texmap,o,(__bridge P)x);MUNLOCK();}
static P (*o_newtex)(P,U,U,U,U,U,P,Q,Q,Q,Q,P);
static P newtex(P t,U h,U w,U d,U f,U g,P prof,Q a,Q b,Q c,Q e,P old){P o=o_newtex(t,h,w,d,f,g,prof,a,b,c,e,old);if(!o)return o;deadset(o,0);@autoreleasepool{U mips=(U)b;g=srgbfmt(g,prof);
  U g0=g;if(g==10)g=prof&&R32(prof+0xc)>>14&1?12:11;R32(o+0xb8)=g;R32(o+0x90)=mips;MLOCK();pm_put(&arrmap,o,(P)(Q)(f?f:1));pm_del(&texmap,o);NSMapRemove(cpucopy,o);MUNLOCK(); // the Null device forgets the format
  if(a){id<MTLTexture> x=g0==10?loadrgb(g,w,h,d,f,mips,(TexData*)a):loadtex(g,w,h,d,f,mips,(TexData*)a);if(x)texput(o,x);else{note("image contents not used: %ux%ux%u, format %u",w,h,d,g);}}}return o;}
// ---- changes after creation. The CPU side works on a copy; the GPU gets it in order with the frame's other work
static void putbytes(id<MTLTexture> x,int l,int a,MTLRegion r,const void*p,int pitch){MTLPixelFormat f=x.pixelFormat;int rows=nrows(f,(int)r.size.height);Q one=(Q)pitch*rows;id<MTLBuffer> s=[dev newBufferWithBytes:p length:one*r.size.depth options:0];if(!s)return;
  id<MTLBlitCommandEncoder> e=[frame2(x,nil) blitCommandEncoder];[e copyFromBuffer:s sourceOffset:0 sourceBytesPerRow:pitch sourceBytesPerImage:one sourceSize:r.size toTexture:x destinationSlice:a destinationLevel:l destinationOrigin:r.origin];[e endEncoding];}
static NSMutableData*shadowof(P o,int l,MTLPixelFormat f){MLOCK();NSMutableDictionary*m=(__bridge id)NSMapGet(cpucopy,o);if(!m){m=[NSMutableDictionary new];NSMapInsert(cpucopy,o,(__bridge P)m);}NSMutableData*d=m[@(l)];
  if(!d){int w=lvl(R32(o+0x80),l),h=lvl(R32(o+0x84),l),z=lvl(R32(o+0x88),l);d=m[@(l)]=[NSMutableData dataWithLength:(Q)rowbytes(f,w)*nrows(f,h)*z];}MUNLOCK();return d;}
static P lockfill(P o,P r,int l,int*rect,NSMutableData*d,MTLPixelFormat f){int pitch=rowbytes(f,lvl(R32(o+0x80),l));P p=d.mutableBytes;if(rect)p+=(isbc(f)?rect[0]/4:rect[0])*unitbytes(f)+(Q)(isbc(f)?rect[1]/4:rect[1])*pitch;R32(r)=pitch;*(P*)(r+8)=p;R32(r+0x10)=l;return r;}
static P tex_lock(P o,P r,U l,int*rect){memset(r,0,0x50);MTLPixelFormat f=dxfmt(texdx(o));if(f==MTLPixelFormatInvalid){skip("image format %u cannot be opened for writing",R32(o+0xb8));return r;}@autoreleasepool{return lockfill(o,r,l,rect,shadowof(o,l,f),f);}}
static void tex_unlock(P o,P r){@autoreleasepool{id<MTLTexture> x=gettex(o);int l=R32(r+0x10);if(!x||!*(P*)(r+8)||l>=(int)x.mipmapLevelCount||isdepth(x.pixelFormat))return;P pr=*(P*)(o+0xb0);if(pr&&R32(pr+0xc)>>5&1)return; // a system memory image was opened for reading
  NSMutableData*d=shadowof(o,l,x.pixelFormat);int w=lvl((int)x.width,l),h=lvl((int)x.height,l),z=lvl((int)x.depth,l);if(d.length<(Q)rowbytes(x.pixelFormat,w)*nrows(x.pixelFormat,h)*z)return;putbytes(x,l,0,MTLRegionMake3D(0,0,0,w,h,z),d.bytes,rowbytes(x.pixelFormat,w));}}
// reading back waits for the GPU, like Direct3D's Map
static P tex_lockread(P o,P r,U l,int*rect){memset(r,0,0x50);@autoreleasepool{id<MTLTexture> x=gettex(o);if(!x||isdepth(x.pixelFormat)||l>=x.mipmapLevelCount){skip("image cannot be read back, format %u",R32(o+0xb8));return r;}MTLPixelFormat f=x.pixelFormat;int w=lvl((int)x.width,l),h=lvl((int)x.height,l),z=lvl((int)x.depth,l),pitch=rowbytes(f,w);Q one=(Q)pitch*nrows(f,h);
  id<MTLBuffer> b=[dev newBufferWithLength:one*z options:0];id<MTLCommandBuffer> c=frame();fb=nil;id<MTLBlitCommandEncoder> e=[c blitCommandEncoder];[e copyFromTexture:x sourceSlice:0 sourceLevel:l sourceOrigin:MTLOriginMake(0,0,0) sourceSize:MTLSizeMake(w,h,z) toBuffer:b destinationOffset:0 destinationBytesPerRow:pitch destinationBytesPerImage:one];[e endEncoding];[c commit];[c waitUntilCompleted];
  NSMutableData*d=shadowof(o,l,f);memcpy(d.mutableBytes,b.contents,MIN(d.length,b.length));return lockfill(o,r,l,rect,d,f);}}
static Q tex_update(P o,int*rect,P data,U pitch){if(!data)return 0;P pr=*(P*)(o+0xb0);if(pr&&R32(pr+0xc)&(1<<5|1<<7|1<<8|1<<16))return 0;@autoreleasepool{id<MTLTexture> x=gettex(o);if(!x||isdepth(x.pixelFormat))return 0;int X=rect[0],Y=rect[1],w=rect[2],h=rect[3];if(w<1||h<1)return 1;
  if(X<0||Y<0||X+w>(int)x.width||Y+h>(int)x.height||(int)pitch<rowbytes(x.pixelFormat,w)){skip("image change outside its bounds");return 0;}putbytes(x,0,0,MTLRegionMake2D(X,Y,w,h),data,pitch);return 1;}}
// ---- cube images: from one file with six faces, from six images, or empty for drawing into
static void cube_file(P o,P dds){@autoreleasepool{int w=R32(dds+8),h=R32(dds+4),m=R32(dds+0x14);U fmt=R32(dds+0x1c);MTLPixelFormat f=fmt<48?dxfmt(R32(img+0x2f718e0+fmt*4)):0;P*face=*(P**)(dds+0x70);if(m<1)m=1;if(m>maxmips(w,w,1))m=maxmips(w,w,1);
  if(!f||w<1||w!=h||!face){note("cube image not used: %dx%d, format %u",w,h,fmt);return;}id<MTLTexture> x=datatex(f,MTLTextureTypeCube,w,w,1,1,m);if(!x)return;
  for(int i=0;i<6;i++){if(!face[i])continue;P*lv=*(P**)face[i];for(int l=0;l<m;l++){int s=lvl(w,l),pitch=((U(*)(P,U))(img+0x253358))(dds,l);if(pitch<rowbytes(f,s)){note("cube image row size %d too small",pitch);return;}[x replaceRegion:MTLRegionMake2D(0,0,s,s) mipmapLevel:l slice:i withBytes:lv[l] bytesPerRow:pitch bytesPerImage:0];}}
  texput(o,x);}}
static void cube_six(P o,P*t){if(!t)return;@autoreleasepool{id<MTLTexture> a=gettex(t[0]);if(!a||a.width!=a.height){note("cube image from six images not used");return;}int m=(int)a.mipmapLevelCount;id<MTLTexture> x=datatex(a.pixelFormat,MTLTextureTypeCube,(int)a.width,(int)a.width,1,1,m);if(!x)return;id<MTLBlitCommandEncoder> e=[frame() blitCommandEncoder];
  for(int i=0;i<6;i++){id<MTLTexture> s=gettex(t[i]);if(s&&s.pixelFormat==a.pixelFormat&&s.width==a.width&&s.height==a.width&&(int)s.mipmapLevelCount==m)[e copyFromTexture:s sourceSlice:0 sourceLevel:0 toTexture:x destinationSlice:i destinationLevel:0 sliceCount:1 levelCount:m];else skip("cube face %d differs from the first",i);}[e endEncoding];texput(o,x);}}
static void cube_empty(P o,U size,U fmt,U mips){@autoreleasepool{MTLPixelFormat f=fmt<48?dxfmt(R32(img+0x2f718e0+fmt*4)):0;if(!f||!size)return;id<MTLTexture> x=mkmips(f,MTLTextureTypeCube,size,size,1,1,mips);if(x){texput(o,x);MLOCK();NSMapInsert(cubefmts,o,(P)(Q)(fmt+1));MUNLOCK();}}}
// one mip of a cube image as an output for compute; the object is the engine's plain wrapper with its Direct3D pointer left empty
#define CUBEUAV 0x20cc390
static NSMapTable*cubeouts; static P cube_out(P o,U mip){@autoreleasepool{id<MTLTexture> x=gettex(o);if(!x||x.textureType!=MTLTextureTypeCube||mip>=x.mipmapLevelCount||!(x.usage&MTLTextureUsageShaderWrite)){skip("cube output for mip %u not available",mip);return 0;}
  MLOCK();NSMutableArray*a=(__bridge id)NSMapGet(cubeouts,o);if(!a){a=[NSMutableArray new];NSMapInsert(cubeouts,o,(__bridge P)a);}while(a.count<=mip)[a addObject:@0];P u=(P)[a[mip] unsignedLongLongValue];MUNLOCK();
  if(!u){u=((P(*)(Q))(img+0xe40100))(0x38);memset(u,0,0x38);((void(*)(P))(img+0xe2c988))(u);*(P*)u=img+CUBEUAV;MLOCK();a[mip]=@((Q)u);MUNLOCK();}
  texput(u,[x newTextureViewWithPixelFormat:x.pixelFormat textureType:MTLTextureType2DArray levels:NSMakeRange(mip,1) slices:NSMakeRange(0,6)]);return u;}}
static U cubefmt(P o){MLOCK();U f=(U)(Q)NSMapGet(cubefmts,o);MUNLOCK();return f?f-1:0xb;}
static U cube_size(P o){id<MTLTexture> x=gettex(o);return x?(U)x.width:0;}
static P (*o_texdel)(P,U),(*o_cubedel)(P,U);
static void texforget(P o){MLOCK();NSArray*a=(__bridge id)NSMapGet(cubeouts,o);for(NSNumber*n in a)if(n.unsignedLongLongValue)pm_del(&texmap,(P)n.unsignedLongLongValue);NSMapRemove(cubeouts,o);pm_del(&texmap,o);pm_del(&arrmap,o);NSMapRemove(cpucopy,o);MUNLOCK();}
static P texdel(P o,U f){deadset(o,1);texforget(o);return o_texdel(o,f);}
static P cubedel(P o,U f){texforget(o);return o_cubedel(o,f);}
static void tex_install(void){cubefmts=NSCreateMapTable(NSNonOwnedPointerMapKeyCallBacks,NSIntegerMapValueCallBacks,16);cpucopy=[[NSMapTable alloc] initWithKeyOptions:NSPointerFunctionsOpaqueMemory|NSPointerFunctionsOpaquePersonality valueOptions:NSPointerFunctionsStrongMemory capacity:64];cubeouts=[[NSMapTable alloc] initWithKeyOptions:NSPointerFunctionsOpaqueMemory|NSPointerFunctionsOpaquePersonality valueOptions:NSPointerFunctionsStrongMemory capacity:16];
  o_newtex=(void*)SLOT(NULLDEV,19);SLOT(NULLDEV,19)=(P)newtex;o_texdel=(P(*)(P,U))SLOT(NULLTEX,0);SLOT(NULLTEX,0)=(P)texdel;SLOT(NULLTEX,16)=(P)tex_lock;SLOT(NULLTEX,17)=(P)tex_lockread;SLOT(NULLTEX,18)=(P)tex_unlock;SLOT(NULLTEX,19)=(P)tex_update;
  o_cubedel=(P(*)(P,U))SLOT(NULLCUBE,0);SLOT(NULLCUBE,0)=(P)cubedel;SLOT(NULLCUBE,13)=(P)cube_file;SLOT(NULLCUBE,14)=(P)cube_six;SLOT(NULLCUBE,15)=(P)cube_empty;SLOT(NULLCUBE,16)=(P)cube_size;SLOT(NULLCUBE,17)=(P)cubefmt;SLOT(NULLCUBE,19)=(P)cube_out;}
