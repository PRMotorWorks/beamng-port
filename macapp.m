// The program inside BeamNG.app: finds the game (checks Steam first, then asks), sends the output to a log file and runs run.sh.
// Hold Option while it starts to choose another folder. Everything the port writes goes to ~/Library/Application Support/BeamNG Port,
// or to the folder named in datapath.txt there.
#import <AppKit/AppKit.h>
#import <CommonCrypto/CommonDigest.h>
#include <libproc.h>
#include <spawn.h>
extern char**environ;
#define S(...) [NSString stringWithFormat:__VA_ARGS__]
#define FM NSFileManager.defaultManager
// The game version the port was made for (its patches name exact places in these two files). Other versions are started too; the check only decides whether run.sh explains a failure
static NSString*const files[2]={@"BinArm64/BeamNG.drive.arm64.exe",@"BinArm64/libbeamng.arm64.dll"};
static const char*const sums[2]={"e7a59d90078bcdc617b4e65705d62da4fe79d11c5ff1a070ac0004fc26bc8c84","3fce816bd6fb3324c8337f5800f4775eee373ccf4d002880df4e4b5260933d73"};

static BOOL ask(NSString*t,NSString*m,NSString*ok,NSString*other){ // YES: first button. No AppKit in this process: the loader takes it over later
  CFOptionFlags r=1;CFUserNotificationDisplayAlert(0,kCFUserNotificationNoteAlertLevel,0,0,0,(__bridge CFStringRef)t,(__bridge CFStringRef)m,(__bridge CFStringRef)ok,(__bridge CFStringRef)other,0,&r);return (r&3)==0;}
static int stop(NSString*t,NSString*m){ask(t,m,@"OK",nil);return 1;}
static int picker(void){ // runs as a program of its own (--pick) and prints the folder
  [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];NSOpenPanel*p=[NSOpenPanel openPanel];
  p.canChooseDirectories=YES;p.canChooseFiles=NO;p.showsHiddenFiles=NO;p.title=@"BeamNG";p.prompt=@"Use This Folder";p.message=@"Choose your BeamNG.drive folder (the Windows version of the game). You only do this once.";
  [NSApp activateIgnoringOtherApps:YES];if([p runModal]!=NSModalResponseOK)return 1;
  printf("%s",p.URL.path.fileSystemRepresentation);return 0;}
static NSString*pick(NSString*self){
  int fd[2];if(pipe(fd))return nil;posix_spawn_file_actions_t a;posix_spawn_file_actions_init(&a);posix_spawn_file_actions_adddup2(&a,fd[1],1);posix_spawn_file_actions_addclose(&a,fd[0]);
  char*av[]={(char*)self.fileSystemRepresentation,"--pick",0};pid_t pid;int r=posix_spawn(&pid,av[0],&a,0,av,environ);close(fd[1]);if(r){close(fd[0]);return nil;}
  NSData*d=[[[NSFileHandle alloc]initWithFileDescriptor:fd[0] closeOnDealloc:YES]readDataToEndOfFile];int st=0;waitpid(pid,&st,0);
  return st||!d.length?nil:[[NSString alloc]initWithData:d encoding:NSUTF8StringEncoding];}
static BOOL isgame(NSString*d){return [FM fileExistsAtPath:[d stringByAppendingPathComponent:files[0]]]&&[FM fileExistsAtPath:[d stringByAppendingPathComponent:@"content"]];}
static NSString*resolve(NSString*d){ // the folder itself, one above it (Steam, a drive_c, ...) or one inside it
  for(NSString*s in @[@"",@"BeamNG.drive",@"common/BeamNG.drive",@"steamapps/common/BeamNG.drive",@"Steam/steamapps/common/BeamNG.drive",@"Program Files (x86)/Steam/steamapps/common/BeamNG.drive",@"drive_c/Program Files (x86)/Steam/steamapps/common/BeamNG.drive"]){NSString*c=s.length?[d stringByAppendingPathComponent:s]:d;if(isgame(c))return c;}
  for(NSString*u=d;u.length>1;u=u.stringByDeletingLastPathComponent)if(isgame(u))return u;
  return nil;}
static BOOL rightversion(NSString*g){
  for(int i=0;i<2;i++){NSData*d=[NSData dataWithContentsOfFile:[g stringByAppendingPathComponent:files[i]] options:NSDataReadingMappedIfSafe error:0];if(!d)return NO;
    uint8_t h[32];char x[65];CC_SHA256(d.bytes,(CC_LONG)d.length,h);for(int k=0;k<32;k++)snprintf(x+2*k,3,"%02x",h[k]);if(strcmp(x,sums[i]))return NO;}
  return YES;}
static NSString*steamDepot(NSString*steam){
  for(NSString*root in @[@"Steam.AppBundle/Steam/Contents/MacOS/steamapps",@"steamapps"]){
    NSString*d=[[steam stringByAppendingPathComponent:root] stringByAppendingPathComponent:@"content/app_284160/depot_284161"];
    if(isgame(d)&&rightversion(d))return d;
  }
  return nil;
}
static BOOL running(void){static pid_t p[8192];char b[PROC_PIDPATHINFO_MAXSIZE];int n=proc_listallpids(p,sizeof p);
  for(int i=0;i<n;i++)if(proc_pidpath(p[i],b,sizeof b)>0){NSString*s=@(b);if([s hasSuffix:@"/Resources/port/loader"]||[s hasSuffix:@"/beamng-port/loader"])return YES;}
  return NO;}
static NSString*line(NSString*f){return [[NSString stringWithContentsOfFile:f encoding:NSUTF8StringEncoding error:0]stringByTrimmingCharactersInSet:NSCharacterSet.newlineCharacterSet];}

int main(int c,char**v){@autoreleasepool{
  if(c>1&&!strcmp(v[1],"--pick"))return picker();
  NSString*self=NSBundle.mainBundle.executablePath,*port=[NSBundle.mainBundle.resourcePath stringByAppendingPathComponent:@"port"];
  BOOL test=getenv("BNG_SANDBOX")!=0;
  if(!test&&running())return stop(@"BeamNG is already running",@"Quit the running game first (Cmd+Q in its window).");
  NSString*conf=[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/BeamNG Port"];
  [FM createDirectoryAtPath:conf withIntermediateDirectories:YES attributes:nil error:0];
  NSString*pf=[conf stringByAppendingPathComponent:@"gamepath.txt"],*g=line(pf);BOOL first=!g.length;
  BOOL want=(CGEventSourceFlagsState(kCGEventSourceStateCombinedSessionState)&kCGEventFlagMaskAlternate)!=0;
  if(first&&!want){
    g=steamDepot([NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/Steam"]);
    want=!g.length;
  }
  for(;;){
    if(want){NSString*d=pick(self);if(!d)return 0;NSString*r=resolve(d);
      if(!r){if(!ask(@"This is not the BeamNG folder",S(@"%@\n\nChoose the folder that holds the folders \"BinArm64\" and \"content\". It must be the Windows version of the game.",d),@"Choose Again",@"Quit"))return 1;continue;}
      g=r;}
    else if(!isgame(g)){if(!ask(@"BeamNG was not found",S(@"The game was last here:\n%@\n\nIf it is on an external drive, connect the drive and open BeamNG again.",g),@"Choose Folder",@"Quit"))return 1;want=YES;continue;}
    break;}
  if((first||want)&&![[g stringByAppendingString:@"\n"]writeToFile:pf atomically:YES encoding:NSUTF8StringEncoding error:0])return stop(@"BeamNG cannot save its settings",conf);
  NSString*data=line([conf stringByAppendingPathComponent:@"datapath.txt"]);if(!data.length)data=conf;
  if(![FM fileExistsAtPath:data])return stop(@"The folder with your BeamNG settings was not found",S(@"%@\n\nIf it is on an external drive, connect the drive and open BeamNG again.",data));
  int f=open([data stringByAppendingPathComponent:@"app.log"].fileSystemRepresentation,O_WRONLY|O_CREAT|O_TRUNC,0644);
  if(f<0)return stop(@"BeamNG cannot open its files",@"Allow BeamNG in System Settings > Privacy & Security > Files and Folders, then open it again.");
  setenv("BNG_GAME",g.fileSystemRepresentation,1);setenv("BNG_SANDBOX",[data stringByAppendingPathComponent:@"sandbox"].fileSystemRepresentation,0);setenv("BNG_SHCACHE",[data stringByAppendingPathComponent:@"shadercache"].fileSystemRepresentation,0);
  if((!first||want)&&!rightversion(g))setenv("BNG_OTHERVERSION",[data stringByAppendingPathComponent:@"app.log"].fileSystemRepresentation,1);
  dup2(f,1);dup2(f,2);close(f);
  execl("/bin/sh","sh",[port stringByAppendingPathComponent:@"run.sh"].fileSystemRepresentation,(char*)0);
  return stop(@"BeamNG could not start",@"The app is incomplete. Copy it again from your other Mac.");
}}
