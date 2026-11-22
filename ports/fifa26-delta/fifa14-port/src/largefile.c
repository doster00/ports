/* Files past 2 GiB (the 2.15 GB OBB of the mod).
 *
 * The game was built against a bionic whose off_t is 32 bits. On Android an offset between 2 and
 * 4 GiB still works: mmap() hands the offset to mmap2 as an unsigned page count, and the engine
 * treats file positions as unsigned. The host's thunks sign-extend the offset (mmap) or answer
 * EOVERFLOW (lseek), so every read past 2 GiB lands in the wrong place - the first symptom is
 * thousands of "Not a JPEG file" lines and a crash while the menu loads.
 * These replacements zero-extend instead. Trace with FIFA14_IO_TRACE=1. */
#define _GNU_SOURCE
#define _LARGEFILE64_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>
#include "platform.h"
extern void dt_add(const char*,void*);
static int trace;
static void*ABI_ATTR big_mmap(void*addr,size_t length,int prot,int flags,int fd,uint32_t offset){
 void*r=mmap64(addr,length,prot,flags,fd,(off64_t)offset);
 if(trace&&fd>=0)fprintf(stderr,"[fifa14/io] mmap fd=%d offset=%u length=%zu -> %p\n",fd,offset,length,r);
 return r;
}
static int32_t ABI_ATTR big_lseek(int fd,int32_t offset,int whence){
 off64_t target=whence==SEEK_SET?(off64_t)(uint32_t)offset:(off64_t)offset;
 off64_t r=lseek64(fd,target,whence);
 if(trace&&(r>INT32_MAX||r<0))fprintf(stderr,"[fifa14/io] lseek fd=%d offset=%d whence=%d -> %lld\n",fd,offset,whence,(long long)r);
 if(r<0)return -1;
 if(r>(off64_t)UINT32_MAX){errno=EOVERFLOW;return -1;}
 return (int32_t)(uint32_t)r;
}
void fifa14_largefile_imports(void){
 const char*v=getenv("FIFA14_IO_TRACE");trace=v&&atoi(v);
 dt_add("mmap",big_mmap);dt_add("lseek",big_lseek);
}
