// ---- The game's menus and driving display. The game serves its own web pages to outside clients (tablets, phones); here the client is a see-through
// WebKit view on top of the Metal picture. The server only answers this view (see sock.inc). No Chromium.
#import <WebKit/WebKit.h>
extern int uiport; extern char uitoken[40]; extern volatile int uilistening;
static WKWebView*web; static int uiready;
@interface UIWeb:WKWebView @end
@implementation UIWeb -(BOOL)acceptsFirstMouse:(NSEvent*)e{return YES;} -(void)willOpenMenu:(NSMenu*)m withEvent:(NSEvent*)e{[m removeAllItems];} @end // an open Mac menu would stop the game
// The game's own overlay (minimap, tools) belongs above its pages, whose dark disc is the minimap's background: a see-through layer over the page view that takes no clicks
@interface UIOver:NSView @end
@implementation UIOver -(NSView*)hitTest:(NSPoint)p{return nil;} @end
static CAMetalLayer*ovl; static void ui_zoom(double z){if(web&&fabs(web.pageZoom-z)>1e-4)web.pageZoom=z;} // the page counts in picture pixels, as inside the game
static void ui_over(NSView*c){UIOver*v=[[UIOver alloc]initWithFrame:c.bounds];ovl=[CAMetalLayer layer];ovl.device=dev;ovl.pixelFormat=MTLPixelFormatBGRA8Unorm;ovl.framebufferOnly=NO;ovl.opaque=NO;ovl.hidden=YES;v.layer=ovl;v.wantsLayer=YES;v.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;[c addSubview:v];}
@interface UIMSG:NSObject<WKScriptMessageHandler,WKNavigationDelegate>@end
@implementation UIMSG
-(void)userContentController:(WKUserContentController*)c didReceiveScriptMessage:(WKScriptMessage*)m{NSDictionary*d=m.body;if(![d isKindOfClass:NSDictionary.class])return;NSString*k=d[@"k"];
  if([k isEqual:@"typing"]){uityping=[d[@"v"] intValue];if(uityping){keysup();[web.window makeFirstResponder:web];}else [web.window makeFirstResponder:nil];}
  else if([k isEqual:@"log"]){static int n;if(n++<40)note("UI %s: %.900s",[d[@"l"] UTF8String],[[d[@"v"] description] UTF8String]);}}
// only the game's own pages may load here; web links open nowhere
-(void)webView:(WKWebView*)w decidePolicyForNavigationAction:(WKNavigationAction*)a decisionHandler:(void(^)(WKNavigationActionPolicy))h{NSURL*u=a.request.URL;h([u.host isEqual:@"127.0.0.1"]||[u.scheme isEqual:@"about"]||[u.scheme isEqual:@"blob"]?WKNavigationActionPolicyAllow:WKNavigationActionPolicyCancel);}
-(void)webView:(WKWebView*)w didFinishNavigation:(WKNavigation*)n{uiready=1;note("UI page loaded");}
-(void)webView:(WKWebView*)w didFailProvisionalNavigation:(WKNavigation*)n withError:(NSError*)e{note("UI page failed: %s",e.localizedDescription.UTF8String);}
-(void)webViewWebContentProcessDidTerminate:(WKWebView*)w{note("UI process ended, loading it again");uityping=0;[w reload];}
@end
static NSString*const UIJS=@"(()=>{const P=m=>{try{webkit.messageHandlers.port.postMessage(m)}catch(e){}};"
"{const l='error';const o=console[l];console[l]=(...a)=>{P({k:'log',l,v:a.map(x=>{try{return x instanceof Error?x.message+' '+x.stack:typeof x=='object'?JSON.stringify(x):String(x)}catch(e){return '?'}}).join(' ')});o.apply(console,a)}}"
"addEventListener('error',e=>P({k:'log',l:'error',v:(e.message||('cannot load '+(e.target&&(e.target.src||e.target.href))))+' '+(e.filename||'')+':'+(e.lineno||'')}),true);addEventListener('unhandledrejection',e=>P({k:'log',l:'error',v:'promise: '+(e.reason&&(e.reason.stack||e.reason))}));"
// comms.js connects by itself only when it believes to be outside the game; everything after it should behave as inside
"let b;Object.defineProperty(window,'beamng',{configurable:true,enumerable:true,get:()=>b,set:v=>{if(v&&v!==b){try{Object.defineProperty(v,'ingame',{configurable:true,enumerable:true,get:()=>!(document.currentScript&&/comms\\.js/.test(document.currentScript.src)),set:()=>{}})}catch(e){}}b=v}});"
"const ed=e=>e&&(e.isContentEditable||e.tagName=='TEXTAREA'||(e.tagName=='INPUT'&&!/^(button|checkbox|radio|range|submit|color|file|image|reset)$/.test(e.type)));let t=0;const f=()=>{const n=ed(document.activeElement)?1:0;if(n){const e=document.activeElement;e.spellcheck=false;e.setAttribute('autocorrect','off');e.setAttribute('autocapitalize','off');e.setAttribute('autocomplete','off');e.setAttribute('writingsuggestions','false')}if(n!=t){t=n;P({k:'typing',v:n})}};addEventListener('focusin',f,true);addEventListener('contextmenu',e=>e.preventDefault());addEventListener('focusout',()=>setTimeout(f,0),true);"
"})()";
static void ui_frame(void){if(web||!uilistening||!mainwin||!mainwin->ns)return;
  static UIMSG*h;h=[UIMSG new];WKWebViewConfiguration*c=[WKWebViewConfiguration new];c.websiteDataStore=WKWebsiteDataStore.nonPersistentDataStore;c.mediaTypesRequiringUserActionForPlayback=WKAudiovisualMediaTypeNone;
  [c.userContentController addScriptMessageHandler:h name:@"port"];[c.userContentController addUserScript:[[WKUserScript alloc]initWithSource:UIJS injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES]];
  web=[[UIWeb alloc]initWithFrame:stage.bounds configuration:c]; if(getenv("BNG_BACK")&&[web respondsToSelector:NSSelectorFromString(@"_setWindowOcclusionDetectionEnabled:")])((void(*)(id,SEL,BOOL))objc_msgSend)(web,NSSelectorFromString(@"_setWindowOcclusionDetectionEnabled:"),NO); /* the menu page keeps running in a covered window */web.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;web.navigationDelegate=h;web.customUserAgent=[NSString stringWithFormat:@"Mozilla/5.0 (Macintosh) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 Safari/605.1.15 BeamNGPort/%s",uitoken];
  [web setValue:@NO forKey:@"drawsBackground"];[stage addSubview:web];ui_over(stage);lay(mainwin);
  NSString*u=[NSString stringWithFormat:@"http://127.0.0.1:%d/ui/entrypoints/main/index.html",uiport];note("UI: opening the game's own pages");[web loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:u]]];}
static void ui_start(void){
  // The Mac's autocorrect bubble waits for the player inside its own event loop, which would freeze the game: off for this program only, nothing is saved
  {NSMutableDictionary*a=[([NSUserDefaults.standardUserDefaults volatileDomainForName:NSArgumentDomain]?:@{}) mutableCopy];for(NSString*k in @[@"NSAutomaticSpellingCorrectionEnabled",@"WebAutomaticSpellingCorrectionEnabled",@"WebContinuousSpellCheckingEnabled",@"NSAutomaticTextCompletionEnabled",@"NSAutomaticTextReplacementEnabled",@"WebAutomaticTextReplacementEnabled",@"NSAutomaticQuoteSubstitutionEnabled",@"NSAutomaticDashSubstitutionEnabled",@"NSAutomaticPeriodSubstitutionEnabled",@"NSAutomaticCapitalizationEnabled",@"NSAutomaticInlinePredictionEnabled",@"ApplePressAndHoldEnabled"])a[k]=@NO;[NSUserDefaults.standardUserDefaults setVolatileDomain:a forName:NSArgumentDomain];}
char*p=getenv("BNG_UIPORT");uiport=p?atoi(p):0;uint8_t r[16];arc4random_buf(r,16);for(int i=0;i<16;i++)snprintf(uitoken+2*i,3,"%02x",r[i]);}
