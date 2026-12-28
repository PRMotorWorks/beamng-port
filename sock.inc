// ---- Network calls (Winsock) on Mac sockets. Only this Mac: listening is moved to 127.0.0.1, connecting and looking up any other address fails.
// The UI server (port `uiport`) runs commands for whoever connects, so it only answers the port's own web view, which carries `uitoken` in its user agent.
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
int uiport; char uitoken[40]; volatile int uilistening;
typedef struct{Q s;P ev;U want,seen;int listening,ui,checked;}SK; static SK sks[1024]; static pthread_mutex_t SKM=PTHREAD_MUTEX_INITIALIZER;
static U werr(int e){static const struct{int m;U w;}t[]={{EAGAIN,10035},{EINPROGRESS,10035},{EALREADY,10037},{ENOTSOCK,10038},{EMSGSIZE,10040},{EOPNOTSUPP,10045},{EAFNOSUPPORT,10047},{EADDRINUSE,10048},{EADDRNOTAVAIL,10049},{ENETUNREACH,10051},{ECONNABORTED,10053},{ECONNRESET,10054},{EPIPE,10054},{ENOBUFS,10055},{EISCONN,10056},{ENOTCONN,10057},{ETIMEDOUT,10060},{ECONNREFUSED,10061},{EHOSTUNREACH,10065},{EBADF,10038},{EINTR,10004},{EACCES,10013}};for(size_t i=0;i<sizeof t/sizeof*t;i++)if(t[i].m==e)return t[i].w;return 10022;}
static int serr(void){err(werr(errno));return -1;}
static SK*sk(Q s){return s<1024?&sks[s]:0;} static void snew(int f){int on=1;setsockopt(f,SOL_SOCKET,SO_NOSIGPIPE,&on,4);fcntl(f,F_SETFD,FD_CLOEXEC);if(f<1024)sks[f]=(SK){.s=f};}
static int toaddr(const uint8_t*w,int n,struct sockaddr_storage*o,socklen_t*z){memset(o,0,sizeof*o);int f=R16(w);if(f==2&&n>=16){memcpy(o,w,16);o->ss_len=*z=16;o->ss_family=AF_INET;return 1;}if(f==23&&n>=28){memcpy(o,w,28);o->ss_len=*z=28;o->ss_family=AF_INET6;return 1;}return 0;}
static void fromaddr(const struct sockaddr_storage*a,uint8_t*w,int*n){if(!w||!n)return;int z=a->ss_family==AF_INET6?28:16;if(*n<z)z=*n;memcpy(w,a,z);R16(w)=a->ss_family==AF_INET6?23:2;*n=z;}
static int local(const struct sockaddr_storage*a){if(a->ss_family==AF_INET)return ((uint8_t*)&((struct sockaddr_in*)a)->sin_addr)[0]==127;return IN6_IS_ADDR_LOOPBACK(&((struct sockaddr_in6*)a)->sin6_addr);}
static Q s_socket(int f,int t,int p){int s=socket(f==23?AF_INET6:f,t,p);if(s<0){serr();return ~0ull;}snew(s);return s;} static Q WSASocketW_(int f,int t,int p,P i,U g,U fl){return s_socket(f,t,p);}
static int s_bind(Q s,uint8_t*a,int n){struct sockaddr_storage x;socklen_t z;if(!toaddr(a,n,&x,&z)){err(10014);return -1;}if(!local(&x)){if(x.ss_family==AF_INET)((struct sockaddr_in*)&x)->sin_addr.s_addr=htonl(INADDR_LOOPBACK);else ((struct sockaddr_in6*)&x)->sin6_addr=in6addr_loopback;}return bind(s,(P)&x,z)?serr():0;}
static int s_listen(Q s,int n){if(n<=0||n>128)n=128;if(listen(s,n))return serr();struct sockaddr_in a;socklen_t z=sizeof a;getsockname(s,(P)&a,&z);SK*k=sk(s);if(k){k->listening=1;k->ui=uiport&&ntohs(a.sin_port)==uiport;if(k->ui)uilistening=1;}note("network: listening on this Mac only, port %d",ntohs(a.sin_port));return 0;}
static Q s_accept(Q s,uint8_t*a,int*n){struct sockaddr_storage x;socklen_t z=sizeof x;int f=accept(s,(P)&x,&z);if(f<0){serr();return ~0ull;}snew(f);SK*k=sk(s),*c=sk(f);if(k&&c)c->ui=k->ui;fromaddr(&x,a,n);return f;}
static int s_connect(Q s,uint8_t*a,int n){struct sockaddr_storage x;socklen_t z;if(!toaddr(a,n,&x,&z)){err(10014);return -1;}if(!local(&x)){err(10051);return -1;}return connect(s,(P)&x,z)?serr():0;}
static int s_close(Q s){SK*k=sk(s);if(k)memset(k,0,sizeof*k);return close(s)?serr():0;} static int s_shutdown(Q s,int h){return shutdown(s,h)?serr():0;}
static void rearm(Q s,U b){SK*k=sk(s);if(k)k->seen&=~b;}
static int guard(Q s){SK*k=sk(s);if(!k||!k->ui||k->checked)return 1;char b[8192];ssize_t n=recv(s,b,sizeof b-1,MSG_PEEK);if(n<=0)return 1;b[n]=0;for(ssize_t i=0;i<n;i++)if(!b[i])b[i]=1;if(strstr(b,uitoken)){k->checked=1;return 1;}if(!strstr(b,"\r\n\r\n")&&n<(ssize_t)sizeof b-1)return 2;static int said;if(said++<5)note("network: a stranger tried to reach the UI server and was turned away");return 0;}
static int s_recv(Q s,P b,int n,int f){if(n>0){int g=guard(s);if(!g){shutdown(s,SHUT_RDWR);err(10054);return -1;}if(g==2){err(10035);return -1;}}rearm(s,1);ssize_t r=recv(s,b,n,f&3);return r<0?serr():(int)r;}
static int s_send(Q s,P b,int n,int f){rearm(s,2);ssize_t r=send(s,b,n,f&1);return r<0?serr():(int)r;}
static int s_recvfrom(Q s,P b,int n,int f,uint8_t*a,int*an){rearm(s,1);struct sockaddr_storage x;socklen_t z=sizeof x;ssize_t r=recvfrom(s,b,n,f&3,(P)&x,&z);if(r<0)return serr();if(z)fromaddr(&x,a,an);return (int)r;}
static int s_sendto(Q s,P b,int n,int f,uint8_t*a,int an){if(!a)return s_send(s,b,n,f);struct sockaddr_storage x;socklen_t z;if(!toaddr(a,an,&x,&z)||!local(&x)){err(10051);return -1;}ssize_t r=sendto(s,b,n,0,(P)&x,z);return r<0?serr():(int)r;}
typedef struct{U n,pad;char*b;}WB;
static int WSASend_(Q s,WB*b,U c,U*d,U f,P ov,P cb){if(ov){err(10045);return -1;}U t=0;for(U i=0;i<c;i++){int r=s_send(s,b[i].b,b[i].n,0);if(r<0){if(t)break;return -1;}t+=r;if((U)r<b[i].n)break;}if(d)*d=t;return 0;}
static int WSARecv_(Q s,WB*b,U c,U*d,U*f,P ov,P cb){if(ov){err(10045);return -1;}U t=0;for(U i=0;i<c;i++){int r=s_recv(s,b[i].b,b[i].n,0);if(r<0){if(t)break;return -1;}t+=r;if((U)r<b[i].n)break;}if(d)*d=t;return 0;}
static int WSARecvFrom_(Q s,WB*b,U c,U*d,U*f,uint8_t*a,int*an,P ov,P cb){if(ov||c<1){err(10045);return -1;}int r=s_recvfrom(s,b->b,b->n,0,a,an);if(r<0)return -1;if(d)*d=r;return 0;} static int WSASendTo_(Q s,WB*b,U c,U*d,U f,uint8_t*a,int an,P ov,P cb){if(ov||c<1){err(10045);return -1;}int r=s_sendto(s,b->b,b->n,0,a,an);if(r<0)return -1;if(d)*d=r;return 0;}
static int s_setopt(Q s,int l,int o,P v,int n){if(l==0xffff&&(o==0x1005||o==0x1006)){struct timeval t={R32(v)/1000,R32(v)%1000*1000};return setsockopt(s,SOL_SOCKET,o,&t,sizeof t)?serr():0;}if(l==0xffff&&o==~4)return 0;if(l==6&&o!=1)return 0;if(l==0xffff&&o==0x80){struct linger x={R16(v),R16((char*)v+2)};setsockopt(s,l,o,&x,sizeof x);return 0;}int x=n>=4?(int)R32(v):R8(v);return setsockopt(s,l,o,&x,4)?serr():0;}
static int s_getopt(Q s,int l,int o,P v,int*n){int x=0;socklen_t z=4;if(l==0xffff&&o==0x3008)return err(10042),-1;if(getsockopt(s,l,o,&x,&z))return serr();if(l==0xffff&&o==0x1007&&x)x=werr(x);if(*n>=4)R32(v)=x;return 0;}
static int s_ioctl(Q s,U c,U*v){if(c==0x8004667e){int f=fcntl(s,F_GETFL);return fcntl(s,F_SETFL,*v?f|O_NONBLOCK:f&~O_NONBLOCK)<0?serr():0;}if(c==0x4004667f){int x;if(ioctl(s,FIONREAD,&x))return serr();*v=x;return 0;}err(10022);return -1;} static int WSAIoctl_(Q s,U c,P a,U an,P b,U bn,U*r,P ov,P cb){if(r)*r=0;if(c==0x98000004)return 0;err(10045);return -1;}
static int s_name(Q s,uint8_t*a,int*n){struct sockaddr_storage x;socklen_t z=sizeof x;if(getsockname(s,(P)&x,&z))return serr();fromaddr(&x,a,n);return 0;} static int s_peer(Q s,uint8_t*a,int*n){struct sockaddr_storage x;socklen_t z=sizeof x;if(getpeername(s,(P)&x,&z))return serr();fromaddr(&x,a,n);return 0;}
static int s_hostname(char*b,int n){snprintf(b,n,"localhost");return 0;}
typedef struct{U n,pad;Q s[64];}FS; static int s_isset(Q s,FS*f){for(U i=0;i<f->n;i++)if(f->s[i]==s)return 1;return 0;}
static int WSAPoll_(uint8_t*p,U n,int ms){struct pollfd s[64],*f=n>64?malloc(n*sizeof*f):s;for(U i=0;i<n;i++){U e=R16(p+16*i+8);Q h=R64(p+16*i);f[i]=(struct pollfd){h>1<<20?-1:(int)h,(e&0x300?POLLIN:0)|(e&0x10?POLLOUT:0),0};}int r=poll(f,n,ms);if(r<0){serr();if(f!=s)free(f);return -1;}
  for(U i=0;i<n;i++){U e=f[i].revents,w=R16(p+16*i+8);R16(p+16*i+10)=(e&POLLIN?w&0x300:0)|(e&POLLOUT?0x10:0)|(e&POLLERR?1:0)|(e&POLLHUP?2:0)|(e&POLLNVAL?4:0);}if(f!=s)free(f);return r;}
static int s_select(int n,FS*r,FS*w,FS*x,int*tv){struct pollfd f[192];FS*l[3]={r,w,x};int k=0;for(int j=0;j<3;j++)if(l[j])for(U i=0;i<l[j]->n;i++)f[k++]=(struct pollfd){(int)l[j]->s[i],j==0?POLLIN:j==1?POLLOUT:POLLPRI,0};int q=poll(f,k,tv?tv[0]*1000+(tv[1]+999)/1000:-1);if(q<0)return serr();int t=0;k=0;
  for(int j=0;j<3;j++)if(l[j]){U m=0,c=l[j]->n;for(U i=0;i<c;i++,k++)if(f[k].revents&(j==0?POLLIN|POLLHUP|POLLERR:j==1?POLLOUT|POLLERR:POLLPRI|POLLERR))l[j]->s[m++]=l[j]->s[i];l[j]->n=m;t+=m;}return t;}
// events tied to sockets: a small thread watches them. Bits: read 1, write 2, accept 8, connect 16, close 32
static P WSACreateEvent_(void){return CreateEventW_(0,1,0,0);} static U WSACloseEvent_(P h){return CloseHandle_(h);} static U WSAResetEvent_(P h){return ResetEvent_(h);} static U WSAWaitForMultipleEvents_(U n,P*h,U all,U ms,U al){return WaitForMultipleObjects_(n,(H**)h,all,ms);}
static void*skwatch(void*x){pthread_setname_np("network events");for(;;){struct pollfd f[256];SK*w[256];int n=0;pthread_mutex_lock(&SKM);for(int i=0;i<1024&&n<256;i++){SK*k=sks+i;if(!k->ev)continue;U left=k->want&~k->seen;short e=(left&(1|8|32)?POLLIN:0)|(left&(2|16)?POLLOUT:0);if(!e)continue;f[n]=(struct pollfd){(int)k->s,e,0};w[n++]=k;}pthread_mutex_unlock(&SKM);
  if(poll(f,n,5)<=0)continue;pthread_mutex_lock(&SKM);for(int i=0;i<n;i++){SK*k=w[i];if(!k->ev||(int)k->s!=f[i].fd)continue;U b=0;if(f[i].revents&POLLIN)b|=k->listening?8:1;if(f[i].revents&POLLOUT)b|=2|16;if(f[i].revents&(POLLHUP|POLLERR))b|=32;b&=k->want&~k->seen;if(b){k->seen|=b;SetEvent_(k->ev);}}pthread_mutex_unlock(&SKM);}return 0;}
static int WSAEventSelect_(Q s,P h,U m){static int on;SK*k=sk(s);if(!k){err(10038);return -1;}pthread_mutex_lock(&SKM);k->s=s;k->ev=m?h:0;k->want=m;k->seen=0;if(!on){on=1;pthread_t t;pthread_create(&t,0,skwatch,0);pthread_detach(t);}pthread_mutex_unlock(&SKM);int f=fcntl(s,F_GETFL);fcntl(s,F_SETFL,f|O_NONBLOCK);return 0;}
static int WSAEnumNetworkEvents_(Q s,P h,U*o){SK*k=sk(s);memset(o,0,44);if(!k)return 0;pthread_mutex_lock(&SKM);o[0]=k->seen;if(h)ResetEvent_(h);pthread_mutex_unlock(&SKM);return 0;}
// names: only this Mac and plain numbers
typedef struct AI{int flags,family,type,proto;size_t len;char*name;uint8_t*addr;struct AI*next;}AI;
static void freeaddrinfo_(AI*a){while(a){AI*n=a->next;free(a->addr);free(a);a=n;}}
static int getaddrinfo_(const char*h,const char*v,AI*q,AI**r){*r=0;struct addrinfo m={0},*x;m.ai_flags=AI_NUMERICHOST|(q&&q->flags&1?AI_PASSIVE:0);m.ai_family=q?q->family==23?AF_INET6:q->family:0;m.ai_socktype=q?q->type:0;m.ai_protocol=q?q->proto:0;if(h&&!strcasecmp(h,"localhost"))h=m.ai_family==AF_INET6?"::1":"127.0.0.1";if(getaddrinfo(h,v,&m,&x)){err(11001);return 11001;}
  AI**t=r;for(struct addrinfo*i=x;i;i=i->ai_next){AI*a=calloc(1,sizeof*a);int z=28;a->addr=calloc(1,32);fromaddr((P)i->ai_addr,a->addr,&z);a->family=i->ai_family==AF_INET6?23:2;a->type=i->ai_socktype;a->proto=i->ai_protocol;a->len=z;*t=a;t=&a->next;}freeaddrinfo(x);return 0;}
static int getnameinfo_(uint8_t*a,int n,char*h,U hn,char*v,U vn,int f){struct sockaddr_storage x;socklen_t z;if(!toaddr(a,n,&x,&z))return 10047;return getnameinfo((P)&x,z,h,hn,v,vn,NI_NUMERICHOST|NI_NUMERICSERV)?11001:0;}
static const char*inet_ntop_(int f,P a,char*b,size_t n){return inet_ntop(f==23?AF_INET6:f,a,b,(socklen_t)n);} static int inet_pton_(int f,const char*s,P a){return inet_pton(f==23?AF_INET6:f,s,a);} static U s_inetaddr(const char*s){return inet_addr(s);} static char*s_ntoa(U a){static __thread char b[20];struct in_addr i={a};inet_ntop(AF_INET,&i,b,20);return b;}
static P s_none(void){err(11001);return 0;} static int s_bad(void){err(10022);return -1;} static U if_nametoindex_(const char*n){return 0;}
#define SO(n,f) {"WS2_32.dll!#" #n,f}
#define SOCKS SO(1,s_accept),SO(2,s_bind),SO(3,s_close),SO(4,s_connect),SO(5,s_peer),SO(6,s_name),SO(7,s_getopt),SO(10,s_ioctl),SO(11,s_inetaddr),SO(12,s_ntoa),SO(13,s_listen),SO(16,s_recv),SO(17,s_recvfrom),SO(18,s_select),SO(19,s_send),SO(20,s_sendto),SO(21,s_setopt),SO(22,s_shutdown),SO(23,s_socket),SO(51,s_none),SO(52,s_none),SO(53,s_none),SO(57,s_hostname),SO(151,s_isset),\
 F(WSASocketW),F(WSASend),F(WSARecv),F(WSASendTo),F(WSARecvFrom),F(WSAPoll),F(WSAIoctl),F(WSACreateEvent),F(WSACloseEvent),F(WSAResetEvent),F(WSAWaitForMultipleEvents),F(WSAEventSelect),F(WSAEnumNetworkEvents),F(getaddrinfo),F(freeaddrinfo),F(getnameinfo),F(inet_ntop),F(inet_pton),F(if_nametoindex),{"WSAStringToAddressW",s_bad},{"WSAAddressToStringW",s_bad},
