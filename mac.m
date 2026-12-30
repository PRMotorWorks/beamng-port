#include <mach/mach.h>
// Native Mac window and Metal graphics device for BeamNG. No Wine, Direct3D or Vulkan involved.
// The device starts as the engine's own do-nothing backend; functions are replaced here one at a time.
#import <objc/message.h>
#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <QuartzCore/CATransaction.h>
#include <pthread.h>
#include "port.h"
#include "shader.h"
typedef Q (*WNDPROC)(P,U,Q,Q);
typedef struct{W name[128];WNDPROC proc;uint8_t raw[80];}CLS; static CLS cls[32]; static int ncls;
typedef struct WIN{WNDPROC proc;CLS*c;Q longs[8];Q user;U style,ex;int x,y,w,h,shown,dead;void*ns;char title[256];}WIN;
static WIN*mainwin; static CAMetalLayer*layer; static id<MTLDevice> dev; static id<MTLCommandQueue> queue;
// ---- messages
typedef struct{P hwnd;U msg,p0;Q w,l;U time;int x,y,p1;}MSG_; typedef struct N{struct N*nx;MSG_ m;}N; static N*qh,**qt=&qh; static pthread_mutex_t qm=PTHREAD_MUTEX_INITIALIZER;
static U PostMessageW_(P h,U m,Q w,Q l){N*n=calloc(1,sizeof*n);n->m=(MSG_){.hwnd=h,.msg=m,.w=w,.l=l,.time=(U)([NSDate timeIntervalSinceReferenceDate]*1000)};pthread_mutex_lock(&qm);*qt=n;qt=&n->nx;pthread_mutex_unlock(&qm);return 1;}
static Q wsend(WIN*w,U m,Q a,Q b){return w&&!w->dead&&w->proc?w->proc(w,m,a,b):0;} // as on Windows, a destroyed window answers nothing: the game handles messages later and asks for the window's object, which it has freed by then
static void keysup(void);
static int uityping; static volatile int paintq;
#include "display.inc"
@interface WD:NSObject<NSWindowDelegate,NSApplicationDelegate>@property WIN*w;@end
@implementation WD
-(void)windowDidResignKey:(NSNotification*)n{keysup();}
-(BOOL)windowShouldClose:(id)s{PostMessageW_(self.w,0x10,0,0);return NO;}
// Cmd+Q, the menu and Quit in the Dock go through the engine's own shutdown too; it ends the process when it is done
-(NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)a{PostMessageW_(self.w,0x10,0,0);return NSTerminateCancel;}
-(void)windowDidResize:(NSNotification*)n{NSWindow*s=n.object;WIN*w=self.w;if(quiet||cover||leaving){lay(w);return;}NSSize z=s.contentView.bounds.size;w->w=z.width;w->h=z.height;lay(w);where(w);PostMessageW_(w,5,0,(Q)w->w|(Q)w->h<<16);if(!paintq){paintq=1;PostMessageW_(w,15,0,0);}} // as on Windows a repaint follows: the game takes over its new screen size there
-(void)windowDidMove:(NSNotification*)n{if(!quiet)where(self.w);}
-(void)windowDidChangeBackingProperties:(NSNotification*)n{lay(self.w);}
-(void)windowDidExitFullScreen:(NSNotification*)n{NSWindow*s=n.object;if(cover){covernow(s);lay(self.w);}else if(leaving){leaving=0;self.w->w=wantw;self.w->h=wanth;[s setContentSize:NSMakeSize(wantw,wanth)];lay(self.w);}}
-(void)applicationDidChangeScreenParameters:(NSNotification*)n{adapters();if(cover&&mainwin&&mainwin->ns){NSWindow*s=(__bridge NSWindow*)mainwin->ns;[s setFrame:(s.screen?:NSScreen.mainScreen).frame display:YES];lay(mainwin);}}
@end
static WD*wd;
#include "input.inc"
#include "ui.inc"
#include "pad.inc"
static int inpump; static void pump(void){inpump++;@autoreleasepool{NSEvent*e;while((e=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES])){if(!input(e))[NSApp sendEvent:e];}}inpump--;}
static U PeekMessageW_(MSG_*o,P h,U lo,U hi,U rm){if(pthread_main_np())pump();pthread_mutex_lock(&qm);N**p=&qh;while(*p&&((h&&(*p)->m.hwnd!=h)||((lo|hi)&&((*p)->m.msg<lo||(*p)->m.msg>hi))))p=&(*p)->nx;N*n=*p;if(n){*o=n->m;if(rm&1){*p=n->nx;if(!n->nx)qt=p;free(n);}}pthread_mutex_unlock(&qm);return n!=0;}
static Q DispatchMessageW_(MSG_*m){if(m->msg==15)paintq=0;return wsend(m->hwnd,m->msg,m->w,m->l);}
// ---- windows
static int weq(const W*a,const W*b){while(*a&&*a==*b)a++,b++;return *a==*b;}
static NSString*ns(const W*s){size_t n=0;while(s&&s[n])n++;return [NSString stringWithCharacters:s length:n];}
static CLS*find(const W*n){for(int i=0;i<ncls;i++)if((Q)n<65536?(Q)n==0xc000u+i:weq(cls[i].name,n))return cls+i;return 0;}
static U RegisterClassExW_(uint8_t*c){if(ncls==32)return 0;CLS*k=cls+ncls;memcpy(k->raw,c,80);k->proc=*(WNDPROC*)(c+8);const W*n=*(W**)(c+64);for(int i=0;i<127&&n[i];i++)k->name[i]=n[i];return 0xc000+ncls++;}
static U GetClassInfoExW_(P i,const W*n,uint8_t*o){CLS*k=find(n);if(!k)return 0;memcpy(o,k->raw,80);return 1;}
static P CreateWindowExW_(U ex,const W*cn,const W*t,U st,int x,int y,int w,int h,P par,P menu,P inst,P param){
  CLS*c=find(cn);if(!c){note("CreateWindow: unknown class");return 0;}WIN*v=calloc(1,sizeof*v);v->c=c;v->proc=c->proc;v->style=st;v->ex=ex;v->x=x==(int)0x80000000?100:x;v->y=y==(int)0x80000000?100:y;v->w=w<=0?1280:w;v->h=h<=0?720:h;
  snprintf(v->title,256,"%s",ns(t).UTF8String);int real=pthread_main_np()&&!mainwin&&par!=(P)-3&&v->w>=64&&v->h>=64;note("CreateWindow \"%s\" %dx%d at %d,%d%s",v->title,v->w,v->h,v->x,v->y,real?"":" (no Mac window)");
  if(real){[NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];[NSApp finishLaunching];
    NSWindow*s=[[GWin alloc]initWithContentRect:NSMakeRect(0,0,v->w,v->h) styleMask:MASK backing:NSBackingStoreBuffered defer:NO];s.releasedWhenClosed=NO;
    if(!dev){dev=MTLCreateSystemDefaultDevice();queue=[dev newCommandQueue];}layer=[CAMetalLayer layer];layer.device=dev;layer.pixelFormat=MTLPixelFormatBGRA8Unorm;layer.framebufferOnly=NO;layer.drawableSize=CGSizeMake(v->w,v->h);s.backgroundColor=NSColor.blackColor;s.contentView.wantsLayer=YES;stage=[[NSView alloc]initWithFrame:s.contentView.bounds];stage.layer=layer;stage.wantsLayer=YES;[s.contentView addSubview:stage];
    s.acceptsMouseMovedEvents=YES;s.title=ns(t);wd=[WD new];wd.w=v;s.delegate=wd;NSApp.delegate=wd;[s center];
    NSMenu*bar=[NSMenu new],*m=[NSMenu new];NSMenuItem*it=[NSMenuItem new];[m addItemWithTitle:@"Quit BeamNG.drive" action:@selector(terminate:) keyEquivalent:@"q"];it.submenu=m;[bar addItem:it];NSApp.mainMenu=bar;v->ns=(void*)CFBridgingRetain(s);mainwin=v;where(v);lay(v);adapters();}
  Q cs[10]={(Q)param,(Q)inst,(Q)menu,(Q)par,(U)v->h|(Q)(U)v->w<<32,(U)v->y|(Q)(U)v->x<<32,st,(Q)t,(Q)cn,ex};
  if(!wsend(v,0x81,0,(Q)cs)){note("window refused WM_NCCREATE");return 0;}if((int)wsend(v,1,0,(Q)cs)==-1){note("window refused WM_CREATE");return 0;}wsend(v,5,0,(Q)v->w|(Q)v->h<<16);return v;}
static U ShowWindow_(WIN*w,int c){if(!w)return 0;note("ShowWindow(%d) from image+0x%llx",c,(Q)__builtin_return_address(0)-(Q)img);int was=w->shown;w->shown=c!=0;if(w->ns){NSWindow*s=(__bridge NSWindow*)w->ns;if(c&&getenv("BNG_BACK"))[s orderBack:nil];else if(c){[s makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];}else[s orderOut:nil];}if(was!=w->shown){wsend(w,0x18,c!=0,0);if(c){wsend(w,6,1,0);wsend(w,7,0,0);}}return was;}
static U SetWindowPos_(WIN*w,P a,int x,int y,int cx,int cy,U f){if(!w)return 0;int mv=0;if(!(f&2)&&(x!=w->x||y!=w->y)){w->x=x;w->y=y;mv=1;}int ch=!(f&1)&&(cx!=w->w||cy!=w->h)&&cx>0&&cy>0;if(ch){w->w=cx;w->h=cy;quiet++;place(w);if(mv)moveto(w);quiet--;mv=0;where(w);if(!cover&&w->ns&&!leaving&&!ownspace((__bridge NSWindow*)w->ns)){NSSize z=((__bridge NSWindow*)w->ns).contentView.bounds.size;w->w=z.width;w->h=z.height;lay(w);}wsend(w,5,0,(Q)w->w|(Q)w->h<<16);}if(mv){quiet++;moveto(w);quiet--;where(w);}if(f&0x40)ShowWindow_(w,5);return 1;}
static U MoveWindow_(WIN*w,int x,int y,int cx,int cy,U r){return SetWindowPos_(w,0,x,y,cx,cy,0);}
static U DestroyWindow_(WIN*w){if(!w||w->dead)return 0;wsend(w,2,0,0);w->dead=1;if(w->ns)[(__bridge NSWindow*)w->ns orderOut:nil];return 1;}
static U IsWindow_(WIN*w){return w&&!w->dead;} static U IsWindowVisible_(WIN*w){return w&&w->shown;}
static U GetClientRect_(WIN*w,int*r){r[0]=r[1]=0;r[2]=w?w->w:1920;r[3]=w?w->h:1080;return 1;} static U GetWindowRect_(WIN*w,int*r){r[0]=w?w->x:0;r[1]=w?w->y:0;r[2]=r[0]+(w?w->w:1920);r[3]=r[1]+(w?w->h:1080);return 1;}
static U ClientToScreen_(WIN*w,int*p){if(!w)return 0;p[0]+=w->x;p[1]+=w->y;return 1;} static U ScreenToClient_(WIN*w,int*p){if(!w)return 0;p[0]-=w->x;p[1]-=w->y;return 1;}
static Q GetWindowLongPtrW_(WIN*w,int i){if(!w)return 0;if(w->dead){if(i==-21&&w->user){w->user=0;note("asked for a destroyed window");}return 0;}return i==-21?w->user:i==-16?w->style:i==-20?w->ex:i==-4?(Q)w->proc:i>=0&&i<64?w->longs[i/8]:0;}
static Q SetWindowLongPtrW_(WIN*w,int i,Q v){if(!w||w->dead)return 0;Q o=GetWindowLongPtrW_(w,i);if(i==-21)w->user=v;else if(i==-16){w->style=v;if(w==mainwin)setcover(w,!((U)v&0xc00000));}else if(i==-20)w->ex=v;else if(i==-4)w->proc=(WNDPROC)v;else if(i>=0&&i<64)w->longs[i/8]=v;return o;}
static Q DefWindowProcW_(WIN*w,U m,Q a,Q b){if(!w)return 0;if(m==0x81)return 1;if(m==0x10)DestroyWindow_(w);return 0;}
static U SetWindowTextW_(WIN*w,const W*t){if(!w)return 0;snprintf(w->title,256,"%s",ns(t).UTF8String);if(w->ns&&pthread_main_np())((__bridge NSWindow*)w->ns).title=ns(t);return 1;}
static U SetWindowTextA_(WIN*w,const char*t){if(!w)return 0;snprintf(w->title,256,"%s",t);if(w->ns&&pthread_main_np())((__bridge NSWindow*)w->ns).title=@(t)?:@"";return 1;} static int GetWindowTextA_(WIN*w,char*o,int n){if(!w)return 0;return snprintf(o,n,"%s",w->title);}
static U GetWindowPlacement_(WIN*w,U*p){if(!w)return 0;memset(p,0,44);p[0]=44;p[2]=w->shown?1:0;int n[4]={w->x,w->y,w->w,w->h},*r=cover&&w==mainwin?normr:n;p[7]=r[0];p[8]=r[1];p[9]=r[0]+r[2];p[10]=r[1]+r[3];return 1;}
static U SetWindowPlacement_(WIN*w,U*p){if(!w)return 0;int*r=(int*)p+7;note("SetWindowPlacement show=%u rect=%d,%d-%d,%d",p[2],r[0],r[1],r[2],r[3]);if(r[2]>r[0]&&r[3]>r[1])SetWindowPos_(w,0,r[0],r[1],r[2]-r[0],r[3]-r[1],0);ShowWindow_(w,p[2]);return 1;}
static int curcount; // Windows keeps a counter: the pointer shows while it is 0 or more
static int ShowCursor_(int on){int was=curcount>=0;curcount+=on?1:-1;int is=curcount>=0;if(was!=is){void(^b)(void)=^{if(is)[NSCursor unhide];else [NSCursor hide];};if(NSThread.isMainThread)b();else dispatch_async(dispatch_get_main_queue(),b);}return curcount;}
static U GetCursorInfo_(U*c){c[1]=curcount>=0;*(P*)(c+2)=(P)1;return GetCursorPos_((int*)c+4);}
static P self1(P w){return w;} static P getmain(void){return mainwin;} static U yes(void){return 1;} static U no(void){return 0;}
static U GetWindowThreadProcessId_(WIN*w,U*p){if(p)*p=getpid();return R64(teb()+0x48);} static U SetRect_(int*r,int a,int b,int c,int d){r[0]=a;r[1]=b;r[2]=c;r[3]=d;return 1;}
static U EnumDisplayDevicesW_(const W*n,U i,uint8_t*d,U f){if(i)return 0;const char*s="\\\\.\\DISPLAY1",*g="Apple GPU";for(int k=0;;k++){((W*)(d+4))[k]=s[k];if(!s[k])break;}for(int k=0;;k++){((W*)(d+68))[k]=g[k];if(!g[k])break;}R32(d+324)=5;return 1;}
static P ShellExecuteW_(P h,const W*v,const W*f,const W*a,const W*d,int s){note("refused to open: %s",ns(f).UTF8String);return (P)5;}
// ---- Metal device
#define NULLDEV 0x1c8e750
#define NULLWT  0x1c8e678
#define NULLCB  0x1c8ea00
#define NULLSH  0x1c8efe0
#define SLOT(t,i) (((P*)(img+(t)))[i])
#include "pmap.inc"
static U (*orig_shinit)(P); static NSLock*shlock; static PM shaders; static U shgen; // engine shader object -> its compiled stages
typedef struct{uint8_t valid,reg;U stages;P name;U a,b;Q bits;}HANDLE; // the engine's name handle, 0x20 bytes
typedef struct{ShOut*v,*p,*c;struct{P name;HANDLE*h;}hd[64];int nhd;}SHADER;
// The engine finds textures by name ("prePassBuffer", declared in HLSL as "prePassBufferTex"). Same rule as the Direct3D version: name+Tex first, then the name itself.
static P (*o_shname)(P,P*); static P sh_handle(P t,P*name){[shlock lock];SHADER*s=(void*)pm_get(&shaders,t);HANDLE*h=0;const char*n=name?*(const char**)name:0;
  if(s&&n){for(int i=0;i<s->nhd;i++)if(s->hd[i].name==(P)n)h=s->hd[i].h;
    if(!h){char w[80];const char*m=n[0]=='$'?n+1:n;U st=0;int reg=-1;for(int k=0;k<2&&reg<0;k++){snprintf(w,80,k?"%s":"%sTex",m);for(int j=0;j<3;j++){ShOut*o=j==0?s->v:j==1?s->p:s->c;if(o)for(int i=0;i<o->ntex;i++)if(o->tex[i].count==1&&!strcmp(o->texname[i],w)){reg=o->tex[i].reg;st|=j==1?2:1;}}}
      if(reg>=0&&s->nhd<64){h=calloc(1,sizeof*h);h->valid=1;h->reg=reg;h->stages=st;s->hd[s->nhd].name=(P)n;s->hd[s->nhd++].h=h;}}}
  [shlock unlock];return h?(P)h:o_shname(t,name);}
static U sh_init(P t){sh_ndone=0;U r=orig_shinit(t);SHADER*s=calloc(1,sizeof*s);for(int i=0;i<sh_ndone;i++){ShOut*o=sh_done[i];if(o->stage=='v')s->v=o;else if(o->stage=='p')s->p=o;else s->c=o;}
  [shlock lock];pm_put(&shaders,t,s);__atomic_add_fetch(&shgen,1,__ATOMIC_RELEASE);[shlock unlock];return r;}
static U dv_type(P t){return 4;} // Metal; 3 would make the engine keep its window hidden
static void dv_ready(P t,U on){R8(t+0x80)=on&1;note("engine set drawing %s",on&1?"on":"off");} // the Null device ignores this and stays off, so the canvas never draws
static int npresent,frames,cleared;
static int*wt_size(P t,int*o){o[0]=mainwin?mainwin->w:1;o[1]=mainwin?mainwin->h:1;return o;}
static void wt_activate(P t){}
static P cur_sh;
static void cb_pipeline(P t,P p){P*v=*(P**)t;((void(*)(P,P))v[2])(t,*(P*)(p+0x38));if(*(P*)(p+0x40))((void(*)(P,P))v[9])(t,*(P*)(p+0x40));}
static void cb_shader(P t,P sh){cur_sh=sh;}
#include "draw.inc"
#include "gauge.inc"
static void cb_clear(P t,U flags,U rgba,U stencil,float z){
  if(flags&6)@autoreleasepool{clear_depth(t,flags,z,stencil);}
  if(!(flags&1))return;
  P rt=((P(*)(P))(*(P**)t)[20])(t);                       // the engine's own "current render target"
  if(!rt||*(P*)rt!=(P)(img+NULLWT)){@autoreleasepool{int w;id<MTLTexture> x=target(t,&w);U q=(rgba>>16&255)|(rgba&0xff00)|(rgba&255)<<16|(rgba&0xff000000);RT*rr=rt&&VT(rt,NULLRT)?(void*)pm_get(&rtmap,rt):0; // every attached color image is cleared, as in the Direct3D version
    if(rr){for(int i=0;i<8;i++)if(rr->o[i+1]){id<MTLTexture> y=gettex(rr->o[i+1]);U l=rr->layer[i+1];if(!y||l>=slices(y))continue;clearlater((CLR){.x=y,.slice=l,.c=MTLClearColorMake((q>>16&255)/255.f,(q>>8&255)/255.f,(q&255)/255.f,(q>>24)/255.f)});}}
    else if(x){clearpass(x,(q>>16&255)/255.f,(q>>8&255)/255.f,(q&255)/255.f,(q>>24)/255.f);}}return;}
  cleared=1;if(layer)@autoreleasepool{clearpass(win(),(rgba&255)/255.f,(rgba>>8&255)/255.f,(rgba>>16&255)/255.f,1);}}
static void cb_draw(P t,int ty,int start,int prims){@autoreleasepool{encode_draw(t,ty,start,prims,0,0,0);}}
static void cb_drawidx(P t,int ty,int a,int b,int c,int d){@autoreleasepool{encode_draw(t,ty,a,c,1,b,d);}}
// The engine's threads have no autorelease pool of their own, so every Metal object we only hold briefly would live forever. One pool per frame on the drawing thread;
// not while Mac events are being handled, because pump has its own pool around that.
extern void*objc_autoreleasePoolPush(void); extern void objc_autoreleasePoolPop(void*);
static void framepool(void){static void*pool;static pthread_t who;if(inpump)return;if(pool){if(!pthread_equal(who,pthread_self()))return;objc_autoreleasePoolPop(pool);}who=pthread_self();pool=objc_autoreleasePoolPush();}
// BNG_MEMLOG=1: frame rate and memory every 300 frames
static void memlog(void){static int on=-1,n;if(on<0)on=getenv("BNG_MEMLOG")!=0;if(!on||n++%300)return;static double t0;double now=CACurrentMediaTime();task_vm_info_data_t v;mach_msg_type_number_t c=TASK_VM_INFO_COUNT;task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&v,&c);
  if(t0)note("%.1f frames/s, memory %.0f MB, of that Metal %.0f MB",300/(now-t0),v.phys_footprint/1e6,dev.currentAllocatedSize/1e6);t0=now;}
static U present1(P t); static U wt_present(P t){U r=present1(t);framepool();memlog();hzframe();binds_clean();return r;}
static U present1(P t){ui_frame();if(web)gauge_install();@autoreleasepool{if(!layer)return 1;
  id<MTLTexture> wt=win();if(!cleared)clearpass(wt,0,0,0,1);id<MTLCommandBuffer> b=frame();blkframe(b);piece(); // before waiting for the window, so the GPU has work meanwhile
  id<CAMetalDrawable> d=[layer nextDrawable];if(!d){cleared=0;return 1;}b=[queue commandBuffer];
  toscreen(b,wt,d.texture);
  // the overlay goes on its own layer above the pages; without one this frame the layer is hidden
  int ov=ovused;ovused=0;if(ovl){if(ovl.hidden==ov){[CATransaction begin];[CATransaction setDisableActions:YES];ovl.hidden=!ov;[CATransaction commit];}
    if(ov&&ovtex.width==wt.width&&ovtex.height==wt.height){CGSize z=CGSizeMake(wt.width,wt.height);if(!CGSizeEqualToSize(ovl.drawableSize,z))ovl.drawableSize=z;id<CAMetalDrawable> o=[ovl nextDrawable];if(o&&o.texture.width==wt.width&&o.texture.height==wt.height){id<MTLBlitCommandEncoder> e=[b blitCommandEncoder];[e copyFromTexture:ovtex toTexture:o.texture];[e endEncoding];[b presentDrawable:o];}}else ov=0;}
  int last=frames&&npresent+1>=frames;const char*shot=last?getenv("BNG_SHOT"):0;id<MTLBuffer> rb=nil;NSUInteger W=d.texture.width,H=d.texture.height,bpr=(W*4+255)&~255;
  if(shot){rb=[dev newBufferWithLength:bpr*H options:MTLResourceStorageModeShared];id<MTLBlitCommandEncoder> e=[b blitCommandEncoder];[e copyFromTexture:d.texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0,0,0) sourceSize:MTLSizeMake(W,H,1) toBuffer:rb destinationOffset:0 destinationBytesPerRow:bpr destinationBytesPerImage:bpr*H];[e endEncoding];}
  double cap=fpscap();
  if(cap>0)[b presentDrawable:d afterMinimumDuration:1/cap];else [b presentDrawable:d];[b commit];if(!npresent++)note("*** first frame presented through Metal, %lux%lu",d.texture.width,d.texture.height);
  if(last){[b waitUntilCompleted];if(b.error)note("GPU ERROR: %s",b.error.localizedDescription.UTF8String);
    if(shot){NSBitmapImageRep*ir=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:0 pixelsWide:W pixelsHigh:H bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:W*3 bitsPerPixel:24];for(int y=0;y<H;y++)for(int x=0;x<W;x++){uint8_t*c=(uint8_t*)rb.contents+bpr*y+x*4,*o=ir.bitmapData+(y*W+x)*3;o[0]=c[2];o[1]=c[1];o[2]=c[0];}[[ir representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@(shot) atomically:YES];}
    note("%d frames presented",npresent);fflush(stdout);_exit(0);}
  cleared=0;return 1;}}
static P (*orig_create)(P,U); static P mtl_create(P o,U i){P d=orig_create(o,i);note("engine created the Metal device (%s)",dev.name.UTF8String);return d;}
void gfx_install(void){@autoreleasepool{ui_start();dev=MTLCreateSystemDefaultDevice();queue=[dev newCommandQueue];const char*f=getenv("BNG_FRAMES");frames=f?atoi(f):0;
  if(strcmp((char*)img+0x1c8f360,"GFX Null Device"))die("graphics tables not where expected");strcpy((char*)img+0x1c8f360,"Apple Metal");
  // Engine-only switch: "-nocf" turns Chromium off without telling the Lua scripts to skip the game viewport.
  if(strcmp((char*)img+0x1d3fa28,"-noui"))die("option string not where expected");strcpy((char*)img+0x1d3fa28,"-nocf");
  P*g=(P*)(img+0x276d820);if((Q)g[1]-(Q)img>=isz)die("device factory not initialised");orig_create=(P(*)(P,U))g[1];g[1]=(P)mtl_create;
  SLOT(NULLDEV,56)=img+0xc832e0; // the engine's plain {shader, state} pipeline object; contains no Direct3D
  SLOT(NULLDEV,5)=(P)dv_ready;SLOT(NULLDEV,6)=(P)dv_type;SLOT(NULLDEV,21)=(P)dv_mode;shlock=[NSLock new];orig_shinit=(U(*)(P))SLOT(NULLSH,19);SLOT(NULLSH,19)=(P)sh_init;o_shname=(void*)SLOT(NULLSH,16);SLOT(NULLSH,16)=(P)sh_handle;SLOT(NULLCB,1)=(P)cb_pipeline;SLOT(NULLCB,2)=(P)cb_shader;SLOT(NULLCB,31)=(P)cb_draw;SLOT(NULLCB,32)=(P)cb_drawidx;SLOT(NULLCB,21)=(P)cb_clear;SLOT(NULLWT,11)=(P)wt_size;SLOT(NULLWT,13)=(P)wt_activate;SLOT(NULLWT,20)=(P)wt_present;draw_install();note("Metal device registered");}}
// ---- table
#define F(n) {#n,(P)n##_}
static struct{const char*n;P f;}T[]={F(PostMessageW),F(ShowCursor),F(XInputGetState),F(XInputSetState),F(XInputGetCapabilities),F(XInputEnable),F(PeekMessageW),F(DispatchMessageW),F(RegisterClassExW),F(GetClassInfoExW),F(CreateWindowExW),F(ShowWindow),{"ShowWindowAsync",ShowWindow_},F(SetWindowPos),F(MoveWindow),F(DestroyWindow),F(IsWindow),F(IsWindowVisible),F(GetClientRect),F(GetWindowRect),F(ClientToScreen),F(ScreenToClient),F(GetWindowLongPtrW),{"GetWindowLongW",GetWindowLongPtrW_},F(SetWindowLongPtrW),F(DefWindowProcW),F(SetWindowTextW),F(SetWindowTextA),F(GetWindowTextA),F(GetWindowPlacement),F(GetCursorPos),F(GetCursorInfo),F(GetWindowThreadProcessId),F(SetRect),F(EnumDisplayDevicesW),F(ShellExecuteW),
{"SetFocus",self1},{"GetForegroundWindow",getmain},{"GetFocus",getmain},{"SetForegroundWindow",yes},{"UpdateWindow",yes},{"TranslateMessage",no},{"AdjustWindowRectEx",yes},{"UnregisterClassW",yes},{"ValidateRect",yes},F(SetWindowPlacement),{"IsIconic",no},{"SetMenu",yes},{"GetMenu",no},{"SetParent",no},{"SetCapture",no},F(SetCursorPos),F(GetKeyState),{"SetClassLongPtrW",no},{"FillRect",yes},{"RegisterDeviceNotificationW",yes},{"UnregisterDeviceNotification",yes},{"IsChild",no},{"ImmGetContext",no},{"ImmReleaseContext",yes},{"OpenClipboard",no},{"IsClipboardFormatAvailable",no}};
P mac_export(const char*n){for(size_t i=0;i<sizeof T/sizeof*T;i++)if(!strcmp(T[i].n,n))return T[i].f;return 0;}
