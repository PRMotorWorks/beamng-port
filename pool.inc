// ---- Windows thread pool: only the calls the C++ library uses. Work items may block, so a new thread starts whenever none is idle (64 at most).
typedef struct TPW{void(*fn)(P,P,P);P ctx;int refs;}TPW; typedef struct TPJ{struct TPJ*next;TPW*w;}TPJ;
static pthread_mutex_t tpm=PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t tpc=PTHREAD_COND_INITIALIZER; static TPJ*tph,**tpt=&tph; static int tpidle,tpn,tpq;
static void tpdrop(TPW*w){if(__atomic_sub_fetch(&w->refs,1,__ATOMIC_ACQ_REL)==0)free(w);}
static U tpmain(P x){for(;;){pthread_mutex_lock(&tpm);tpidle++;while(!tph)pthread_cond_wait(&tpc,&tpm);tpidle--;TPJ*j=tph;tph=j->next;if(!tph)tpt=&tph;tpq--;pthread_mutex_unlock(&tpm);char inst[64]={0};j->w->fn(inst,j->w->ctx,j->w);tpdrop(j->w);free(j);}return 0;}
static P CreateThreadpoolWork_(P fn,P ctx,P env){TPW*w=malloc(sizeof*w);*w=(TPW){fn,ctx,1};return w;}
static void SubmitThreadpoolWork_(TPW*w){TPJ*j=malloc(sizeof*j);*j=(TPJ){0,w};__atomic_add_fetch(&w->refs,1,__ATOMIC_ACQ_REL);pthread_mutex_lock(&tpm);*tpt=j;tpt=&j->next;tpq++;int more=tpq>tpidle&&tpn<64;if(more)tpn++;pthread_cond_signal(&tpc);pthread_mutex_unlock(&tpm);if(more){U id;CreateThread_(0,0,tpmain,0,0,&id);}}
static void CloseThreadpoolWork_(TPW*w){tpdrop(w);} static void FreeLibraryWhenCallbackReturns_(P i,P m){}
