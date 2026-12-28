// Sound: the Windows audio objects (WASAPI) the game's built-in FMOD asks for, played by CoreAudio.
// One output device, "Mac sound output", always the one chosen in macOS: 48 kHz, stereo, float. No recording.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "port.h"
void (*audio_event)(P handle); // sets a Windows event
#define RATE 48000
#define NOINT 0x80004002u
typedef struct{P*vt;int kind;}COM; enum{ENUM,COLL,DEV,PROP,CLIENT,RENDER};
static U unsup(P o){return 0x80004001;} static U ok(P o){return 0;} static U one(P o){return 1;} static U qi(COM*o,P i,P*r){if(!r)return 0x80004003;*r=0;static const uint8_t unk[16]={0,0,0,0,0,0,0,0,0xc0,0,0,0,0,0,0,0x46};if(!memcmp(i,unk,16)){*r=o;return 0;}return NOINT;}
static P vts[6][24]; static COM com[6]={{vts[0],0},{vts[1],1},{vts[2],2},{vts[3],3},{vts[4],4},{vts[5],5}};
static W*wstr(const char*s){W*w=malloc(2*strlen(s)+2);int i=0;do w[i]=s[i];while(s[i++]);return w;}
// ---- the sound buffer: FMOD writes at wr, CoreAudio reads at rd (both only ever grow)
static float*ring,*scratch; static U cap; static Q wr,rd; static int running; static P event; static AudioUnit au; static dispatch_semaphore_t sem;
static int mute;
static OSStatus feed(void*x,AudioUnitRenderActionFlags*fl,const AudioTimeStamp*ts,UInt32 bus,UInt32 n,AudioBufferList*l){
  float*o=l->mBuffers[0].mData;Q r=rd,w=__atomic_load_n(&wr,__ATOMIC_ACQUIRE);U have=w-r<n?(U)(w-r):n;
  for(U i=0;i<have;i++){float*s=ring+2*((r+i)%cap);o[2*i]=s[0];o[2*i+1]=s[1];}
  memset(o+2*have,0,8*(n-have));__atomic_store_n(&rd,r+have,__ATOMIC_RELEASE);if(mute)memset(o,0,8*n);
  dispatch_semaphore_signal(sem);return 0;}
static void*ringer(void*x){pthread_setname_np("sound events");pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE,0);for(;;){dispatch_semaphore_wait(sem,DISPATCH_TIME_FOREVER);if(event&&running)audio_event(event);}return 0;}
static int start_unit(void){if(au)return 1;AudioComponentDescription d={kAudioUnitType_Output,kAudioUnitSubType_DefaultOutput,kAudioUnitManufacturer_Apple};AudioComponent c=AudioComponentFindNext(0,&d);if(!c||AudioComponentInstanceNew(c,&au))return 0;
  AudioStreamBasicDescription f={RATE,kAudioFormatLinearPCM,kAudioFormatFlagIsFloat|kAudioFormatFlagIsPacked,8,1,8,2,32};AURenderCallbackStruct cb={feed,0};
  if(AudioUnitSetProperty(au,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Input,0,&f,sizeof f)||AudioUnitSetProperty(au,kAudioUnitProperty_SetRenderCallback,kAudioUnitScope_Input,0,&cb,sizeof cb)||AudioUnitInitialize(au)){AudioComponentInstanceDispose(au);au=0;return 0;}
  sem=dispatch_semaphore_create(0);pthread_t t;pthread_create(&t,0,ringer,0);pthread_detach(t);return 1;}
// ---- IAudioClient
static void mixfmt(uint8_t*f){static const uint8_t flt[16]={3,0,0,0,0,0,0x10,0,0x80,0,0,0xaa,0,0x38,0x9b,0x71};memset(f,0,40);R16(f)=0xfffe;R16(f+2)=2;R32(f+4)=RATE;R32(f+8)=RATE*8;R16(f+12)=8;R16(f+14)=32;R16(f+16)=22;R16(f+18)=32;R32(f+20)=3;memcpy(f+24,flt,16);}
static int fmtok(const uint8_t*f){return (R16(f)==0xfffe?R16(f+24)==3:R16(f)==3)&&R16(f+2)==2&&R32(f+4)==RATE&&R16(f+14)==32;}
static U c_init(P o,U mode,U fl,Q dur,Q per,uint8_t*f,P g){if(!fmtok(f)){note("sound: format %u channels %u Hz %u bit refused",R16(f+2),R32(f+4),R16(f+14));return 0x88890008;}Q n=dur*RATE/10000000;if(n<2048)n=2048;if(n>RATE)n=RATE;
  if(ring)return 0x88890002;cap=(U)n;ring=calloc(cap,8);scratch=calloc(cap,8);mute=getenv("BNG_MUTE")!=0;if(!start_unit()){note("sound: CoreAudio did not start");return 0x88890004;}note("sound: %u frames buffer, mode %u flags %x",cap,mode,fl);return 0;}
static U c_size(P o,U*n){*n=cap;return 0;} static U c_lat(P o,Q*n){*n=100000;return 0;} static U c_pad(P o,U*n){*n=(U)(wr-__atomic_load_n(&rd,__ATOMIC_ACQUIRE));return 0;}
static U c_fmt(P o,U m,uint8_t*f,P*c){if(c)*c=0;if(fmtok(f))return 0;if(c&&!m){*c=malloc(40);mixfmt(*c);return 1;}return 0x88890008;}
static U c_mix(P o,P*f){*f=malloc(40);mixfmt(*f);return 0;} static U c_per(P o,Q*d,Q*m){if(d)*d=106667;if(m)*m=106667;return 0;}
static U c_start(P o){if(!ring)return 0x88890001;running=1;U r=AudioOutputUnitStart(au);if(r)note("sound: start failed %d",(int)r);return r?0x88890004:0;}
static U c_stop(P o){if(au&&running)AudioOutputUnitStop(au);running=0;return 0;} static U c_reset(P o){if(running)return 0x88890005;rd=wr=0;return 0;}
static U c_event(P o,P h){event=h;return 0;}
static U c_release(P o){static int said;if(ring&&!running){free(ring);free(scratch);ring=scratch=0;rd=wr=0;event=0;if(!said++)note("sound: closed");}return 0;} // stopped and let go: the next one starts afresh
static U c_service(P o,uint8_t*i,P*r){static const uint8_t rc[16]={0x2c,0xbf,0x94,0xf2,0x33,0x43,0x50,0x48};*r=0;if(R32(i)!=0xf294acfc){note("sound: service %08x refused",R32(i));return NOINT;}(void)rc;*r=com+RENDER;return 0;}
static U r_get(P o,U n,P*d){if(wr-__atomic_load_n(&rd,__ATOMIC_ACQUIRE)+n>cap){*d=0;return 0x88890006;}*d=scratch;return 0;}
static U r_rel(P o,U n,U fl){if(n>cap)return 0x88890006;if(fl&2)memset(scratch,0,8*(size_t)n);for(U i=0;i<n;i++)memcpy(ring+2*((wr+i)%cap),scratch+2*i,8);__atomic_store_n(&wr,wr+n,__ATOMIC_RELEASE);return 0;}
// ---- device list
static U e_list(P o,U flow,U mask,P*r){vts[COLL][23]=0;*r=com+COLL;return 0;} static U e_def(P o,U flow,U role,P*r){*r=0;if(flow==1)return 0x80070490;*r=com+DEV;return 0;} static U e_get(P o,P id,P*r){*r=com+DEV;return 0;}
static U l_count(P o,U*n){*n=1;return 0;} static U l_item(P o,U i,P*r){*r=i?0:com+DEV;return i?0x80070057:0;}
static U d_act(P o,uint8_t*i,U ctx,P p,P*r){*r=0;if(R32(i)!=0x1cb9ad4c){note("sound: device part %08x refused",R32(i));return NOINT;}*r=com+CLIENT;return 0;}
static U d_props(P o,U a,P*r){*r=com+PROP;return 0;} static U d_id(P o,W**r){*r=wstr("{0.0.0.00000000}.{6d616373-6f75-6e64-0000-000000000001}");return 0;} static U d_state(P o,U*r){*r=1;return 0;}
static U p_get(P o,uint8_t*k,uint8_t*v){memset(v,0,24);U g=R32(k),id=R32(k+16);if(g==0xa45c254e){R16(v)=31;R64(v+8)=(Q)wstr("Mac sound output");}else if(g==0xf19f064d&&id==0){R16(v)=65;R32(v+8)=40;P f=malloc(40);mixfmt(f);R64(v+16)=(Q)f;}else if(g==0x1da5d803&&id==0){R16(v)=19;R32(v+8)=1;}return 0;}
U audio_create(uint8_t*cls,uint8_t*iid,P*r){if(R32(cls)!=0xbcde0395)return 0x80040154; // MMDeviceEnumerator
  static int once;if(!once++){for(int k=0;k<6;k++){for(int i=0;i<24;i++)vts[k][i]=(P)unsup;vts[k][0]=(P)qi;vts[k][1]=vts[k][2]=(P)one;}
#define V(k,...) {P f[]={__VA_ARGS__};memcpy(vts[k]+3,f,sizeof f);}
    V(ENUM,e_list,e_def,e_get,ok,ok) V(COLL,l_count,l_item) V(DEV,d_act,d_props,d_id,d_state) V(PROP,unsup,unsup,p_get) V(CLIENT,c_init,c_size,c_lat,c_pad,c_fmt,c_mix,c_per,c_start,c_stop,c_reset,c_event,c_service) V(RENDER,r_get,r_rel) vts[CLIENT][2]=(P)c_release;}
  *r=com+ENUM;return 0;}
U PropVariantClear_(uint8_t*v){U t=R16(v);if(t==31)free((P)R64(v+8));else if(t==65)free((P)R64(v+16));memset(v,0,24);return 0;}
