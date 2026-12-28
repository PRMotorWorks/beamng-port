// ---- pointer tables: pointer -> pointer, or -> Objective-C object (own=1: the table keeps it alive). Asked thousands of times per frame, so kept small and plain. Callers hold MLOCK
#include <os/lock.h>
static os_unfair_lock maplock=OS_UNFAIR_LOCK_INIT;
#define MLOCK() os_unfair_lock_lock(&maplock)
#define MUNLOCK() os_unfair_lock_unlock(&maplock)
typedef struct{P*k;P*v;U cap,n;int own;}PM;
// own: 1 = freed at once, 2 = freed at the start of the next frame, 3 = as 2, but binding lists are cleaned of it first. Every change to a table with 3 is noted (see notice). 4 = as 3 without that
static U mapgen=1;
// Things looked up for an object are remembered by the drawing thread. A change to one object is noted here and only that object is forgotten; the game makes and
// deletes three images per frame, which used to empty the whole memory. mapgen still empties all of it (samplers, or very many changes at once). Under MLOCK
#define NCHG 64
static P chg[NCHG]; static U chgn; static void notice(const void*o){chg[chgn%NCHG]=(P)o;__atomic_store_n(&chgn,chgn+1,__ATOMIC_RELEASE);}
static void noted(PM*m,const void*o);
 static struct{P*a;U n,cap;}grave[2]; // under MLOCK
static void bury(int own,P x){if(own==1){CFRelease(x);return;}__typeof__(&grave[0]) g=&grave[own>2];if(g->n==g->cap)g->a=realloc(g->a,(g->cap=g->cap?g->cap*2:256)*8);g->a[g->n++]=x;}
static inline U pm_at(const PM*m,P o){Q h=(Q)o>>4;h*=0x9e3779b97f4a7c15ull;return (U)(h>>32)&(m->cap-1);}
static inline P pm_get(const PM*m,const void*o){if(!m->cap)return 0;for(U i=pm_at(m,(P)o);m->k[i];i=(i+1)&(m->cap-1))if(m->k[i]==(P)o)return m->v[i];return 0;}
static void pm_put(PM*m,const void*o,const void*v){if(!o)return;if(m->own==3)noted(m,o);if(m->own&&v)CFRetain(v);
  if(m->n*2>=m->cap){PM x=*m;m->cap=x.cap?x.cap*2:256;m->k=calloc(m->cap,8);m->v=calloc(m->cap,8);for(U i=0;i<x.cap;i++)if(x.k[i]){U j=pm_at(m,x.k[i]);while(m->k[j])j=(j+1)&(m->cap-1);m->k[j]=x.k[i];m->v[j]=x.v[i];}free(x.k);free(x.v);}
  U i=pm_at(m,(P)o);while(m->k[i]&&m->k[i]!=(P)o)i=(i+1)&(m->cap-1);P old=0;if(m->k[i])old=m->v[i];else{m->k[i]=(P)o;m->n++;}m->v[i]=(P)v;if(m->own&&old)bury(m->own,old);}
static P pm_del(PM*m,const void*o){if(!m->cap)return 0;U c=m->cap-1,i=pm_at(m,(P)o);while(m->k[i]&&m->k[i]!=(P)o)i=(i+1)&c;if(!m->k[i])return 0;P old=m->v[i];
  for(U j=(i+1)&c;m->k[j];j=(j+1)&c){U h=pm_at(m,m->k[j]);if(((j-h)&c)>=((j-i)&c)){m->k[i]=m->k[j];m->v[i]=m->v[j];i=j;}}m->k[i]=0;m->v[i]=0;m->n--;if(m->own&&old){bury(m->own,old);if(m->own==3)noted(m,o);return 0;}return old;} // the hole is filled from behind
