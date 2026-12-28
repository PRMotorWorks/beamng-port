// ---- the display and the three window modes of the game's settings
// Window: a normal Mac window, picture size = window size. Fullscreen: the window covers the display, the picture has the size chosen in the settings and is scaled up by
// Apple's MetalFX. Borderless: the same with the display's own size. The menus are laid out in picture sizes but always drawn at the display's full sharpness.
#import <MetalFX/MetalFX.h>
#import <MetalPerformanceShaders/MetalPerformanceShaders.h>
static struct{int w,h,pw,ph,hz,wx,wy,wr,wb,n;struct{int w,h,hz;}m[64];}DSP;
static void dsp_read(void){CGDirectDisplayID d=CGMainDisplayID();CGRect b=CGDisplayBounds(d);CGDisplayModeRef m=CGDisplayCopyDisplayMode(d);DSP.w=b.size.width?:1920;DSP.h=b.size.height?:1080;DSP.pw=DSP.w;DSP.ph=DSP.h;DSP.hz=60;
  if(m){DSP.pw=(int)CGDisplayModeGetPixelWidth(m);DSP.ph=(int)CGDisplayModeGetPixelHeight(m);double r=CGDisplayModeGetRefreshRate(m);if(r>=1)DSP.hz=(int)(r+.5);CGDisplayModeRelease(m);}
  if(!DSP.wr||pthread_main_np()){NSScreen*s=NSScreen.screens.firstObject;NSRect v=s.visibleFrame;if(s){double bar=[NSWindow frameRectForContentRect:NSMakeRect(0,0,100,100) styleMask:NSWindowStyleMaskTitled].size.height-100;DSP.wx=v.origin.x;DSP.wy=DSP.h-NSMaxY(v)+bar;DSP.wr=NSMaxX(v);DSP.wb=DSP.h-v.origin.y;}else{DSP.wr=DSP.w;DSP.wb=DSP.h;}}
  static const int S[][2]={{1024,768},{1280,720},{1280,800},{1366,768},{1440,900},{1600,900},{1680,1050},{1920,1080},{1920,1200},{2560,1080},{2560,1440},{2560,1600},{3440,1440},{3840,2160},{5120,2880}};int n=0;
  for(int i=0;i<(int)(sizeof S/sizeof*S)+2;i++){int w=i<2?(i?DSP.pw:DSP.w):S[i-2][0],h=i<2?(i?DSP.ph:DSP.h):S[i-2][1],dup=0;if(w>DSP.pw||h>DSP.ph)continue;for(int k=0;k<n;k++)dup|=DSP.m[k].w==w&&DSP.m[k].h==h;if(dup)continue;
    DSP.m[n].w=w;DSP.m[n].h=h;DSP.m[n++].hz=MIN(60,DSP.hz);if(DSP.hz>61){DSP.m[n].w=w;DSP.m[n].h=h;DSP.m[n++].hz=DSP.hz;}}
  DSP.n=n;}
int dsp_mode(U i,int*o){if(!i||!DSP.n)dsp_read();if(i>=0xfffffffe){o[0]=DSP.w;o[1]=DSP.h;o[2]=DSP.hz;return 1;}if((int)i>=DSP.n)return 0;o[0]=DSP.m[i].w;o[1]=DSP.m[i].h;o[2]=DSP.m[i].hz;return 1;}
void dsp_rect(int work,int*r){if(!DSP.n)dsp_read();r[0]=work?DSP.wx:0;r[1]=work?DSP.wy:0;r[2]=work?DSP.wr:DSP.w;r[3]=work?DSP.wb:DSP.h;}
static int cover,quiet,leaving,wantw,wanth,normr[4]; static NSView*stage; static NSRect normf;
@interface GWin:NSWindow @end
@implementation GWin -(BOOL)canBecomeKeyWindow{return YES;} -(BOOL)canBecomeMainWindow{return YES;} -(NSRect)constrainFrameRect:(NSRect)r toScreen:(NSScreen*)s{return cover?r:[super constrainFrameRect:r toScreen:s];} @end
#define MASK (NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable|NSWindowStyleMaskResizable)
static int ownspace(NSWindow*s){return (s.styleMask&NSWindowStyleMaskFullScreen)!=0;} // the Mac's own full screen (green button)
static void ui_zoom(double z);
// the picture's place inside the window: all of it, or centred with black bars when the shapes differ; clear of a camera notch
static void lay(WIN*w){NSWindow*s=(__bridge NSWindow*)w->ns;if(!s||!stage||w->w<1||w->h<1)return;NSRect r=s.contentView.bounds;if(cover||ownspace(s)){if(cover&&!ownspace(s))r.size.height-=s.screen.safeAreaInsets.top;double k=MIN(r.size.width/w->w,r.size.height/w->h),a=round(w->w*k),b=round(w->h*k);if(r.size.width-a<4)a=r.size.width;if(r.size.height-b<4)b=r.size.height;r=NSMakeRect(floor(r.origin.x+(r.size.width-a)/2),floor(r.origin.y+(r.size.height-b)/2),a,b);}
  CGFloat q=s.backingScaleFactor;[CATransaction begin];[CATransaction setDisableActions:YES];stage.frame=r;layer.contentsScale=q;layer.drawableSize=CGSizeMake(MAX(1,r.size.width*q),MAX(1,r.size.height*q));[CATransaction commit];ui_zoom(r.size.width/(w->w+.01));}
static void bars(void){if(!getenv("BNG_BACK"))NSApp.presentationOptions=cover?NSApplicationPresentationHideDock|NSApplicationPresentationHideMenuBar:NSApplicationPresentationDefault;}
static void covernow(NSWindow*s){NSResponder*f=s.firstResponder;quiet++;if(cover){s.styleMask=NSWindowStyleMaskBorderless;[s setFrame:(s.screen?:NSScreen.mainScreen).frame display:YES];}else{s.styleMask=MASK;s.title=@(mainwin->title)?:@"";[s setFrame:normf display:YES];}quiet--;if(f&&f!=s)[s makeFirstResponder:f];bars();}
static void setcover(WIN*w,int on){if(!w->ns||on==cover||!pthread_main_np())return;NSWindow*s=(__bridge NSWindow*)w->ns;note("display: %s",on?"covering the screen":"window");if(on){normf=s.frame;int n[4]={w->x,w->y,w->w,w->h};memcpy(normr,n,16);}cover=on;
  if(ownspace(s)){if(!on){leaving=1;[s toggleFullScreen:nil];}return;}covernow(s);lay(w);}
static void place(WIN*w){if(!w->ns)return;NSWindow*s=(__bridge NSWindow*)w->ns;wantw=w->w;wanth=w->h;if(!cover&&!ownspace(s))[s setContentSize:NSMakeSize(w->w,w->h)];lay(w);}
static double topy(void){return CGDisplayBounds(CGMainDisplayID()).size.height;}
static void moveto(WIN*w){NSWindow*s=(__bridge NSWindow*)w->ns;if(!s||cover||ownspace(s))return;NSRect c=[s contentRectForFrameRect:s.frame];c.origin=NSMakePoint(w->x,topy()-w->y-c.size.height);NSRect f=[s frameRectForContentRect:c];int on=0;for(NSScreen*q in NSScreen.screens)on|=NSIntersectionRect(q.visibleFrame,f).size.width>80&&NSMaxY(f)<=NSMaxY(q.frame)&&NSMaxY(f)>q.visibleFrame.origin.y+60;if(on)[s setFrameOrigin:f.origin];else[s center];}
static void where(WIN*w){NSWindow*s=(__bridge NSWindow*)w->ns;if(!s||cover||ownspace(s))return;NSRect c=[s contentRectForFrameRect:s.frame];w->x=c.origin.x;w->y=topy()-NSMaxY(c);}
// ---- the finished picture onto the screen
static void toscreen(id<MTLCommandBuffer> b,id<MTLTexture> a,id<MTLTexture> d){if(a.width==d.width&&a.height==d.height){id<MTLBlitCommandEncoder> e=[b blitCommandEncoder];[e copyFromTexture:a toTexture:d];[e endEncoding];return;}
  static id<MTLFXSpatialScaler> x;static id<MTLTexture> mid;static NSUInteger k[4];static MPSImageBilinearScale*p;NSUInteger q[4]={a.width,a.height,d.width,d.height};
  if(memcmp(k,q,sizeof k)){memcpy(k,q,sizeof k);x=nil;mid=nil;if(d.width>=a.width&&d.height>=a.height&&[MTLFXSpatialScalerDescriptor supportsDevice:dev]){MTLFXSpatialScalerDescriptor*s=[MTLFXSpatialScalerDescriptor new];s.inputWidth=a.width;s.inputHeight=a.height;s.outputWidth=d.width;s.outputHeight=d.height;s.colorTextureFormat=a.pixelFormat;s.outputTextureFormat=d.pixelFormat;s.colorProcessingMode=MTLFXSpatialScalerColorProcessingModePerceptual;x=[s newSpatialScalerWithDevice:dev];
      if(x&&((d.usage&x.outputTextureUsage)!=x.outputTextureUsage||d.storageMode!=MTLStorageModePrivate)){MTLTextureDescriptor*t=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:d.pixelFormat width:d.width height:d.height mipmapped:NO];t.usage=x.outputTextureUsage;t.storageMode=MTLStorageModePrivate;mid=[dev newTextureWithDescriptor:t];}}
    note("display: picture %lux%lu shown at %lux%lu by %s%s",a.width,a.height,d.width,d.height,x?"MetalFX":"plain scaling",mid?" (own target)":"");}
  if(x){x.colorTexture=a;x.outputTexture=mid?:d;[x encodeToCommandBuffer:b];if(mid){id<MTLBlitCommandEncoder> e=[b blitCommandEncoder];[e copyFromTexture:mid toTexture:d];[e endEncoding];}return;}
  if(!p)p=[[MPSImageBilinearScale alloc]initWithDevice:dev];[p encodeToCommandBuffer:b sourceTexture:a destinationTexture:d];}
// most frames per second: BNG_FPS if given (0 = no limit), else the refresh rate chosen in the game's settings, 60 in a window
static double fpscap(void){static double f=-1;static int k;if(!k++){const char*e=getenv("BNG_FPS");if(e)f=atof(e);}if(f>=0)return f;P u=mainwin?(P)mainwin->user:0;if(u&&*(P*)u==img+0x20d1f10&&R32(u+0x264)!=1){int h=R32(u+0x25c);if(h>=30&&h<=500)return h;}return 60;}
// The engine's record of the display (0x90 bytes: name at +0x30, list of 28-byte modes at +0x50, monitor at +0x70). Its Null device leaves the name empty and lists one 1280x720 mode,
// so the settings page had nothing to choose from and "Fullscreen" fell back to a window.
static void adapters(void){P*v=(P*)(img+0x2a7cc30);dsp_read();for(uint8_t**a=v[0];a&&(P)a<v[1];a++){uint8_t*r=*a;if(R64(r+0x78)!=4||R64(r+0x58)==R64(r+0x50))continue;
  uint8_t t[28];memcpy(t,*(P*)(r+0x50),28);uint8_t*l=((P(*)(Q))(img+0xe40100))(DSP.n*28);for(int i=0;i<DSP.n;i++){memcpy(l+i*28,t,28);R32(l+i*28)=DSP.m[i].w;R32(l+i*28+4)=DSP.m[i].h;R32(l+i*28+12)=DSP.m[i].hz;}
  *(P*)(r+0x50)=l;R64(r+0x58)=R64(r+0x60)=(Q)(l+DSP.n*28);if(!R64(r+0x40)){memcpy(r+0x30,"\\\\.\\DISPLAY1",13);R64(r+0x40)=12;}if(!R64(r+0x70))R64(r+0x70)=0x10080;note("display: %dx%d (%dx%d pixels) at %d Hz, %d modes offered",DSP.w,DSP.h,DSP.pw,DSP.ph,DSP.hz,DSP.n);}}
// The engine asks the device which mode it will really get {w,h,bits,Hz,flags,mode 1 window 2 fullscreen 3 borderless,aa}. The Null device knows no fullscreen and answered "window".
static int*dv_mode(P t,int*o,const int*in){int m[7];memcpy(m,in,28);if(!DSP.n)dsp_read();int all=m[5]==3||m[0]<640||m[1]<480||(m[5]==2&&(m[0]>DSP.pw||m[1]>DSP.ph));if(all){m[0]=DSP.w;m[1]=DSP.h;}if(m[3]<30||m[3]>DSP.hz)m[3]=MIN(60,DSP.hz);memcpy(o,m,28);return o;}
