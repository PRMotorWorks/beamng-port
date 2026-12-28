#include <string>
#include <vector>
#include <mutex>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <atomic>
#include <unistd.h>
#include <sys/stat.h>
#include "dxc/dxcapi.h"
#include "spirv_cross/spirv_cross_c.h"
#include "shader.h"
__thread ShOut*sh_done[4]; __thread int sh_ndone; 
typedef const char16_t*W16;
static std::wstring wide(W16 s){std::wstring r;for(;s&&*s;s++)r+=(wchar_t)*s;return r;}            // options and paths are plain text
static std::u16string narrow(LPCWSTR s){std::u16string r;for(;*s;s++)r+=(char16_t)*s;return r;}
static std::string utf(const std::wstring&w){std::string r;for(wchar_t c:w)r+=(char)c;return r;}
// ---- objects handed to the engine (same table layout as the Windows ones)
struct Obj{std::atomic<int> n{1};virtual uint32_t QI(const void*,void**o){*o=this;AddRef();return 0;}virtual uint32_t AddRef(){return ++n;}virtual uint32_t Release(){int k=--n;if(!k)Free();return k;}
  void Free(){Kill();} virtual void*S3(){return 0;} void (*killer)(Obj*)=0; void Kill(){if(killer)killer(this);} };
struct EBlob{ // IDxcBlobEncoding
  virtual uint32_t QI(const void*,void**o){*o=this;AddRef();return 0;} virtual uint32_t AddRef(){return ++n;} virtual uint32_t Release(){int k=--n;if(!k){d.~basic_string();free(this);}return k;}
  virtual const void*Ptr(){return d.data();} virtual size_t Size(){return d.size();}
  virtual uint32_t Enc(int*known,uint32_t*cp){*known=1;*cp=65001;return 0;}
  std::atomic<int> n; std::string d;
  static EBlob*make(const void*p,size_t z){EBlob*b=new(malloc(sizeof(EBlob)))EBlob;b->n=1;b->d.assign((const char*)p,z);return b;} };
struct EResult{ // IDxcOperationResult
  virtual uint32_t QI(const void*,void**o){*o=this;AddRef();return 0;} virtual uint32_t AddRef(){return ++n;} virtual uint32_t Release(){int k=--n;if(!k){if(code)code->Release();if(err)err->Release();free(this);}return k;}
  virtual uint32_t Status(int32_t*s){*s=st;return 0;} virtual uint32_t Result(EBlob**o){*o=code;if(!code)return 0x80004005;code->AddRef();return 0;} virtual uint32_t Errors(EBlob**o){*o=err;if(!err)return 0x80004005;err->AddRef();return 0;}
  std::atomic<int> n; int32_t st; EBlob*code,*err; };
struct EInc{virtual uint32_t QI(const void*,void**)=0;virtual uint32_t AddRef()=0;virtual uint32_t Release()=0;virtual uint32_t Load(W16,EBlob**)=0;}; // implemented by the engine
static IDxcUtils*utils(){static thread_local IDxcUtils*u=0;if(!u)DxcCreateInstance(CLSID_DxcUtils,IID_PPV_ARGS(&u));return u;}
static IDxcCompiler3*comp(){static thread_local IDxcCompiler3*c=0;if(!c)DxcCreateInstance(CLSID_DxcCompiler,IID_PPV_ARGS(&c));return c;}
// ---- finished shaders are kept on disk (BNG_SHCACHE=folder). An entry is used only if the source, options and every included file are still the same.
#define CACHEVER 2 // raise this when the conversion below changes
struct Dep{std::string name;uint64_t h;}; static thread_local std::vector<Dep>*deps;
static uint64_t hsh(const void*p,size_t n,uint64_t h=0xcbf29ce484222325ull){const uint8_t*c=(const uint8_t*)p;for(;n>=8;n-=8,c+=8){uint64_t v;memcpy(&v,c,8);h=(h^v)*0x9e3779b97f4a7c15ull;h^=h>>29;}while(n--)h=(h^*c++)*0x100000001b3ull;return h^(h>>32);}
struct Head{uint32_t ver,size;uint64_t check;uint32_t ndep,words,nmsl,nerr;int32_t st;uint32_t pad;};
struct NInc:IDxcIncludeHandler{EInc*e;NInc(EInc*x):e(x){} HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**o)override{*o=this;return 0;} ULONG STDMETHODCALLTYPE AddRef()override{return 1;} ULONG STDMETHODCALLTYPE Release()override{return 1;}
  HRESULT STDMETHODCALLTYPE LoadSource(LPCWSTR f,IDxcBlob**out)override{*out=0;EBlob*b=0;std::u16string n=narrow(f);uint32_t r=e?e->Load(n.c_str(),&b):0x80070002;if((int32_t)r<0||!b){if(deps)deps->push_back({utf(f),0});return 0x80070002;}if(deps)deps->push_back({utf(f),hsh(b->Ptr(),b->Size())});
    IDxcBlobEncoding*c=0;utils()->CreateBlob(b->Ptr(),(UINT32)b->Size(),65001,&c);b->Release();*out=c;return 0;} };
// ---- the disk copies: reading and writing
static bool rd(const std::string&b,size_t&o,void*p,size_t n){if(n>b.size()-o)return false;memcpy(p,b.data()+o,n);o+=n;return true;}
static bool cget(const std::string&f,uint64_t check,EInc*inc,ShOut*s,std::string&err){FILE*x=fopen(f.c_str(),"rb");if(!x)return false;std::string b;char t[65536];size_t n;while((n=fread(t,1,sizeof t,x)))b.append(t,n);fclose(x);
  size_t o=0;Head h;if(!rd(b,o,&h,sizeof h)||h.ver!=CACHEVER||h.size!=sizeof(ShOut)||h.check!=check)return false;
  for(uint32_t i=0;i<h.ndep;i++){uint64_t w;uint32_t l;if(!rd(b,o,&w,8)||!rd(b,o,&l,4)||l>b.size()-o)return false;std::u16string nm;for(uint32_t j=0;j<l;j++)nm+=(char16_t)(uint8_t)b[o+j];o+=l;EBlob*e=0;uint32_t r=inc?inc->Load(nm.c_str(),&e):1;uint64_t g=0;if((int32_t)r>=0&&e){g=hsh(e->Ptr(),e->Size());e->Release();}if(g!=w)return false;}
  if(b.size()-o!=sizeof(ShOut)+(size_t)h.words*4+h.nmsl+h.nerr)return false;rd(b,o,s,sizeof*s);s->fn=0;s->words=h.words;s->spv=(uint32_t*)malloc(h.words*4);rd(b,o,s->spv,h.words*4);s->msl=(char*)calloc(1,h.nmsl+1);rd(b,o,s->msl,h.nmsl);err.assign(b.data()+o,h.nerr);return true;}
static void cput(const std::string&f,uint64_t check,const ShOut*s,const std::vector<Dep>&d,const std::string&err){static std::atomic<int> num;std::string t=f+"."+std::to_string(getpid())+"_"+std::to_string(num++);FILE*o=fopen(t.c_str(),"wb");if(!o)return;
  ShOut c=*s;c.spv=0;c.msl=0;c.fn=0;Head h={CACHEVER,(uint32_t)sizeof(ShOut),check,(uint32_t)d.size(),(uint32_t)s->words,(uint32_t)strlen(s->msl),(uint32_t)err.size(),0,0};fwrite(&h,sizeof h,1,o);
  for(auto&x:d){uint32_t l=(uint32_t)x.name.size();fwrite(&x.h,8,1,o);fwrite(&l,4,1,o);fwrite(x.name.data(),1,l,o);}fwrite(&c,sizeof c,1,o);fwrite(s->spv,4,s->words,o);fwrite(s->msl,1,h.nmsl,o);fwrite(err.data(),1,err.size(),o);bool bad=ferror(o);if(fclose(o)||bad||rename(t.c_str(),f.c_str()))unlink(t.c_str());}
// how the usual object shaders place a vertex, for the hidden-object test (vertex shaders have no use for wg): 1 = object matrix x part matrix x mesh position, 2 = may sway in the wind, 4 = matrix comes from the instance list, 8 = road piece with packed positions
static void placing(ShOut*s,const std::vector<std::wstring>&a,const char*src,size_t n){if(s->stage!='v')return;s->wg[0]=0;std::string f=s->name;auto ends=[&](const char*e){size_t l=strlen(e);return f.size()>=l&&!f.compare(f.size()-l,l,e);};if(!ends("/defaultMat.hlsl")&&!ends("/defaultMatV0.hlsl"))return;
  std::string t;for(size_t i=5;i<a.size();i++){t+=' ';t+=utf(a[i]);}t+=' ';for(char&c:t)if(c=='=')c=' ';auto has=[&](const char*w){return t.find(w)!=std::string::npos;};
  if(has("MFT_Foliage")||has("MFT_Billboard")||has("MFT_GpuImposter")||has("MFT_Paraboloid")||has("MFT_ImposterCapture")||has("MFT_MaterialBake")||has("MFT_FlexMesh")||has("MFT_Vehicle"))return;s->wg[0]=1|(has("MFT_WindEffect")?2:0)|(has("MFT_UseInstancing")?4:0)|(has("GFXVERTEXFORMAT_DECALROAD")?8:0);}
// ---- SPIR-V -> Metal source
static int tomsl2(ShOut*s,int minor){
  spvc_context c=0;spvc_parsed_ir ir=0;spvc_compiler k=0;spvc_compiler_options o=0;spvc_resources r=0;const char*src=0;int ok=0;spvc_context_create(&c);
  do{ if(spvc_context_parse_spirv(c,(const SpvId*)s->spv,s->words,&ir)||spvc_context_create_compiler(c,SPVC_BACKEND_MSL,ir,SPVC_CAPTURE_MODE_TAKE_OWNERSHIP,&k)||spvc_compiler_create_compiler_options(k,&o))break;
    spvc_compiler_options_set_uint(o,SPVC_COMPILER_OPTION_MSL_VERSION,SPVC_MAKE_MSL_VERSION(3,minor,0));spvc_compiler_options_set_uint(o,SPVC_COMPILER_OPTION_MSL_PLATFORM,SPVC_MSL_PLATFORM_MACOS);
    spvc_compiler_options_set_bool(o,SPVC_COMPILER_OPTION_MSL_FORCE_NATIVE_ARRAYS,SPVC_TRUE);spvc_compiler_options_set_bool(o,SPVC_COMPILER_OPTION_MSL_TEXTURE_1D_AS_2D,SPVC_TRUE); // color strips
    if(spvc_compiler_install_compiler_options(k,o)||spvc_compiler_create_shader_resources(k,&r))break;
    SpvExecutionModel em=spvc_compiler_get_execution_model(k);unsigned nextbuf=14;
    auto each=[&](spvc_resource_type t,auto fn){const spvc_reflected_resource*l=0;size_t n=0;spvc_resources_get_resource_list_for_type(r,t,&l,&n);for(size_t i=0;i<n;i++)fn(l[i],spvc_compiler_get_decoration(k,l[i].id,SpvDecorationBinding)%1000);};
    auto kindof=[&](spvc_type ty){auto d=spvc_type_get_image_dimension(ty);bool a=spvc_type_get_image_arrayed(ty);if(spvc_type_get_image_multisampled(ty)||spvc_type_get_num_array_dimensions(ty)>1)return 0;if(d==SpvDim1D&&!a)return 1;if(d==SpvDim2D)return a?2:spvc_type_get_image_is_depth(ty)?5:1;if(d==SpvDim3D)return 3;if(d==SpvDimCube&&!a)return 4;return 0;};
    if(s->stage=='c')for(int i=0;i<3;i++)s->wg[i]=spvc_compiler_get_execution_mode_argument_by_index(k,SpvExecutionModeLocalSize,i);
    // A texture without a register gets the first free one, as in Direct3D. The compiler counts those together with the samplers, without the 1000 it adds to written registers
    auto freeslot=[&](const spvc_reflected_resource&q){const spvc_reflected_resource*l=0;size_t n=0;spvc_resources_get_resource_list_for_type(r,SPVC_RESOURCE_TYPE_SEPARATE_IMAGE,&l,&n);unsigned at=0;auto raw=[&](size_t i){return spvc_compiler_get_decoration(k,l[i].id,SpvDecorationBinding);};unsigned me=spvc_compiler_get_decoration(k,q.id,SpvDecorationBinding);
      for(unsigned nth=0,want=0;;at++){bool used=0;for(size_t i=0;i<n;i++)if(raw(i)==1000+at)used=1;if(used)continue;if(!nth++)for(size_t i=0;i<n;i++)if(raw(i)<1000&&raw(i)<me)want++;if(nth>want)return at;}};
    // every resource gets a fixed place derived from its HLSL register, unique per kind
    unsigned id=0,nexttex=0;auto sp=[&](const spvc_reflected_resource&q){return spvc_compiler_get_decoration(k,q.id,SpvDecorationDescriptorSet);};auto bind=[&](const spvc_reflected_resource&q,int buf,int tex,int smp){spvc_msl_resource_binding b;spvc_msl_resource_binding_init(&b);b.stage=em;b.desc_set=7;b.binding=id;b.msl_buffer=buf;b.msl_texture=tex;b.msl_sampler=smp;
      spvc_compiler_set_decoration(k,q.id,SpvDecorationDescriptorSet,7);spvc_compiler_set_decoration(k,q.id,SpvDecorationBinding,id++);spvc_compiler_msl_add_resource_binding(k,&b);};
    each(SPVC_RESOURCE_TYPE_UNIFORM_BUFFER,[&](auto&q,unsigned b){size_t z=0;spvc_compiler_get_declared_struct_size(k,spvc_compiler_get_type_handle(k,q.base_type_id),&z);if(b<14)s->cbsize[b]=(uint32_t)((z+15)&~15ull);bind(q,b,0,0);}); each(SPVC_RESOURCE_TYPE_STORAGE_BUFFER,[&](auto&q,unsigned b){const char*bn=spvc_compiler_get_name(k,q.base_type_id);if(s->nbuf<16)s->buf[s->nbuf++]={b,nextbuf,bn&&!strncmp(bn,"type.RW",7),sp(q)};bind(q,nextbuf++,0,0);});
    {const spvc_reflected_resource*l=0;size_t n=0;spvc_resources_get_resource_list_for_type(r,SPVC_RESOURCE_TYPE_PUSH_CONSTANT,&l,&n);if(n){s->npush++;spvc_msl_resource_binding b;spvc_msl_resource_binding_init(&b);b.stage=em;b.desc_set=SPVC_MSL_PUSH_CONSTANT_DESC_SET;b.binding=SPVC_MSL_PUSH_CONSTANT_BINDING;b.msl_buffer=29;spvc_compiler_msl_add_resource_binding(k,&b);}}
    each(SPVC_RESOURCE_TYPE_SEPARATE_IMAGE,[&](auto&q,unsigned b){if(spvc_compiler_get_decoration(k,q.id,SpvDecorationBinding)<1000)b=freeslot(q);auto ty=spvc_compiler_get_type_handle(k,q.type_id);unsigned cnt=spvc_type_get_num_array_dimensions(ty)?spvc_type_get_array_dimension(ty,0):1;if(!cnt)cnt=1;if(s->ntex<32){strlcpy(s->texname[s->ntex],q.name?q.name:"",64);s->tex[s->ntex++]={b,kindof(ty),sp(q),cnt,nexttex};}bind(q,0,nexttex,0);nexttex+=cnt;}); each(SPVC_RESOURCE_TYPE_STORAGE_IMAGE,[&](auto&q,unsigned b){if(s->nuav<16)s->uav[s->nuav++]={b,kindof(spvc_compiler_get_type_handle(k,q.type_id))};bind(q,0,64+b,0);}); each(SPVC_RESOURCE_TYPE_SEPARATE_SAMPLERS,[&](auto&q,unsigned b){if(b<16)s->smpmask|=1u<<b;bind(q,0,0,b);});
    if(s->stage=='v')each(SPVC_RESOURCE_TYPE_STAGE_INPUT,[&](auto&q,unsigned){if(s->nin<16){ShIn&i=s->in[s->nin++];const char*nm=q.name;if(!strncmp(nm,"in.var.",7))nm+=7;snprintf(i.semantic,32,"%s",nm);i.location=spvc_compiler_get_decoration(k,q.id,SpvDecorationLocation);}});
    if(spvc_compiler_compile(k,&src))break; {std::string m=src;size_t p=0;while((p=m.find("packed_float3({ ",p))!=std::string::npos){size_t q=m.find(" })",p);if(q==std::string::npos)break;m.replace(q,3," }");m.replace(p,15,"{");p++;}s->msl=strdup(m.c_str());} // an array of packed vectors is written as one vector by the translator
    ok=1;
  }while(0);
  if(!ok)snprintf(s->err,sizeof s->err,"%s",spvc_context_get_last_error_string(c));
  if(c)spvc_context_destroy(c);return ok;}
// ---- the two services the engine asks for
struct ELib{ // IDxcLibrary
  virtual uint32_t QI(const void*,void**o){*o=this;return 0;} virtual uint32_t AddRef(){return 1;} virtual uint32_t Release(){return 1;}
  virtual uint32_t s3(){return bad(3);} virtual uint32_t s4(){return bad(4);} virtual uint32_t s5(){return bad(5);}
  virtual uint32_t Pinned(const void*p,uint32_t z,uint32_t cp,EBlob**o){*o=EBlob::make(p,z);return 0;} virtual uint32_t Copy(const void*p,uint32_t z,uint32_t cp,EBlob**o){*o=EBlob::make(p,z);return 0;}
  virtual uint32_t s8(){return bad(8);} virtual uint32_t s9(){return bad(9);} virtual uint32_t s10(){return bad(10);} virtual uint32_t s11(){return bad(11);} virtual uint32_t s12(){return bad(12);}
  static uint32_t bad(int i){printf("STOP: shader library function %d not written yet\n",i);fflush(stdout);_Exit(3);} };
struct EDef{W16 name,value;};
// Counting in an image from many threads at once: Metal 3.1 can do it directly. Older versions need a second buffer beside the image, which nothing here provides
static bool imgatomic(const ShOut*s){return s->msl&&strstr(s->msl,"_atomic [[buffer(")!=0;}
static int tomsl(ShOut*s){int r=tomsl2(s,0);if(!r||!imgatomic(s))return r;ShOut c=*s;memset(s,0,sizeof*s);memcpy(s->name,c.name,sizeof s->name);s->stage=c.stage;s->spv=c.spv;s->words=c.words;return tomsl2(s,1);}
struct EComp{ // IDxcCompiler
  virtual uint32_t QI(const void*,void**o){*o=this;return 0;} virtual uint32_t AddRef(){return 1;} virtual uint32_t Release(){return 1;}
  virtual uint32_t Compile(EBlob*src,W16 name,W16 entry,W16 target,W16*args,uint32_t na,EDef*defs,uint32_t nd,EInc*inc,EResult**out){
    std::vector<std::wstring> a;std::wstring nm=wide(name),tg=wide(target);a.push_back(nm);a.push_back(L"-E");a.push_back(wide(entry));a.push_back(L"-T");a.push_back(tg);
    for(uint32_t i=0;i<na;i++)a.push_back(wide(args[i])); for(uint32_t i=0;i<nd;i++){a.push_back(L"-D");std::wstring v=wide(defs[i].value);a.push_back(defs[i].value?wide(defs[i].name)+L"="+v:wide(defs[i].name));}
    std::string cf;uint64_t check=0;if(const char*cd=getenv("BNG_SHCACHE")){std::string k;for(auto&x:a){k+=utf(x);k+='\n';}uint64_t h1=hsh(k.data(),k.size());h1=hsh(src->Ptr(),src->Size(),h1);check=hsh(k.data(),k.size(),hsh(src->Ptr(),src->Size(),0x51ed270b7a3c1f05ull));char t[40];snprintf(t,40,"/%016llx",(unsigned long long)h1);mkdir(cd,0755);cf=std::string(cd)+t;
      ShOut*s=(ShOut*)calloc(1,sizeof*s);std::string er;if(cget(cf,check,inc,s,er)&&!imgatomic(s)){placing(s,a,(const char*)src->Ptr(),src->Size());EResult*e=new(malloc(sizeof(EResult)))EResult;e->n=1;e->st=0;e->err=er.empty()?0:EBlob::make(er.data(),er.size());e->code=EBlob::make(s->spv,s->words*4);if(sh_ndone<4)sh_done[sh_ndone++]=s;*out=e;return 0;}free(s);}
    std::vector<Dep> dl;deps=cf.empty()?0:&dl;struct Off{~Off(){deps=0;}}off;
    std::vector<LPCWSTR> p;for(auto&x:a)p.push_back(x.c_str()); DxcBuffer b={src->Ptr(),src->Size(),65001};NInc ni(inc);IDxcResult*r=0;
    HRESULT h=comp()->Compile(&b,p.data(),(UINT32)p.size(),&ni,IID_PPV_ARGS(&r)); if(h<0||!r)return h<0?h:0x80004005;
    HRESULT st=0;r->GetStatus(&st);EResult*e=new(malloc(sizeof(EResult)))EResult;e->n=1;e->st=st;e->code=0;e->err=0;
    IDxcBlobUtf8*er=0;r->GetOutput(DXC_OUT_ERRORS,IID_PPV_ARGS(&er),0);if(er&&er->GetStringLength())e->err=EBlob::make(er->GetStringPointer(),er->GetStringLength()+1);
    IDxcBlob*cd=0;if(st>=0)r->GetResult(&cd);
    if(cd&&cd->GetBufferSize()){e->code=EBlob::make(cd->GetBufferPointer(),cd->GetBufferSize());
      ShOut*s=(ShOut*)calloc(1,sizeof*s);s->stage=(char)tg[0];snprintf(s->name,sizeof s->name,"%s",utf(nm).c_str());s->words=cd->GetBufferSize()/4;s->spv=(uint32_t*)malloc(s->words*4);memcpy(s->spv,cd->GetBufferPointer(),s->words*4);
      if(tomsl(s)){if(!cf.empty())cput(cf,check,s,dl,e->err?e->err->d:std::string());placing(s,a,(const char*)src->Ptr(),src->Size());}else{printf("[port] Metal conversion failed: %s: %s\n",s->name,s->err);} if(sh_ndone<4)sh_done[sh_ndone++]=s;
    }else{const char*m=er?er->GetStringPointer():0;const char*x=m?strstr(m,"error:"):0;if(x){while(x>m&&x[-1]!='\n')x--;printf("[port] shader error: %.300s\n",x);}}
    if(cd)cd->Release();if(er)er->Release();r->Release();*out=e;return 0;} };
extern "C" uint32_t DxcCreateInstance_(const void*clsid,const void*iid,void**out){static ELib lib;static EComp cmp;uint32_t c=*(const uint32_t*)clsid;
  if(c==0x6245d6af){*out=&lib;return 0;}if(c==0x73e22d93){*out=&cmp;return 0;}printf("[port] unknown shader service %08x\n",c);*out=0;return 0x80040111;}
