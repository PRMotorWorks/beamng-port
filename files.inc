// ---- files. C:\BeamNG is the game folder (read-only); all other paths live in sandbox/drive_c.
#include <copyfile.h>
#include <fcntl.h>
#include <dirent.h>
#include <limits.h>
#include <fnmatch.h>
#include <sys/stat.h>
#include <sys/mount.h>
static char cwd[1024]="C:\\BeamNG";
static void fullpath(const char*p,char*o){ // absolute, backslashes, dots resolved
  char t[4096]; if(!strncmp(p,"\\\\?\\",4)||!strncmp(p,"\\\\.\\",4))p+=4;
  if(p[0]&&p[1]==':')snprintf(t,sizeof t,"%s",p);else if(*p=='\\'||*p=='/')snprintf(t,sizeof t,"C:%s",p);else snprintf(t,sizeof t,"%s\\%s",cwd,p);
  int n=2;o[0]=t[0];o[1]=':';size_t L=strlen(t);int tail=L>2&&(t[L-1]=='\\'||t[L-1]=='/');
  for(char*c=t+2,*sv,*k=strtok_r(c,"\\/",&sv);k;k=strtok_r(0,"\\/",&sv)){if(!strcmp(k,"."))continue;if(!strcmp(k,"..")){while(n>2&&o[n-1]!='\\')n--;if(n>2)n--;continue;}n+=sprintf(o+n,"\\%s",k);}
  if(n==2||tail)o[n++]='\\';o[n]=0;}
static int host(const char*p,char*o){char f[4096];fullpath(p,f);int g=!strncasecmp(f+2,"\\BeamNG",7)&&(!f[9]||f[9]=='\\');
  if(g)snprintf(o,4096,"%s%s",gamedir,f+9);else snprintf(o,4096,"drive_%c%s",f[0]|32,f+2);for(char*c=o+(g?strlen(gamedir):0);*c;c++)if(*c=='\\')*c='/';return g;}
static void mkparents(char*p){for(char*c=p+1;*c;c++)if(*c=='/'){*c=0;mkdir(p,0755);*c='/';}}
static U eno(void){U e=errno==ENOENT?2:errno==ENOTDIR?3:errno==EEXIST?183:errno==ENOTEMPTY?145:5;err(e);return 0;}
static Q wt(struct timespec t){return (Q)t.tv_sec*10000000+t.tv_nsec/100+116444736000000000ull;}
static U attr(struct stat*s){return S_ISDIR(s->st_mode)?0x10:0x80;}
static void times(uint8_t*o,struct stat*s){Q t=wt(s->st_birthtimespec);memcpy(o,&t,8);t=wt(s->st_atimespec);memcpy(o+8,&t,8);t=wt(s->st_mtimespec);memcpy(o+16,&t,8);}
// Corrections to the game's own scripts, applied to a private copy as the file is opened. The install is never changed.
// Each replacement keeps the same length, so the size the engine already asked for stays right.
static struct{const char*file,*from,*to;}FIX[]={
 // error message joins text with a true/false value; that crash stops the first frame before canvas:showWindow()
 {"/lua/ge/extensions/core/settings/audio.lua","..audioProviderName..' '..useHardware );","..tostring(audioProviderName)         );"},
};
static int fixed(const char*h,int fd){size_t hl=strlen(h);for(size_t i=0;i<sizeof FIX/sizeof*FIX;i++){size_t l=strlen(FIX[i].file);if(hl<l||strcasecmp(h+hl-l,FIX[i].file))continue;
  size_t a=strlen(FIX[i].from);if(a!=strlen(FIX[i].to))die("script fix changes length");struct stat t;fstat(fd,&t);char*b=malloc(t.st_size+1);if(pread(fd,b,t.st_size,0)!=t.st_size){free(b);return fd;}b[t.st_size]=0;
  char*p=strstr(b,FIX[i].from);if(!p){note("script fix no longer matches %s",FIX[i].file);free(b);return fd;}memcpy(p,FIX[i].to,a);
  char tn[]="/tmp/bngfixXXXXXX";int n=mkstemp(tn);if(n<0){free(b);return fd;}unlink(tn);if(write(n,b,t.st_size)!=t.st_size)die("script fix: write failed");lseek(n,0,SEEK_SET);free(b);close(fd);note("applied script fix to %s",FIX[i].file);return n;}return fd;}
static P openf(const char*n,U acc,U disp,U fl){char h[4096];if(!strncasecmp(n,"\\\\.\\",4)||!strcasecmp(n,"CONOUT$")||!strcasecmp(n,"CONIN$")){err(2);return (P)-1;}
  int g=host(n,h),wr=(acc&0x50000116)!=0;if(g&&(wr||disp==1||disp==2||disp==5)){note("refused write to game file %s",n);err(5);return (P)-1;}
  struct stat s;int ex=!stat(h,&s);if(ex&&S_ISDIR(s.st_mode)&&!(fl&0x02000000)){err(5);return (P)-1;}
  if(!ex&&!g&&disp!=3&&disp!=5)mkparents(h);
  int f=(wr?O_RDWR:O_RDONLY)|O_CLOEXEC|(disp==1?O_CREAT|O_EXCL:disp==2?O_CREAT|O_TRUNC:disp==4?O_CREAT:disp==5?O_TRUNC:0);if(disp==2&&!wr)f=(f&~O_ACCMODE)|O_RDWR;
  int fd=open(h,f,0644);if(fd<0){eno();if(disp==1&&errno==EEXIST)err(80);return (P)-1;}if((f&O_ACCMODE)==O_RDONLY)fd=fixed(h,fd);H*x=nh(FIL);x->fd=fd;x->arg=strdup(n);err(ex&&(disp==2||disp==4)?183:0);return x;}
static P CreateFileW_(const W*n,U a,U sh,P s,U d,U f,P t){return openf(n8(n),a,d,f);} static P CreateFileA_(const char*n,U a,U sh,P s,U d,U f,P t){return openf(n,a,d,f);}
static U ReadFile_(H*h,P b,U n,U*r,Q*ov){if(h->type!=FIL){if(r)*r=0;return 1;}ssize_t k;if(ov){k=pread(h->fd,b,n,ov[2]);ov[0]=0;ov[1]=k<0?0:k;}else k=read(h->fd,b,n);if(r)*r=k<0?0:k;if(k<0)return eno();if(ov&&!k&&n){err(38);return 0;}return 1;}
static U WriteFile_(H*h,P b,U n,U*w,Q*ov){ssize_t k;if(h->type==STD)k=write(h->fd?h->fd:1,b,n);else if(h->type!=FIL)die("WriteFile on handle type %d",h->type);else k=ov?pwrite(h->fd,b,n,ov[2]):write(h->fd,b,n);if(w)*w=k<0?0:k;return k<0?eno():1;}
static U SetFilePointerEx_(H*h,int64_t d,int64_t*o,U m){if(h->type!=FIL){err(6);return 0;}off_t r=lseek(h->fd,d,m);if(r<0){err(131);return 0;}if(o)*o=r;return 1;}
static U SetFilePointer_(H*h,int d,int*hi,U m){int64_t v=hi?((int64_t)*hi<<32)|(U)d:d,r;if(!SetFilePointerEx_(h,v,&r,m))return ~0u;if(hi)*hi=r>>32;err(0);return r;}
static U GetFileSizeEx_(H*h,int64_t*o){struct stat s;if(h->type!=FIL||fstat(h->fd,&s)){err(6);return 0;}*o=s.st_size;return 1;} static U GetFileSize_(H*h,U*hi){int64_t s;if(!GetFileSizeEx_(h,&s))return ~0u;if(hi)*hi=s>>32;err(0);return s;}
static U SetEndOfFile_(H*h){return !ftruncate(h->fd,lseek(h->fd,0,SEEK_CUR));} static U FlushFileBuffers_(H*h){return 1;}
static U attrs(const char*n){char h[4096];struct stat s;host(n,h);if(stat(h,&s)){eno();return ~0u;}return attr(&s);} static U GetFileAttributesW_(const W*n){return attrs(n8(n));}
static U GetFileAttributesExW_(const W*n,U l,uint8_t*o){char h[4096];struct stat s;host(n8(n),h);if(stat(h,&s))return eno();R32(o)=attr(&s);times(o+4,&s);R32(o+28)=s.st_size>>32;R32(o+32)=s.st_size;return 1;}
static U GetFileInformationByHandle_(H*h,uint8_t*o){struct stat s;if(h->type!=FIL||fstat(h->fd,&s)){err(6);return 0;}R32(o)=attr(&s);times(o+4,&s);R32(o+28)=s.st_dev;R32(o+32)=s.st_size>>32;R32(o+36)=s.st_size;R32(o+40)=s.st_nlink;R32(o+44)=s.st_ino>>32;R32(o+48)=s.st_ino;return 1;}
static U GetFileInformationByHandleEx_(H*h,U c,uint8_t*o,U n){struct stat s;if(h->type!=FIL||fstat(h->fd,&s)){err(6);return 0;}memset(o,0,n);if(c==0){times(o,&s);Q t=wt(s.st_ctimespec);memcpy(o+24,&t,8);R32(o+32)=attr(&s);}else if(c==1){R64(o)=s.st_blocks*512;R64(o+8)=s.st_size;R32(o+16)=s.st_nlink;o[21]=S_ISDIR(s.st_mode);}else if(c==9)R32(o)=attr(&s);else if(c==18){R64(o)=s.st_dev;R64(o+8)=s.st_ino;}else{err(87);return 0;}return 1;}
static U GetFinalPathNameByHandleW_(H*h,W*o,U c,U f){char p[4096],q[4200];fullpath(h->arg,p);snprintf(q,sizeof q,"\\\\?\\%s",p);int n=strlen(q);if((U)n+1>c)return n+1;u8to16(q,n+1,o,c);return n;}
typedef struct{DIR*d;char dir[4096],pat[512];}FD;
static U nextf(FD*f,uint8_t*o){struct dirent*e;while((e=readdir(f->d))){if(strcmp(f->pat,"*")&&strcmp(f->pat,"*.*")&&fnmatch(f->pat,e->d_name,FNM_CASEFOLD|FNM_NOESCAPE))continue;char p[5000];struct stat s;snprintf(p,sizeof p,"%s/%s",f->dir,e->d_name);if(stat(p,&s))continue;
  memset(o,0,592);R32(o)=attr(&s);times(o+4,&s);R32(o+28)=s.st_size>>32;R32(o+32)=s.st_size;u8to16(e->d_name,strlen(e->d_name)+1,(W*)(o+44),260);return 1;}err(18);return 0;}
static P FindFirstFileW_(const W*n,uint8_t*o){FD*f=calloc(1,sizeof*f);char h[4096];host(n8(n),h);char*s=strrchr(h,'/');if(!s){free(f);err(3);return (P)-1;}*s=0;strcpy(f->dir,h);snprintf(f->pat,512,"%s",s+1);if(!(f->d=opendir(h))){free(f);err(3);return (P)-1;}if(!nextf(f,o)){closedir(f->d);free(f);err(2);return (P)-1;}return f;}
static P FindFirstFileExW_(const W*n,U l,uint8_t*o,U op,P x,U fl){return FindFirstFileW_(n,o);} static U FindNextFileW_(FD*f,uint8_t*o){return nextf(f,o);} static U FindClose_(FD*f){closedir(f->d);free(f);return 1;}
static U CreateDirectoryW_(const W*n,P s){char h[4096];struct stat t;if(host(n8(n),h)){err(stat(h,&t)?5:183);return 0;}size_t L=strlen(h);if(h[L-1]=='/')h[L-1]=0;mkparents(h);return mkdir(h,0755)?eno():1;}
static U DeleteFileW_(const W*n){char h[4096];if(host(n8(n),h)){err(5);return 0;}return unlink(h)?eno():1;}
static U MoveFileExW_(const W*a,const W*b,U f){char x[4096],y[4096];struct stat s;if(host(n8(a),x)|host(n8(b),y)){err(5);return 0;}if(!(f&1)&&!stat(y,&s)){err(183);return 0;}return rename(x,y)?eno():1;}
static U outw(const char*s,W*o,U c){U n=strlen(s);if(n+1>c)return n+1;u8to16(s,n+1,o,c);return n;}
static U CopyFileW_(const W*a,const W*b,U keep){char x[4096],y[4096];struct stat s;host(n8(a),x);if(host(n8(b),y)){err(5);return 0;}if(keep&&!stat(y,&s)){err(80);return 0;}if(stat(x,&s))return eno();
  if(copyfile(x,y,0,COPYFILE_DATA))return eno();struct timespec m[2]={s.st_atimespec,s.st_mtimespec};utimensat(AT_FDCWD,y,m,0);return 1;}
static U GetFullPathNameW_(const W*n,U c,W*o,W**fp){char f[4096];fullpath(n8(n),f);U r=outw(f,o,c);if(fp&&r<c){*fp=0;for(U i=0;i<r;i++)if(o[i]=='\\')*fp=o[i+1]?o+i+1:0;}return r;}
static U GetCurrentDirectoryW_(U c,W*o){return outw(cwd,o,c);} static U SetCurrentDirectoryW_(const W*n){char f[4096];fullpath(n8(n),f);size_t L=strlen(f);if(L>3&&f[L-1]=='\\')f[L-1]=0;snprintf(cwd,sizeof cwd,"%s",f);return 1;}
static U GetTempPathW_(U c,W*o){return outw("C:\\temp\\",o,c);} static U GetSystemDirectoryW_(W*o,U c){return outw("C:\\windows\\system32",o,c);} static U GetSystemWindowsDirectoryW_(W*o,U c){return outw("C:\\windows",o,c);}
static U SHGetFolderPathW_(P w,U id,P t,U f,W*o){U k=id&0xff;outw(k==0x1c?"C:\\users\\port\\AppData\\Local":k==0x1a?"C:\\users\\port\\AppData\\Roaming":k==5?"C:\\users\\port\\Documents":"C:\\users\\port",o,260);char h[4096];host(n8(o),h);strcat(h,"/");mkparents(h);return 0;}
static U GetDiskFreeSpaceExW_(const W*n,Q*a,Q*t,Q*f){struct statfs s;statfs(".",&s);if(a)*a=(Q)s.f_bavail*s.f_bsize;if(t)*t=(Q)s.f_blocks*s.f_bsize;if(f)*f=(Q)s.f_bfree*s.f_bsize;return 1;} static U GetDriveTypeW_(const W*n){return 3;}
static P CreateFileMappingW_(H*h,P s,U pr,U hi,U lo,P n){if(pr&0xf0)die("executable file mapping");H*x=nh(MAP);x->fd=(int64_t)h==-1?-1:dup(h->fd);x->n=(Q)hi<<32|lo;x->man=pr;struct stat t;if(x->fd>=0&&!x->n&&!fstat(x->fd,&t))x->n=t.st_size;if(!x->n){free(x);err(1006);return 0;}err(0);return x;}
static struct{P b;size_t n;Q o;}V[4096]; static pthread_mutex_t VM_=PTHREAD_MUTEX_INITIALIZER;
static P MapViewOfFile_(H*h,U acc,U hi,U lo,size_t n){Q o=(Q)hi<<32|lo,b=o&~0x3fffull;if(!n)n=h->n-o;size_t m=n+(o-b);int w=acc&2;P r=mmap(0,m,PROT_READ|(w||acc&1?PROT_WRITE:0),h->fd<0?MAP_ANON|MAP_SHARED:acc&1?MAP_PRIVATE:MAP_SHARED,h->fd,h->fd<0?0:b);if(r==MAP_FAILED)return eno(),(P)0;
  pthread_mutex_lock(&VM_);int i=0;while(i<4096&&V[i].b)i++;if(i==4096)die("too many mapped views");V[i].b=(char*)r+(o-b);V[i].n=m;V[i].o=o-b;pthread_mutex_unlock(&VM_);return V[i].b;}
static U UnmapViewOfFile_(P p){pthread_mutex_lock(&VM_);for(int i=0;i<4096;i++)if(V[i].b==p){munmap((char*)p-V[i].o,V[i].n);V[i].b=0;break;}pthread_mutex_unlock(&VM_);return 1;}
static U CloseHandle_(H*h){if((int64_t)h<=0&&(int64_t)h>-16)return 1;if(h->type==FIL||h->type==MAP){if(h->fd>=0)close(h->fd);if(h->type==FIL)free(h->arg);h->type=0;free(h);}return 1;}
static U AreFileApisANSI_(void){return 1;}
// ---- registry is empty; COM starts but offers no classes
static U RegOpen_(P k,P n,U o,U a,P*r){if(r)*r=0;return 2;} static U RegQuery_(void){return 2;}
static U CoInit_(void){return 0;} extern U audio_create(P,P,P*);extern void(*audio_event)(P);U PropVariantClear_(uint8_t*);static void sndev(P h){SetEvent_(h);} static U CoCreateInstance_(P c,P o,U x,P i,P*r){*r=0;audio_event=sndev;return audio_create(c,i,r);}
