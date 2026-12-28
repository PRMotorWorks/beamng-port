// ---- DirectInput: only announces one keyboard and one mouse, so the engine creates "keyboard0" and "mouse0" and loads their key bindings.
// The key presses themselves come through window messages (input.inc), so the state read from here never changes.
typedef struct{P*vt;int kind;}DID; static P didvt[40],di8vt[16]; // kind 0 mouse, 1 keyboard
static DID dids[2]={{didvt,0},{didvt,1}}; static P di8obj=di8vt;
static const uint8_t diguid[2][16]={{0x60,0xb0,0x1d,0x6f,0xa0,0xd5,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0},{0x61,0xb0,0x1d,0x6f,0xa0,0xd5,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0,0}}; // GUID_SysMouse, GUID_SysKeyboard
static U di_unsup(P o){return 0x80004001;} static U di_ok(P o){return 0;} static U di_one(P o){return 1;} static U di_qi(P o,P i,P*r){if(r)*r=0;return 0x80004002;}
static void di_inst(int k,uint8_t*d){U z=R32(d);memset(d,0,z);R32(d)=z;memcpy(d+4,diguid[k],16);memcpy(d+20,diguid[k],16);R32(d+36)=k?0x413:0x112;const char*s=k?"Keyboard":"Mouse";for(int i=0;s[i];i++)((W*)(d+40))[i]=((W*)(d+560))[i]=s[i];}
static U did_caps(DID*o,U*c){U z=c[0];memset(c,0,z);c[0]=z;c[1]=1;c[2]=o->kind?0x413:0x112;c[3]=o->kind?0:3;c[4]=o->kind?104:3;return 0;}
static U did_info(DID*o,uint8_t*d){di_inst(o->kind,d);return 0;}
static U did_state(DID*o,U n,P d){memset(d,0,n);return 0;} static U did_data(DID*o,U z,P d,U*n,U f){if(n)*n=0;return 0;}
static U di_create(P o,uint8_t*g,P*r,P u){for(int i=0;i<2;i++)if(!memcmp(g,diguid[i],16)){*r=dids+i;return 0;}*r=0;return 0x80040154;}
static U di_enum(P o,U cls,U(*cb)(P,P),P ctx,U fl){static uint8_t d[1100];for(int k=0;k<2;k++){if(cls!=0&&cls!=(k?3:2))continue;memset(d,0,sizeof d);R32(d)=1100;di_inst(k,d);if(cb(d,ctx)!=1)break;}return 0;}
static U DirectInput8Create_(P h,U v,P iid,P*r,P u){for(int i=0;i<40;i++)didvt[i]=(P)di_unsup;for(int i=0;i<16;i++)di8vt[i]=(P)di_unsup;P*v1=di8vt,*v2=didvt;
  v1[0]=v2[0]=(P)di_qi;v1[1]=v2[1]=v1[2]=v2[2]=(P)di_one;v1[3]=(P)di_create;v1[4]=(P)di_enum;v1[5]=(P)di_ok;v2[3]=(P)did_caps;v2[4]=(P)di_ok;v2[6]=(P)di_ok;v2[7]=(P)di_ok;v2[8]=(P)di_ok;v2[9]=(P)did_state;v2[10]=(P)did_data;v2[11]=(P)di_ok;v2[12]=(P)di_ok;v2[13]=(P)di_ok;v2[15]=(P)did_info;v2[25]=(P)di_ok;*r=&di8obj;return 0;}
static U StringFromCLSID_(uint8_t*g,W**o){char s[64];snprintf(s,64,"{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",R32(g),*(W*)(g+4),*(W*)(g+6),g[8],g[9],g[10],g[11],g[12],g[13],g[14],g[15]);*o=calloc(64,2);for(int i=0;s[i];i++)(*o)[i]=s[i];return 0;}
static U UuidToStringA_(uint8_t*g,char**o){*o=malloc(40);snprintf(*o,40,"%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",R32(g),*(W*)(g+4),*(W*)(g+6),g[8],g[9],g[10],g[11],g[12],g[13],g[14],g[15]);return 0;} static U RpcStringFreeA_(char**s){free(*s);*s=0;return 0;}
