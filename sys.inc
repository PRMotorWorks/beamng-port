// ---- more system queries used while the engine starts
static U SetFileInformationByHandle_(H*h,U c,uint8_t*i,U n){char p[4096];if(h->type!=FIL){err(6);return 0;}int g=host(h->arg,p);if(g){err(5);return 0;}
  if(c==4||c==21){if(!(i[0]&1))return 1;struct stat s;if(stat(p,&s))return eno();return (S_ISDIR(s.st_mode)?rmdir(p):unlink(p))?eno():1;}if(c==6)return ftruncate(h->fd,R64(i))?eno():1;if(c==0||c==5)return 1;die("SetFileInformationByHandle class %u",c);}
static U SetFileTime_(H*h,Q*c,Q*a,Q*w){return 1;} static U SystemTimeToFileTime_(W*s,Q*o){struct tm t={.tm_year=s[0]-1900,.tm_mon=s[1]-1,.tm_mday=s[3],.tm_hour=s[4],.tm_min=s[5],.tm_sec=s[6]};Q v=((Q)timegm(&t)+11644473600ull)*10000000+s[7]*10000;memcpy(o,&v,8);return 1;}
static U SystemTimeToTzSpecificLocalTime_(P z,W*u,W*l){Q f;SystemTimeToFileTime_(u,&f);systime(f,1,l);return 1;}
static int CompareFileTime_(Q*a,Q*b){return *a<*b?-1:*a>*b;}
static U GetComputerNameExA_(U t,char*o,U*n){if(*n<4){*n=4;err(234);return 0;}strcpy(o,"mac");*n=3;return 1;}
static U GetVolumeInformationW_(const W*r,W*n,U nc,U*ser,U*mx,U*fl,W*fs,U fc){if(n&&nc)*n=0;if(ser)*ser=1;if(mx)*mx=255;if(fl)*fl=0;if(fs)outw("NTFS",fs,fc);return 1;}
static U GetSystemPowerStatus_(uint8_t*p){memset(p,0,12);p[0]=1;p[1]=128;p[2]=255;return 1;}
static U GetLogicalProcessorInformation_(uint8_t*b,U*n){int c=8;size_t z=4;sysctlbyname("hw.ncpu",&c,&z,0,0);U need=32*c;if(*n<need){*n=need;err(122);return 0;}memset(b,0,need);for(int i=0;i<c;i++)R64(b+32*i)=1ull<<i;*n=need;return 1;}
static U GetExitCodeThread_(H*h,U*c){*c=h->n?h->code:259;return 1;} static U GetPriorityClass_(P h){return 0x20;}
static U SleepEx_(U ms,U a){Sleep_(ms);return 0;} static U timeGetDevCaps_(U*c,U n){c[0]=1;c[1]=1000;return 0;}
static P GetConsoleWindow_(void){return 0;} static U zero(void){return 0;}
static U ExpandEnvironmentStringsW_(const W*s,W*o,U c){U n=wl(s)+1;if(n<=c)memcpy(o,s,n*2);return n;}
static U VirtualQuery_(P a,Q*o,size_t n){Q p=(Q)a&~0xfffull;memset(o,0,48);o[0]=p;o[1]=p;R32(o+2)=4;o[3]=0x1000;R32(o+4)=0x1000;R32((char*)o+36)=4;R32(o+5)=0x20000;Q ba,bn;if(vmfind(p,&ba,&bn)){o[1]=ba;o[3]=ba+bn-p;}return 48;} // blocks from VirtualAlloc: the rest of the block, as the script engine releases by these sizes
static U CoCreateGuid_(P g){arc4random_buf(g,16);return 0;} static P CoTaskMemAlloc_(size_t n){return malloc(n?n:1);}
static U FormatMessage_(U f,P s,U id,U l,P b,U n,P a){return 0;}
static U GetDateFormatW_(U l,U f,W*st,const W*fm,W*o,int c){W n[8];if(!st){systime(ft(),1,n);st=n;}char b[32];snprintf(b,32,"%02d/%02d/%04d",st[1],st[3],st[0]);U k=strlen(b)+1;if(c)u8to16(b,k,o,c);return k;}
static U GetTimeFormatW_(U l,U f,W*st,const W*fm,W*o,int c){W n[8];if(!st){systime(ft(),1,n);st=n;}char b[32];snprintf(b,32,"%02d:%02d:%02d",st[4],st[5],st[6]);U k=strlen(b)+1;if(c)u8to16(b,k,o,c);return k;}
// Folder watching is accepted but never reports a change (only used for live editing).
// Folder watches never report a change, but they can be cancelled: the request is then marked cancelled and its event set.
static struct{P h;Q*ov;}watch[256]; static pthread_mutex_t WM=PTHREAD_MUTEX_INITIALIZER;
static U ReadDirectoryChangesW_(P h,P b,U n,U sub,U f,U*r,Q*ov,P cb){if(ov){ov[0]=0x103;int k=-1;pthread_mutex_lock(&WM);for(int i=0;i<256;i++){if(watch[i].ov==ov){k=i;break;}if(!watch[i].ov&&k<0)k=i;}if(k>=0){watch[k].h=h;watch[k].ov=ov;}pthread_mutex_unlock(&WM);if(k<0)note("too many folder watches");}err(0);return 1;}
static U GetOverlappedResult_(H*h,Q*ov,U*n,U w){if(ov[0]==0x103){if(w)die("waiting forever on a folder watch");err(996);return 0;}if(ov[0]==0xC0000120){*n=0;err(995);return 0;}*n=ov[1];return 1;} static U CancelIo_(P h){pthread_mutex_lock(&WM);for(int i=0;i<256;i++)if(watch[i].ov&&watch[i].h==h){Q*ov=watch[i].ov;watch[i].ov=0;ov[0]=0xC0000120;ov[1]=0;H*e=(H*)(ov[3]&~1ull);if(e)SetEvent_(e);}pthread_mutex_unlock(&WM);return 1;}
// I/O completion ports: posted packets only
typedef struct pk{struct pk*nx;U n;Q key;P ov;}PK;
static P CreateIoCompletionPort_(P f,H*p,Q key,U n){return p?p:nh(99);}
static U PostQueuedCompletionStatus_(H*p,U n,Q key,P ov){PK*k=calloc(1,sizeof*k);k->n=n;k->key=key;k->ov=ov;pthread_mutex_lock(&HM);PK**t=(PK**)&p->arg;while(*t)t=&(*t)->nx;*t=k;p->n++;pthread_cond_broadcast(&HC);pthread_mutex_unlock(&HM);return 1;}
static U GetQueuedCompletionStatus_(H*p,U*n,Q*key,P*ov,U ms){Q d=dl(ms);pthread_mutex_lock(&HM);while(!p->arg){Q t=clock_gettime_nsec_np(CLOCK_UPTIME_RAW);if(d!=~0ull&&t>=d){pthread_mutex_unlock(&HM);*ov=0;err(258);return 0;}if(d==~0ull)pthread_cond_wait(&HC,&HM);else{struct timespec s={(d-t)/1000000000,(d-t)%1000000000};pthread_cond_timedwait_relative_np(&HC,&HM,&s);}}
  PK*k=p->arg;p->arg=k->nx;p->n--;pthread_mutex_unlock(&HM);*n=k->n;*key=k->key;*ov=k->ov;free(k);return 1;}
static U GetAdaptersInfo_(P a,U*n){return 232;} static U GetAdaptersAddresses_(U f,U fl,P r,P a,U*n){return 232;} // no adapters reported
// ---- GDI: only enough for font setup; glyphs are blank until a CoreText version replaces this
static P gdiobj(void){return nh(98);}
static U GetTextMetricsW_(P dc,U*m){memset(m,0,60);m[0]=16;m[1]=13;m[2]=3;m[5]=8;m[6]=16;m[7]=400;return 1;}
static U GetTextExtentPoint32W_(P dc,const W*s,int n,int*z){z[0]=8*n;z[1]=16;return 1;}
static U GetGlyphOutlineW_(P dc,U c,U f,U*g,U n,P b,P m){memset(g,0,20);g[0]=1;g[1]=1;R16(g+4)=8;if(f==1)return 0;if(!b)return 4;memset(b,0,n);return 4;}
// ---- display queries: one 1920x1080 screen. Window creation stays trapped until the Cocoa window exists.
static P MonitorFromPoint_(Q p,U f){return fakemod+128;} extern int dsp_mode(U i,int*o); extern void dsp_rect(int work,int*r); // display.inc
static int GetSystemMetrics_(U i){int r[4];dsp_rect(0,r);return i==0||i==16||i==78?r[2]:i==1||i==17||i==79?r[3]:i==80?1:0;}
static U monitorinfo(P m,U*o,int wide){U n=o[0];dsp_rect(0,(int*)o+1);dsp_rect(1,(int*)o+5);o[9]=1;if(n>40){if(wide)outw("\\\\.\\DISPLAY1",(W*)(o+10),32);else strcpy((char*)(o+10),"\\\\.\\DISPLAY1");}return 1;}
static U GetMonitorInfoW_(P m,U*o){return monitorinfo(m,o,1);} static U GetMonitorInfoA_(P m,U*o){return monitorinfo(m,o,0);}
static U EnumDisplayMonitors_(P dc,P r,U(*cb)(P,P,P,Q),Q a){int rc[4];dsp_rect(0,rc);cb(fakemod+128,0,rc,a);return 1;}
static U EnumDisplaySettingsW_(const W*n,U i,uint8_t*d){int m[3];if(!dsp_mode(i,m))return 0;R32(d+168)=32;R32(d+172)=m[0];R32(d+176)=m[1];R32(d+184)=m[2];return 1;}
static U EnumDisplaySettingsA_(const char*n,U i,uint8_t*d){int m[3];if(!dsp_mode(i,m))return 0;R32(d+104)=32;R32(d+108)=m[0];R32(d+112)=m[1];R32(d+120)=m[2];return 1;}
static U GetDeviceCaps_(P dc,int i){return i==88||i==90?96:i==8?GetSystemMetrics_(0):i==10?GetSystemMetrics_(1):i==12?32:i==14?1:0;}
static U MessageBoxA_(P h,const char*t,const char*c,U f){note("message box [%s]: %s",c?c:"",t?t:"");return 1;} static U MessageBoxW_(P h,const W*t,const W*c,U f){note("message box [%s]: %s",n8(c),n8(t));return 1;}
// ---- keyboard lookups: US layout, letters and digits
static const char SC[]="\0\0331234567890-=\b\tQWERTYUIOP[]\r\0ASDFGHJKL;'`\0\\ZXCVBNM,./\0*\0 ";
static U ch2vk(U c){static const char a[]="-=[];'`\\,./*";static const uint8_t v[]={0xbd,0xbb,0xdb,0xdd,0xba,0xde,0xc0,0xdc,0xbc,0xbe,0xbf,0x6a};for(int i=0;a[i];i++)if((U)a[i]==c)return v[i];return c;}
static U MapVirtualKeyW_(U c,U t){if(!c)return 0;if(t==1||t==3)return c<sizeof SC-1?ch2vk((uint8_t)SC[c]):0;for(U i=1;i<sizeof SC-1;i++)if(ch2vk((uint8_t)SC[i])==c)return t==2?(c==0x6a?'*':c==8||c==9||c==13||c==27?c:(uint8_t)SC[i]):t==0||t==4?i:0;return 0;}
static int ToAscii_(U vk,U sc,uint8_t*ks,W*o,U f){int sh=ks&&(ks[16]&0x80);if(vk>='A'&&vk<='Z'){*o=sh?vk:vk+32;return 1;}if(vk>='0'&&vk<='9'){*o=sh?")!@#$%^&*("[vk-'0']:vk;return 1;}if(vk==' '){*o=vk;return 1;}
  static const uint8_t v[]={0xbd,0xbb,0xdb,0xdd,0xba,0xde,0xc0,0xdc,0xbc,0xbe,0xbf};for(int k=0;k<11;k++)if(v[k]==vk){*o=(uint8_t)(sh?"_+{}:\"~|<>?":"-=[];'`\\,./")[k];return 1;}return 0;}
static U GetModuleHandleExA_(U f,const char*n,P*o){if(f&4){Q a=(Q)n-(Q)img;*o=a<isz?img:0;return *o!=0;}*o=GetModuleHandleA_(n);return *o!=0;}
static P CreateNamedPipeW_(const W*n,U a,U b,U c,U d,U e,U f,P s){note("named pipe refused: %s",n8(n));err(5);return (P)-1;} static U WaitNamedPipeW_(const W*n,U t){err(2);return 0;}
// ---- DirectX does not exist here; the engine falls through to the native Metal device
static U CreateDXGIFactory1_(P iid,P*o){if(o)*o=0;return 0x887a0004;} static U CreateDXGIFactory2_(U f,P iid,P*o){if(o)*o=0;return 0x887a0004;}
static U D3D11CreateDevice_(P a,U t,P m,U f,P l,U n,U v,P*d,U*fl,P*c){if(d)*d=0;if(c)*c=0;return 0x887a0004;}
// ---- Chromium is off: text helpers work, everything that would need a browser returns "none"
typedef struct{char*s;size_t n;void(*d)(char*);}CS; static void csfree(char*p){free(p);}
static void cef_string_utf8_clear_(CS*c){if(!c)return;if(c->d&&c->s)c->d(c->s);memset(c,0,sizeof*c);}
static int cef_string_utf8_set_(const char*s,size_t n,CS*o,int copy){cef_string_utf8_clear_(o);if(!s||!n)return 1;if(copy){o->s=malloc(n+1);memcpy(o->s,s,n);o->s[n]=0;o->d=csfree;}else o->s=(char*)s;o->n=n;return 1;}
static int cef_string_utf8_cmp_(const CS*a,const CS*b){size_t m=a->n<b->n?a->n:b->n;int r=m?memcmp(a->s,b->s,m):0;return r?r:a->n<b->n?-1:a->n>b->n;}
static void cef_string_userfree_utf8_free_(CS*c){cef_string_utf8_clear_(c);free(c);}
static int GetLocaleInfoA_(U lc,U ty,char*o,int n){ty&=0xffff;const char*s=ty==0x59?"en":ty==0x5a?"US":ty==0x5c?"en-US":ty==0x1001?"English":ty==0x1002?"United States":ty==2?"English (United States)":ty==0xe?".":ty==0xf?",":0;
  if(!s){note("GetLocaleInfoA type 0x%x not known",ty);err(1004);return 0;}int l=strlen(s)+1;if(!n)return l;if(n<l){err(122);return 0;}memcpy(o,s,l);return l;}
