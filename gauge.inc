// ---- The cars' own dashboard pages (odometers, digital dials, screens) and raw key events for the controls menu.
// The game draws these pages with Chromium, which is off here. This stands in for its page manager: the game's own empty page object ("NullHtmlTexture") gets
// working functions, and all pages live as frames in one hidden WebKit view beside the picture. Pictures of a frame are taken only when the car sent it something new.
@interface Gauge:NSObject{@public P o;int id_,w,h,y,ready,fired,fps,use,busy,dirty,sent;double last,until;NSMutableArray*js;NSString*url;NSData*px;}@end
@implementation Gauge @end
static WKWebView*gweb;static int ghost;static NSMutableArray<Gauge*>*gauges;static Q gvt[39];static P gimpl,gmgr;
static Gauge*gof(P o){for(Gauge*g in gauges)if(g->o==o)return g;return nil;}
static Gauge*gid(int i){for(Gauge*g in gauges)if(g->id_==i)return g;return nil;}
static void gjs(NSString*s){[gweb evaluateJavaScript:s completionHandler:nil];}
@interface GMSG:NSObject<WKScriptMessageHandler,WKNavigationDelegate>@end
@implementation GMSG
-(void)userContentController:(WKUserContentController*)c didReceiveScriptMessage:(WKScriptMessage*)m{NSDictionary*d=m.body;if(![d isKindOfClass:NSDictionary.class])return;static int n;
  if(d[@"id"]){Gauge*g=gid([d[@"id"] intValue]);if(g){g->ready=1;g->dirty=1;g->until=CACurrentMediaTime()+3;}}else if([d[@"lua"] isKindOfClass:NSString.class]&&![d[@"lua"] hasPrefix:@"log("]){[web evaluateJavaScript:[NSString stringWithFormat:@"window.bngApi&&bngApi.engineLua(%@)",[[NSString alloc]initWithData:[NSJSONSerialization dataWithJSONObject:d[@"lua"] options:NSJSONWritingFragmentsAllowed error:nil] encoding:NSUTF8StringEncoding]] completionHandler:nil];}else if((d[@"e"]||d[@"lua"])&&n++<40)note("gauge page: %.300s",[[d[@"e"]?:d[@"lua"] description] UTF8String]);}
-(void)webView:(WKWebView*)w decidePolicyForNavigationAction:(WKNavigationAction*)a decisionHandler:(void(^)(WKNavigationActionPolicy))h{NSURL*u=a.request.URL;h([u.host isEqual:@"127.0.0.1"]||[u.scheme isEqual:@"about"]?WKNavigationActionPolicyAllow:WKNavigationActionPolicyCancel);}
-(void)webView:(WKWebView*)w didFinishNavigation:(WKNavigation*)n{ghost=1;for(Gauge*g in gauges)g->sent=0;}
-(void)webViewWebContentProcessDidTerminate:(WKWebView*)w{note("gauge pages ended, loading them again");ghost=0;for(Gauge*g in gauges){g->ready=g->busy=g->sent=0;}[w reload];}
@end
static void gauge_host(void){if(gweb||!web)return;static GMSG*h;h=[GMSG new];WKWebViewConfiguration*c=[WKWebViewConfiguration new];c.websiteDataStore=WKWebsiteDataStore.nonPersistentDataStore;[c.userContentController addScriptMessageHandler:h name:@"port"];
  // what a page finds inside the game; its only calls are for error messages
  [c.userContentController addUserScript:[[WKUserScript alloc]initWithSource:@"{const P=e=>{try{webkit.messageHandlers.port.postMessage({e})}catch(x){}};window.beamng={ingame:true,clientId:'gauge',sendEngineLua(lua){try{webkit.messageHandlers.port.postMessage({lua})}catch(x){}},sendActiveObjectLua(){},sendGameEngine(){},subscribeToEvents(){}};addEventListener('error',e=>P((e.message||'cannot load '+(e.target&&(e.target.src||e.target.href)))+' '+(e.filename||'')+':'+(e.lineno||'')),true);}" injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:NO]];
  NSView*v=web.superview;gweb=[[WKWebView alloc]initWithFrame:NSMakeRect(-8200,0,2048,1024) configuration:c];SEL s=NSSelectorFromString(@"_setWindowOcclusionDetectionEnabled:");if([gweb respondsToSelector:s])((void(*)(id,SEL,BOOL))objc_msgSend)(gweb,s,NO);
  gweb.navigationDelegate=h;gweb.customUserAgent=web.customUserAgent;[gweb setValue:@NO forKey:@"drawsBackground"];[v addSubview:gweb positioned:NSWindowBelow relativeTo:nil];
  [gweb loadHTMLString:@"<!DOCTYPE html><body style='margin:0;overflow:hidden;background:transparent'><script>const F={};window.G={add(i,w,h,y,u){let f=F[i];if(!f){f=F[i]=document.createElement('iframe');document.body.append(f)}f.style.cssText=`position:absolute;border:0;left:0;top:${y}px;width:${w}px;height:${h}px;background:transparent;color-scheme:normal`;f.onload=()=>webkit.messageHandlers.port.postMessage({id:i});f.src=u},del(i){if(F[i]){F[i].remove();delete F[i]}},run(i,a){const w=F[i]&&F[i].contentWindow;if(w)for(const s of a)try{w.eval(s)}catch(e){webkit.messageHandlers.port.postMessage({e:String(e)+' in '+s.slice(0,120)})}}}</script>"
    baseURL:[NSURL URLWithString:[NSString stringWithFormat:@"http://127.0.0.1:%d/",uiport]]];}
// functions of the page object
static Q g_del(P o,U f){Gauge*g=gof(o);if(g){gjs([NSString stringWithFormat:@"G.del(%d)",g->id_]);[gauges removeObject:g];}R64(o)=(Q)(img+0x20effc0);return((Q(*)(P,U))(img+0xd38620))(o,f);}
static void g_load(P o,char*u,U now){Gauge*g=gof(o);if(!g||!u)return;NSString*s=@(u);if([s hasPrefix:@"local://local"])s=[s substringFromIndex:13];if(![s containsString:@"://"]&&![s hasPrefix:@"/"])s=[@"/" stringByAppendingString:s];g->url=s;g->ready=g->fired=g->sent=0;[g->js removeAllObjects];}
// values that replace each other (one entry per stream) wait in the object: unordered_map<string,string> at 0x130, its list of entries at 0x138
static void g_streams(Gauge*g){P l=*(P*)(g->o+0x138);if(!l)return;int k=0;for(P n=*(P*)l;n!=l&&k++<64;n=*(P*)n){P v=n+0x30;Q z=R64(v+0x10);if(!z)continue;P c=R64(v+0x18)>15?*(P*)v:v;NSString*t=[[NSString alloc]initWithBytes:c length:z encoding:NSUTF8StringEncoding];if(t)[g->js addObject:t];R64(v+0x10)=0;R8(c)=0;}}
// called by the car after its queued scripts, so a page's setup always comes before its first values; a new page has its address in the object
static void g_upd(P o,float a,float b,float c){Gauge*g=gof(o);if(!g)return;if(!g->url){P n=o+0x18;g_load(o,R64(n+0x18)>15?*(P*)n:n,1);}else if(g->fired&&!g->busy&&CACurrentMediaTime()-g->last>=1.0/(g->fps<1?10:g->fps>30?30:g->fps))g_streams(g);}
static void g_size(P o,Q wh,U all){Gauge*g=gof(o);int w=(int)(U)wh,h=(int)(wh>>32);if(!g||w<1||h<1||w>4096||h>4096)return;g->w=w;g->h=h;int y=0;for(BOOL hit=YES;hit;){hit=NO;for(Gauge*k in gauges)if(k!=g&&k->w&&y<k->y+k->h&&k->y<y+h){y=k->y+k->h;hit=YES;}}g->y=y;g->sent=0;
  // the same steps as the game's own CefTexture::changeTextureResolution
  R64(o+0x178)=wh;Q nm[2]={0};((P(*)(P,P))(img+0x227728))((P)nm,img+0x20f6778);((U(*)(P,U,U,U,P,P,U,U))(img+0x347268))(o+0x170,w,h,0xd,img+0x2ff3450,(P)nm,0,0);((void(*)(P))(img+0x227ac0))((P)nm);}
static void g_js(P o,char*s,U a,U b){Gauge*g=gof(o);if(!g||!s)return;NSString*t=[NSString stringWithUTF8String:s];if(!t)return;if(g->js.count>400){[g->js removeObjectsInRange:NSMakeRange(0,100)];}[g->js addObject:t];}
// the manager
static P gm_make(P t,P*out,P name,U use,U fps){if(!pthread_main_np())note("gauge page made off the main thread");U a=use,b=fps;((void(*)(P,P,U*,U*))(img+0xd3a3b0))((P)out,name,&a,&b);P o=out[0];if(o){Gauge*g=[Gauge new];static int n;g->o=o;g->id_=++n;g->fps=(int)fps;g->use=(int)use;g->js=[NSMutableArray new];if(!gauges)gauges=[NSMutableArray new];[gauges addObject:g];R64(o)=(Q)(gvt+1);}
  if(R64(name+0x18)>15)((void(*)(P,Q))(img+0xe40118))(*(P*)name,R64(name+0x18)+1);R64(name+0x18)=15;R64(name+0x10)=0;R8(name)=0;return(P)out;}
static void g_fire(Gauge*g,int sig){P s=g->o+sig,n=*(P*)(s+8);for(int i=0;n&&n!=s&&i<8;i++){P nx=*(P*)(n+8);((void(*)(P,P))R64(n+0x28))(*(P*)(n+0x20),g->o+8);n=nx;}}
static void g_shot(Gauge*g){double sc=gweb.window?gweb.window.backingScaleFactor:1;NSRect v=gweb.frame;int need=0;for(Gauge*k in gauges)need=MAX(need,k->y+k->h);if(v.size.height<need){v.size.height=need;gweb.frame=v;}if(v.size.width<g->w){v.size.width=g->w;gweb.frame=v;}
  WKSnapshotConfiguration*c=[WKSnapshotConfiguration new];c.rect=NSMakeRect(0,g->y,g->w,g->h);c.snapshotWidth=@(g->w/sc);g->busy=1;g->last=CACurrentMediaTime();static dispatch_queue_t q;if(!q)q=dispatch_queue_create("gauges",DISPATCH_QUEUE_SERIAL);int w=g->w,h=g->h;
  [gweb takeSnapshotWithConfiguration:c completionHandler:^(NSImage*i,NSError*e){CGImageRef im=i?CGImageRetain([i CGImageForProposedRect:NULL context:nil hints:nil]):NULL;if(!im){g->busy=0;static int n;if(n++<5)note("gauge picture failed: %s",e.localizedDescription.UTF8String?:"?");return;}
    dispatch_async(q,^{NSMutableData*d=[NSMutableData dataWithLength:(Q)w*h*4];static CGColorSpaceRef cs;if(!cs)cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);CGContextRef x=CGBitmapContextCreate(d.mutableBytes,w,h,8,w*4,cs,(CGBitmapInfo)kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);CGContextSetBlendMode(x,kCGBlendModeCopy);CGContextDrawImage(x,CGRectMake(0,0,w,h),im);CGContextRelease(x);CGImageRelease(im);
      dispatch_async(dispatch_get_main_queue(),^{if(g->w==w&&g->h==h)g->px=d;g->busy=0;});});}];}
static void g_put(Gauge*g){NSData*d=g->px;g->px=nil;P t=*(P*)(g->o+0x170);id<MTLTexture> x=t?gettex(t):nil;static int n;if(n<3){n++;note("gauge %s: %dx%d, texture %lux%lu format %lu, %lu levels",g->url.UTF8String,g->w,g->h,(unsigned long)x.width,(unsigned long)x.height,(unsigned long)x.pixelFormat,(unsigned long)x.mipmapLevelCount);}
  if(!x||(int)x.width!=g->w||(int)x.height!=g->h)return;MTLPixelFormat f=x.pixelFormat;if(f==MTLPixelFormatRGBA8Unorm||f==MTLPixelFormatRGBA8Unorm_sRGB){NSMutableData*m=[d mutableCopy];U*p=m.mutableBytes;for(Q i=0;i<m.length/4;i++){U v=p[i];p[i]=(v&0xff00ff00)|(v&0xff)<<16|(v>>16&0xff);}d=m;}else if(unitbytes(f)!=4){static int k;if(k++<1)note("gauge texture format %lu not handled",(unsigned long)f);return;}
  putbytes(x,0,0,MTLRegionMake2D(0,0,g->w,g->h),d.bytes,g->w*4);if(x.mipmapLevelCount>1){id<MTLBlitCommandEncoder> e=[frame2(x,nil) blitCommandEncoder];[e generateMipmapsForTexture:x];[e endEncoding];}
  g_fire(g,0xb8);}
static void gauge_frame(void){if(!gauges.count)return;gauge_host();if(!ghost)return;double t=CACurrentMediaTime();static double lastany;Gauge*best=nil;double wait=0;
  for(Gauge*g in [gauges copy]){if(!g->url||!g->w)continue;if(!g->sent){g->sent=1;g->ready=0;gjs([NSString stringWithFormat:@"G.add(%d,%d,%d,%d,%@)",g->id_,g->w,g->h,g->y,[[NSString alloc]initWithData:[NSJSONSerialization dataWithJSONObject:g->url options:NSJSONWritingFragmentsAllowed error:nil] encoding:NSUTF8StringEncoding]]);continue;}
    if(!g->ready)continue;if(!g->fired){g->fired=1;g_fire(g,0xf0);}if(g->px)g_put(g);
    int f=g->fps<1?10:g->fps>30?30:g->fps;if(!g->dirty&&!g->js.count&&g->use!=1)f=4;/* images and fonts can arrive a little after the script */if(g->js.count)g->dirty=1;double late=t-g->last-1.0/f;if(!g->busy&&(g->dirty||t<g->until)&&late>=0&&(!best||late>wait)){best=g;wait=late;}}
  if(!best||t-lastany<0.02)return;lastany=t; // at most one picture per 20 ms for all cars together
  if(best->js.count){best->until=MAX(best->until,t+0.5);NSData*j=[NSJSONSerialization dataWithJSONObject:best->js options:0 error:nil];[best->js removeAllObjects];gjs([NSString stringWithFormat:@"G.run(%d,%@)",best->id_,[[NSString alloc]initWithData:j encoding:NSUTF8StringEncoding]]);}best->dirty=0;g_shot(best);}
// runs once per frame from the game's main loop
static void gm_update(P t){@autoreleasepool{static int fwd;int f=R8(img+0x2cdb6d8)!=0;P reg=*(P*)(img+0x2a49908);if(f!=fwd&&reg){fwd=f;((void(*)(P,P))(img+(f?0x3e18e0:0x3e57b8)))(reg,*(P*)(gimpl+0x20));}
  ((void(*)(P))(img+0xd4e9b0))(t);gauge_frame();}}
static Q g_zero(void){return 0;}static Q g_one(void){return 1;}
static void gauge_install(void){if(gmgr||R64(img+0x2a49930))return;P(*A)(Q)=(P(*)(Q))(img+0xe40100);
  memcpy(gvt,img+0x20effc0-8,sizeof gvt);gvt[1]=(Q)g_del;gvt[2]=(Q)g_upd;gvt[3]=(Q)g_load;gvt[5]=(Q)g_size;gvt[11]=(Q)g_js;
  static Q mvt[8];mvt[0]=(Q)g_zero;mvt[1]=(Q)g_one;mvt[2]=(Q)g_zero;mvt[3]=(Q)(img+0xd4e9b0);mvt[4]=(Q)(img+0xd4ec38);mvt[5]=(Q)g_zero;mvt[6]=(Q)gm_update;mvt[7]=(Q)gm_make;
  P m=A(0x40);memset(m,0,0x40);for(int i=0;i<2;i++){Q z=i?0xb0:0x80;P n=A(z);memset(n,0,z);R64(n)=R64(n+8)=R64(n+16)=(Q)n;R16(n+0x18)=0x101;R64(m+i*0x10)=(Q)n;} // two empty std::maps, freed by the game
  gimpl=calloc(1,0x80);R64(gimpl)=(Q)mvt;P l=A(0x10);((void(*)(P))(img+0xd3a9d8))(l);R64(gimpl+0x20)=(Q)l;R64(gimpl+0x30)=(Q)m;*(float*)(m+0x20)=1.f/60;R8(m+0x30)=1;R64(m+0x38)=(Q)gimpl;gmgr=m;R64(img+0x2a49930)=(Q)m;note("dashboard pages and raw key events ready");}
