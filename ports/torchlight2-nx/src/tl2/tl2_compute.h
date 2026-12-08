/* torchlight2-nx, fase D (07/12/2026): sair do título para o menu.
 *
 * 1. Compute (skin1..4_c, cifrados no disco): o host ainda não executa compute. Com TL2_COMPUTE_SKIP=1,
 *    BindStorageBuffer e DispatchCompute são aceitos sem efeito e contados (malha com skin pode sair errada).
 *    Sem a variável, continuam as paradas legíveis TL2_STORAGE_BUFFER_REQUIRED/TL2_COMPUTE_REQUIRED.
 * 2. TL2_SHADER_DUMP=1: cada programa pendente grava em data/tl2-shader-<id>-<estágio>.bin a janela
 *    [controle-0x80000, controle+0x80000) da memória do jogo (o .NVN decifrado costuma estar em volta do controle)
 *    e em ...-code.bin o código Maxwell. Página não mapeada vira zeros: write() devolve EFAULT sem derrubar. */
#ifndef TL2_COMPUTE_H
#define TL2_COMPUTE_H
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

static int tl2_env_on(const char *name) {const char *v=getenv(name);return v&&!strcmp(v,"1");}

/* 3. Skin na CPU (padrão; TL2_COMPUTE_SKIP=1 volta ao no-op). Fonte dos skin1..4_c (decifrado do runtime,
 *    build/rtdump): local_size_x=64; UBO 0 = mat4 Bone[256] + uint nVerts (offset 16384); SSBO 0 = entrada
 *    {PosXYZ,NrmXYZ} (24 B), SSBO 1 = {uint Idx (4 índices de 8 bits); float Weight[N]} (4+4N B), SSBO 2 = saída.
 *    skin1: out = v*Bone[i0] (sem peso); skinN: out = sum w_k * (v*Bone[i_k]). v*M em GLSL = dot(v, coluna j).
 *    Variante pelo tamanho do controle do programa (0xe48/0x1058/0x1208/0x13b0 = skin1..4, medido em d2).
 *    Gravação: BindStorageBuffer/DispatchCompute entram na fila; a execução é na reprodução, na ordem dos draws. */
struct tl2_range {uint64_t address,size;};
static struct {
    uint64_t dispatches,storage_binds,vertices;
    struct {uint64_t object;unsigned variant;} programs[16];unsigned program_count;
    unsigned current;               /* variante 1..4 do programa compute ligado; 0 = nenhum/desconhecido */
    struct tl2_range ssbo[8],ubo[16];
} tl2_compute;
static void tl2_compute_register(uint64_t object,unsigned control_bytes) {
    unsigned v=control_bytes==0xe48?1:control_bytes==0x1058?2:control_bytes==0x1208?3:control_bytes==0x13b0?4:0;
    if(!v)return;
    for(unsigned i=0;i<tl2_compute.program_count;i++)if(tl2_compute.programs[i].object==object){tl2_compute.programs[i].variant=v;return;}
    if(tl2_compute.program_count<16){tl2_compute.programs[tl2_compute.program_count].object=object;tl2_compute.programs[tl2_compute.program_count++].variant=v;}
    printf("TL2_COMPUTE_PROGRAM object=0x%llx skin%u control=0x%x\n",(unsigned long long)object,v,control_bytes);
}
static void tl2_compute_bind(uint64_t object) {
    tl2_compute.current=0;
    for(unsigned i=0;i<tl2_compute.program_count;i++)if(tl2_compute.programs[i].object==object)tl2_compute.current=tl2_compute.programs[i].variant;
}
static void *nvn_gpu_pointer(uint64_t address,uint64_t size,unsigned permission);
static void tl2_compute_dispatch(uint64_t groups_x,uint64_t groups_y,uint64_t groups_z) {
    unsigned v=tl2_compute.current;
    uint64_t n_dispatch=++tl2_compute.dispatches;
    struct tl2_range u=tl2_compute.ubo[0],in=tl2_compute.ssbo[0],bl=tl2_compute.ssbo[1],out=tl2_compute.ssbo[2];
    if(!v || groups_y!=1 || groups_z!=1 || !u.address || u.size<16388 || !in.address || !bl.address || !out.address) {
        if(n_dispatch<=8)printf("TL2_COMPUTE_DISPATCH_IGNORED variant=%u groups=%llu,%llu,%llu ubo=0x%llx/%llu\n",v,
            (unsigned long long)groups_x,(unsigned long long)groups_y,(unsigned long long)groups_z,(unsigned long long)u.address,(unsigned long long)u.size);
        return;
    }
    const uint8_t *ubo=nvn_gpu_pointer(u.address,16388,PROT_READ);
    uint32_t count;memcpy(&count,ubo+16384,4);
    uint64_t limit=groups_x*64;if(count>limit)count=(uint32_t)limit;
    unsigned stride=4+4*v;
    if((uint64_t)count*24>in.size || (uint64_t)count*24>out.size || (uint64_t)count*stride>bl.size) {
        printf("TL2_COMPUTE_RANGE variant=%u count=%u in=%llu blend=%llu out=%llu\n",v,count,
            (unsigned long long)in.size,(unsigned long long)bl.size,(unsigned long long)out.size);
        return;
    }
    if(!count)return;
    const float *bone=(const float *)ubo;
    const uint8_t *src=nvn_gpu_pointer(in.address,(uint64_t)count*24,PROT_READ);
    const uint8_t *blend=nvn_gpu_pointer(bl.address,(uint64_t)count*stride,PROT_READ);
    uint8_t *dst=nvn_gpu_pointer(out.address,(uint64_t)count*24,PROT_READ|PROT_WRITE);
    for(uint32_t id=0;id<count;id++) {
        float vtx[6],o[6]={0,0,0,0,0,0};memcpy(vtx,src+(size_t)id*24,24);
        const uint8_t *b=blend+(size_t)id*stride;uint32_t idx;memcpy(&idx,b,4);
        for(unsigned k=0;k<v;k++) {
            float w=1.0f;if(v>1)memcpy(&w,b+4+4*k,4);
            const float *m=bone+((idx>>(8*k))&0xff)*16;
            for(unsigned j=0;j<3;j++) {
                const float *c=m+4*j;
                o[j]+=w*(vtx[0]*c[0]+vtx[1]*c[1]+vtx[2]*c[2]+c[3]);
                o[3+j]+=w*(vtx[3]*c[0]+vtx[4]*c[1]+vtx[5]*c[2]);
            }
        }
        memcpy(dst+(size_t)id*24,o,24);
    }
    tl2_compute.vertices+=count;
    if(n_dispatch<=4||!(n_dispatch&(n_dispatch-1)))
        printf("TL2_COMPUTE_SKIN count=%llu variant=%u verts=%u total-verts=%llu\n",(unsigned long long)n_dispatch,v,count,(unsigned long long)tl2_compute.vertices);
}
static int tl2_compute_skip(const char *what,uint64_t arg) {
    static int cfg=-1;if(cfg<0)cfg=tl2_env_on("TL2_COMPUTE_SKIP");
    if(!cfg)return 0;
    uint64_t n=what[0]=='D'?++tl2_compute.dispatches:++tl2_compute.storage_binds;
    if(n<=4||!(n&(n-1)))printf("TL2_COMPUTE_SKIPPED %s count=%llu arg=0x%llx\n",what,(unsigned long long)n,(unsigned long long)arg);
    return 1;
}

static void tl2_dump_range(const char *path,uint64_t start,uint64_t size) {
    int fd=open(path,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0644);if(fd<0)return;
    static const uint8_t zero[4096];unsigned mapped=0;
    for(uint64_t a=start;a<start+size;a+=4096) {
        ssize_t n=write(fd,(const void *)(uintptr_t)a,4096);
        if(n==4096){mapped++;continue;}
        if(n<0&&errno==EFAULT){if(write(fd,zero,4096)!=4096)break;continue;}
        break;
    }
    close(fd);
    printf("TL2_SHADER_DUMP path=%s start=0x%llx bytes=0x%llx mapped-pages=%u\n",path,(unsigned long long)start,(unsigned long long)size,mapped);
}
static void tl2_shader_dump(uint64_t id,unsigned stage,uint64_t code,unsigned code_bytes,uint64_t control) {
    static int cfg=-1;if(cfg<0)cfg=tl2_env_on("TL2_SHADER_DUMP");
    if(!cfg)return;
    char path[96];
    uint64_t start=(control&~UINT64_C(0xfff))-0x80000;
    snprintf(path,sizeof path,"tl2-shader-%llu-%u.bin",(unsigned long long)id,stage);
    tl2_dump_range(path,start,0x100000);
    if(code && code_bytes) {
        snprintf(path,sizeof path,"tl2-shader-%llu-%u-code.bin",(unsigned long long)id,stage);
        tl2_dump_range(path,code&~UINT64_C(0xfff),((code&0xfff)+code_bytes+0xfff)&~UINT64_C(0xfff));
    }
}
#endif
