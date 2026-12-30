// ---- keyboard and mouse: Mac events become the Windows messages the engine's window procedure expects
// Mac key code -> Windows virtual key, PC scan code (0x100 = "extended" key)
static const struct{uint8_t mac,vk;uint16_t sc;}KM[]={
{0,'A',0x1e},{1,'S',0x1f},{2,'D',0x20},{3,'F',0x21},{4,'H',0x23},{5,'G',0x22},{6,'Z',0x2c},{7,'X',0x2d},{8,'C',0x2e},{9,'V',0x2f},{10,0xe2,0x56},{11,'B',0x30},{12,'Q',0x10},{13,'W',0x11},{14,'E',0x12},{15,'R',0x13},{16,'Y',0x15},{17,'T',0x14},
{18,'1',2},{19,'2',3},{20,'3',4},{21,'4',5},{22,'6',7},{23,'5',6},{24,0xbb,0xd},{25,'9',0xa},{26,'7',8},{27,0xbd,0xc},{28,'8',9},{29,'0',0xb},{30,0xdd,0x1b},{31,'O',0x18},{32,'U',0x16},{33,0xdb,0x1a},{34,'I',0x17},{35,'P',0x19},{36,0xd,0x1c},{37,'L',0x26},{38,'J',0x24},{39,0xde,0x28},{40,'K',0x25},{41,0xba,0x27},{42,0xdc,0x2b},{43,0xbc,0x33},{44,0xbf,0x35},{45,'N',0x31},{46,'M',0x32},{47,0xbe,0x34},{48,9,0xf},{49,' ',0x39},{50,0xc0,0x29},{51,8,0xe},{53,0x1b,1},
{56,0x10,0x2a},{60,0x10,0x36},{59,0x11,0x1d},{62,0x11,0x11d},{58,0x12,0x38},{61,0x12,0x138},{57,0x14,0x3a},
{65,0x6e,0x53},{67,0x6a,0x37},{69,0x6b,0x4e},{71,0x90,0x145},{75,0x6f,0x135},{76,0xd,0x11c},{78,0x6d,0x4a},{82,0x60,0x52},{83,0x61,0x4f},{84,0x62,0x50},{85,0x63,0x51},{86,0x64,0x4b},{87,0x65,0x4c},{88,0x66,0x4d},{89,0x67,0x47},{91,0x68,0x48},{92,0x69,0x49},
{122,0x70,0x3b},{120,0x71,0x3c},{99,0x72,0x3d},{118,0x73,0x3e},{96,0x74,0x3f},{97,0x75,0x40},{98,0x76,0x41},{100,0x77,0x42},{101,0x78,0x43},{109,0x79,0x44},{103,0x7a,0x57},{111,0x7b,0x58},
{114,0x2d,0x152},{115,0x24,0x147},{116,0x21,0x149},{117,0x2e,0x153},{119,0x23,0x14f},{121,0x22,0x151},{123,0x25,0x14b},{124,0x27,0x14d},{125,0x28,0x150},{126,0x26,0x148}};
#define NKM (sizeof KM/sizeof*KM)
static uint8_t held[128]; static uint8_t vks[256]; static NSRect crect; static U mbtn; static int capslock; // held: by Mac key code; vks: what GetKeyState reports; crect: window contents on screen
static void keymsg(int k,int down){int i=0;while(i<(int)NKM&&KM[i].mac!=k)i++;if(i==(int)NKM||(!down&&!held[k]))return;int was=held[k],vk=KM[i].vk,sc=KM[i].sc;held[k]=down;
  int any=0;for(int j=0;j<(int)NKM;j++)if(KM[j].vk==vk&&held[KM[j].mac])any=1;vks[vk]=any?0x80:0;if(vk>=0x10&&vk<=0x12)vks[0xa0+(vk-0x10)*2+(k>=60)]=down?0x80:0;
  int alt=vks[0x12]||(vk==0x12&&!down);PostMessageW_(mainwin,(alt&&!vks[0x11]?0x104:0x100)+!down,vk,1|(Q)(sc&255)<<16|(sc&256?1u<<24:0)|(alt?1u<<29:0)|(was?1u<<30:0)|(down?0:1u<<31));}
static void keysup(void){for(int k=0;k<128;k++)if(held[k])keymsg(k,0);} // when the window loses the keyboard nothing may stay pressed
static int GetKeyState_(int vk){if(vk==0x14)return capslock;return vk>=0&&vk<256&&vks[vk]?0xffff8000:0;}
static int mpos(NSEvent*e,int*x,int*y){NSPoint p=[stage convertPoint:e.locationInWindow fromView:nil];NSSize z=stage.bounds.size;*x=(int)(p.x*mainwin->w/z.width);*y=(int)((z.height-p.y)*mainwin->h/z.height);return p.x>=0&&p.y>=0&&p.x<z.width&&p.y<z.height;} // places are in the picture's own pixels
// macport.lua writes 1 while the mouse is over one of the game's own tools: then the page behind gets no clicks
static int toolmouse(void){static const char*p;static int o;if(!o){o=1;p=getenv("BNG_TOOLFILE");}int f=p?open(p,O_RDONLY):-1;char c=0;if(f>=0){if(read(f,&c,1)!=1)c=0;close(f);}return c=='1';}
static int toolpress; // a press and its release go to the same place
static Q mkeys(void){return mbtn|(vks[0x10]?4:0)|(vks[0x11]?8:0);}
// What the key types, for the text boxes of the game's own tools (Lua console, editor): Windows' TranslateMessage makes these messages out of the key messages
static void typed(NSEvent*e){NSString*s=e.characters;if(!s.length&&e.keyCode==50)s=@"`"; // an accent key waits for the next letter on some keyboards, but this one also closes the console
  for(NSUInteger i=0;i<s.length;i++){unichar c=[s characterAtIndex:i];if(c>=0xf700&&c<0xf900)continue;if(c==0x7f)c=8;if(c==3)c=13;PostMessageW_(mainwin,0x102,c,1);}} // arrows and F keys type nothing
// returns 1 when the event belongs to the game and the Mac should not handle it further
static int input(NSEvent*e){if(!mainwin||!mainwin->ns)return 0;NSWindow*s=(__bridge NSWindow*)mainwin->ns;crect=[s convertRectToScreen:[stage convertRect:stage.bounds toView:nil]];if(e.window!=s)return 0;int x,y;NSEventType t=e.type;
  switch(t){
    case NSEventTypeKeyDown:if(e.modifierFlags&NSEventModifierFlagCommand||uityping)return 0; // while a text box in the menus is active, keys go there
     keymsg(e.keyCode,1);typed(e);return 1;
    case NSEventTypeKeyUp:keymsg(e.keyCode,0);return 1;
    case NSEventTypeFlagsChanged:{int k=e.keyCode;U f=(U)e.modifierFlags;U bit=k==56?2:k==60?4:k==59?1:k==62?0x2000:k==58?0x20:k==61?0x40:0;if(k==57){capslock=(f&NSEventModifierFlagCapsLock)!=0;return 0;}if(bit)keymsg(k,(f&bit)!=0);return 0;}
    case NSEventTypeMouseMoved:case NSEventTypeLeftMouseDragged:case NSEventTypeRightMouseDragged:case NSEventTypeOtherMouseDragged:mpos(e,&x,&y);if(!mbtn&&!mpos(e,&x,&y))return 0;PostMessageW_(mainwin,0x200,mkeys(),(Q)(x&0xffff)|(Q)(y&0xffff)<<16);return 0;
    case NSEventTypeLeftMouseDown:case NSEventTypeRightMouseDown:case NSEventTypeOtherMouseDown:case NSEventTypeLeftMouseUp:case NSEventTypeRightMouseUp:case NSEventTypeOtherMouseUp:{
      int b=(int)e.buttonNumber,down=t==NSEventTypeLeftMouseDown||t==NSEventTypeRightMouseDown||t==NSEventTypeOtherMouseDown,in=mpos(e,&x,&y);if(b>2)return 0;U bit=b==0?1:b==1?2:16;if(down?!in:!(mbtn&bit))return 0;mbtn=down?mbtn|bit:mbtn&~bit; // title bar clicks stay with the Mac
      PostMessageW_(mainwin,0x201+b*3+!down,mkeys(),(Q)(x&0xffff)|(Q)(y&0xffff)<<16);if(down)toolpress=toolmouse();return toolpress;}
    case NSEventTypeScrollWheel:{if(!mpos(e,&x,&y))return 0;static double acc;double d=e.scrollingDeltaY;acc+=e.hasPreciseScrollingDeltas?d*4:d*120;int n=(int)acc;if(n){acc-=n;PostMessageW_(mainwin,0x20a,mkeys()|(Q)(uint16_t)(short)MAX(-32000,MIN(32000,n))<<16,(Q)((x+mainwin->x)&0xffff)|(Q)((y+mainwin->y)&0xffff)<<16);return toolmouse();}return 0;}
    default:return 0;}}
// screen positions are the engine's own window position plus the place inside the window
static U GetCursorPos_(int*p){NSPoint q=[NSEvent mouseLocation];if(!mainwin||crect.size.width<1){p[0]=q.x;p[1]=topy()-q.y;return 1;}p[0]=(int)((q.x-crect.origin.x)*mainwin->w/crect.size.width)+mainwin->x;p[1]=(int)((crect.origin.y+crect.size.height-q.y)*mainwin->h/crect.size.height)+mainwin->y;return 1;}
static U SetCursorPos_(int x,int y){if(!mainwin||!NSApp.isActive||crect.size.width<1)return 1;CGFloat H=CGDisplayBounds(CGMainDisplayID()).size.height;CGWarpMouseCursorPosition(CGPointMake(crect.origin.x+(x-mainwin->x+.5)*crect.size.width/mainwin->w,H-(crect.origin.y+crect.size.height)+(y-mainwin->y+.5)*crect.size.height/mainwin->h));CGAssociateMouseAndMouseCursorPosition(true);return 1;}
