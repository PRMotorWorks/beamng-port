#pragma once
#include <stdint.h>
#include <stddef.h>
typedef uint16_t W; typedef uint32_t U; typedef uint64_t Q; typedef void *P;
#define R16(p) (*(uint16_t*)(p))
#define R32(p) (*(uint32_t*)(p))
#define R64(p) (*(uint64_t*)(p))
typedef struct{uint8_t*base;Q size;uint32_t tlsdir,idx;const char*name;Q entry;}MOD; extern MOD mods[8]; extern int nmods; // the program, then its DLLs
typedef struct REC_{U code,flags;struct REC_*next;Q addr;U n,pad;Q info[15];}REC_;
MOD*modof(Q address); const char*modname(Q address); Q modbase(Q address); // which image an address is in, and "name+0x123" for messages
P load_dll(const char*name); P dll_export(MOD*m,const char*name); P crt_export(const char*name); void cndend(void);
extern uint8_t *img; extern Q isz; extern const char *gamedir;
void thread_attach(int reason);          // builds this thread's TEB and TLS block
void thread_detach(void);              // runs its thread-exit callbacks
uint8_t *teb(void);
P find_export(const char *name);         // implemented Windows function or NULL
void die(const char *fmt, ...) __attribute__((noreturn,format(printf,1,2)));
void note(const char *fmt, ...) __attribute__((format(printf,1,2)));

#ifndef R8
#define R8(p) (*(volatile uint8_t*)(p))
#endif
