// ---- game controllers: the engine asks for Xbox pads through four XInput functions; Apple's GameController framework answers them.
// So every pad macOS knows (Xbox, PlayStation, Switch Pro, MFi) looks like an Xbox pad to the game, which has ready key bindings for it.
#import <GameController/GameController.h>
#import <CoreHaptics/CoreHaptics.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
typedef struct{uint16_t b;uint8_t lt,rt;short lx,ly,rx,ry;}XPAD; // XINPUT_GAMEPAD
static dispatch_queue_t padq(void){static dispatch_queue_t q;static dispatch_once_t o;dispatch_once(&o,^{q=dispatch_queue_create("pad",dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INTERACTIVE,0));});return q;}
@interface Motor:NSObject @end
@implementation Motor{@public CHHapticEngine*e;id<CHHapticPatternPlayer> p;BOOL on,dead;}
-(instancetype)initWith:(GCDeviceHaptics*)h at:(GCHapticsLocality)l{if(!(self=[super init]))return nil;e=[h createEngineWithLocality:l];if(!e)return nil;e.playsHapticsOnly=YES;[self make];__weak Motor*w=self;
  e.stoppedHandler=^(CHHapticEngineStoppedReason r){dispatch_async(padq(),^{Motor*m=w;if(m){m->p=nil;m->on=NO;}});};e.resetHandler=^{dispatch_async(padq(),^{Motor*m=w;if(m){m->p=nil;m->on=NO;}});};return p?self:nil;}
-(void)make{NSError*x=nil;if(![e startAndReturnError:&x]){p=nil;return;}CHHapticEvent*v=[[CHHapticEvent alloc]initWithEventType:CHHapticEventTypeHapticContinuous parameters:@[[[CHHapticEventParameter alloc]initWithParameterID:CHHapticEventParameterIDHapticIntensity value:1]] relativeTime:0 duration:GCHapticDurationInfinite];
  CHHapticPattern*a=[[CHHapticPattern alloc]initWithEvents:@[v] parameters:@[] error:&x];p=a?[e createPlayerWithPattern:a error:&x]:nil;on=NO;}
-(void)set:(float)f{if(f<=0){if(on)[p stopAtTime:0 error:nil];on=NO;return;}if(dead)return;if(!p){[self make];if(!p){dead=YES;note("controller vibration is not available");return;}}
  [p sendParameters:@[[[CHHapticDynamicParameter alloc]initWithParameterID:CHHapticDynamicParameterIDHapticIntensityControl value:f relativeTime:0]] atTime:0 error:nil];if(!on)on=[p startAtTime:0 error:nil];}
-(void)end{[self set:0];[e stopWithCompletionHandler:nil];}
@end
typedef struct{XPAD s;U n;U want,have;int busy;double gone;}PADST;
static GCController*pads[4];static Motor*mot[4][2];static PADST pst[4];static pthread_mutex_t padm=PTHREAD_MUTEX_INITIALIZER;static volatile int paden=1,padact=1; // pads, pst: under padm; mot: only on padq
// Windows' "a game device came / went" message: without it the engine never looks at its empty places again
static void padnews(int came){static struct{U size,type,zero;uint8_t guid[16];W name[8];}m={44,5,0,{0xb2,0x55,0x1e,0x4d,0x6f,0xf1,0xcf,0x11,0x88,0xcb,0,0x11,0x11,0,0,0x30},{'p','a','d'}};if(mainwin)PostMessageW_(mainwin,0x219,came?0x8000:0x8004,(Q)&m);}
static void padadd(GCController*c){if(!c.extendedGamepad)return;pthread_mutex_lock(&padm);int k=-1;for(int i=3;i>=0;i--){if(pads[i]==c){pthread_mutex_unlock(&padm);return;}if(!pads[i])k=i;}
  if(k>=0){pads[k]=c;U n=pst[k].n+1;pst[k]=(PADST){.n=n};}pthread_mutex_unlock(&padm);if(k<0)return;
  c.handlerQueue=padq();c.playerIndex=(GCControllerPlayerIndex)k;GCExtendedGamepad*g=c.extendedGamepad;for(GCControllerElement*e in @[g.buttonMenu,g.buttonOptions?:g.buttonMenu,g.buttonHome?:g.buttonMenu])e.preferredSystemGestureState=GCSystemGestureStateDisabled; // these buttons go to the game at once, not to macOS first
  padnews(1);
  note("controller %d: %s%s",k+1,c.vendorName.UTF8String?:"unnamed",c.haptics?", vibrates":"");
  GCDeviceHaptics*h=c.haptics;if(h)dispatch_async(padq(),^{NSSet*L=h.supportedLocalities;BOOL two=[L containsObject:GCHapticsLocalityLeftHandle]&&[L containsObject:GCHapticsLocalityRightHandle];
    mot[k][0]=[[Motor alloc]initWith:h at:two?GCHapticsLocalityLeftHandle:GCHapticsLocalityDefault];mot[k][1]=two?[[Motor alloc]initWith:h at:GCHapticsLocalityRightHandle]:nil;});}
static void padgone(GCController*c){pthread_mutex_lock(&padm);int k=-1;for(int i=0;i<4;i++)if(pads[i]==c){pads[i]=nil;pst[i].gone=CACurrentMediaTime()+.3;k=i;}pthread_mutex_unlock(&padm);if(k<0)return;note("controller %d disconnected",k+1);padnews(0);dispatch_async(padq(),^{[mot[k][0] end];[mot[k][1] end];mot[k][0]=mot[k][1]=nil;});}
// vibration: the newest wish wins, so a slow controller link never builds up a queue
static void padrumble(int k){pthread_mutex_lock(&padm);PADST*q=pst+k;U w=paden&&padact?q->want:0;if(q->busy||w==q->have){pthread_mutex_unlock(&padm);return;}q->busy=1;pthread_mutex_unlock(&padm);
  dispatch_async(padq(),^{pthread_mutex_lock(&padm);PADST*q=pst+k;U w=paden&&padact?q->want:0;q->have=w;pthread_mutex_unlock(&padm);float l=(w&0xffff)/65535.f,r=(w>>16)/65535.f;
    @autoreleasepool{if(mot[k][1]){[mot[k][0] set:l];[mot[k][1] set:r];}else [mot[k][0] set:MAX(l,r)];}
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,15*NSEC_PER_MSEC),padq(),^{pthread_mutex_lock(&padm);pst[k].busy=0;pthread_mutex_unlock(&padm);padrumble(k);});});}
static void padfocus(int on){padact=on;static int n;if(n++<20)note("game in front: %d",on);for(int i=0;i<4;i++)padrumble(i);}
static void padstart(void){static dispatch_once_t o;dispatch_once(&o,^{void(^b)(void)=^{GCController.shouldMonitorBackgroundEvents=YES; /* macOS' own "is it in front?" check can miss this program, which no app bundle starts directly; padact does that job */NSNotificationCenter*n=NSNotificationCenter.defaultCenter;
  [n addObserverForName:GCControllerDidConnectNotification object:nil queue:nil usingBlock:^(NSNotification*x){padadd(x.object);}];[n addObserverForName:GCControllerDidDisconnectNotification object:nil queue:nil usingBlock:^(NSNotification*x){padgone(x.object);}];
  if(!getenv("BNG_BACK")){padact=NSApp.isActive;[n addObserverForName:NSApplicationDidBecomeActiveNotification object:nil queue:nil usingBlock:^(NSNotification*x){padfocus(1);}];[n addObserverForName:NSApplicationDidResignActiveNotification object:nil queue:nil usingBlock:^(NSNotification*x){padfocus(0);}];}
  for(GCController*c in GCController.controllers)padadd(c);
  };if(NSThread.isMainThread)b();else dispatch_async(dispatch_get_main_queue(),b);});}
static short ax(float v){return (short)lroundf(MAX(-1,MIN(1,v))*32767);} static uint8_t tr(float v){return (uint8_t)lroundf(MAX(0,MIN(1,v))*255);}
// macOS does not count a pad as somebody being there: say so now and then, or the screen would go dark while driving
static void padawake(void){static double last;double n=CACurrentMediaTime();if(n-last<20)return;last=n;dispatch_async(padq(),^{static IOPMAssertionID a;IOPMAssertionDeclareUserActivity(CFSTR("BeamNG controller"),kIOPMUserActiveLocal,&a);});}
static U XInputGetState_(U k,uint8_t*o){padstart();if(k>3||!o)return 160;pthread_mutex_lock(&padm);GCController*c=pads[k];if(!c&&CACurrentMediaTime()>=pst[k].gone){pthread_mutex_unlock(&padm);return 1167;} // a lost pad first lets go of everything, or the engine would keep its last throttle or brake
  XPAD s={0};@autoreleasepool{GCExtendedGamepad*g=c.extendedGamepad;if(g){
#define B(e,v) if((e).pressed)s.b|=v
    B(g.dpad.up,1);B(g.dpad.down,2);B(g.dpad.left,4);B(g.dpad.right,8);B(g.buttonMenu,0x10);B(g.buttonOptions,0x20);B(g.leftThumbstickButton,0x40);B(g.rightThumbstickButton,0x80);B(g.leftShoulder,0x100);B(g.rightShoulder,0x200);B(g.buttonA,0x1000);B(g.buttonB,0x2000);B(g.buttonX,0x4000);B(g.buttonY,0x8000);
#undef B
    s.lt=tr(g.leftTrigger.value);s.rt=tr(g.rightTrigger.value);s.lx=ax(g.leftThumbstick.xAxis.value);s.ly=ax(g.leftThumbstick.yAxis.value);s.rx=ax(g.rightThumbstick.xAxis.value);s.ry=ax(g.rightThumbstick.yAxis.value);}}
  // the first inputs go into the log, to see from a player's log whether a pad works; the game itself only gets them while it is in front
  {static U seen[4];static int left=40;U m=s.b|(U)(s.lt>128)<<16|(U)(s.rt>128)<<17|(U)(abs(s.lx)>16000||abs(s.ly)>16000)<<18|(U)(abs(s.rx)>16000||abs(s.ry)>16000)<<19;if(m!=seen[k]){seen[k]=m;if(m&&left>0){left--;note("controller %d sends %05x, game in front %d, input on %d",k+1,m,padact,paden);}}}
  if(!paden||!padact)memset(&s,0,sizeof s);
  PADST*q=pst+k;if(memcmp(&q->s,&s,sizeof s)){q->s=s;q->n++;padawake();}R32(o)=q->n;memcpy(o+4,&s,12);pthread_mutex_unlock(&padm);return 0;}
static U XInputSetState_(U k,const uint16_t*v){padstart();if(k>3||!v)return 160;pthread_mutex_lock(&padm);int ok=pads[k]!=nil;if(ok)pst[k].want=v[0]|(U)v[1]<<16;pthread_mutex_unlock(&padm);if(!ok)return 1167;padrumble(k);return 0;}
static U XInputGetCapabilities_(U k,U f,uint8_t*o){padstart();if(k>3||!o)return 160;pthread_mutex_lock(&padm);GCController*c=pads[k];pthread_mutex_unlock(&padm);if(!c)return 1167;
  memset(o,0,20);o[0]=o[1]=1;R16(o+2)=c.haptics?1:0;R16(o+4)=0xf3ff;o[6]=o[7]=255;for(int i=8;i<16;i+=2)R16(o+i)=0x7fff;if(c.haptics)R32(o+16)=~0u;return 0;}
static void XInputEnable_(U on){paden=on!=0;for(int i=0;i<4;i++)padrumble(i);}
