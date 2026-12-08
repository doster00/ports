/* torchlight2-nx, fase C: blocos uniform std140 copiados da faixa NVN ligada (ver tl2_shaders.h). */
#ifndef TL2_UBO_H
#define TL2_UBO_H
#ifndef GL_UNIFORM_BUFFER
#define GL_UNIFORM_BUFFER 0x8A11
#endif
#define TL2_GL_ACTIVE_UNIFORM_BLOCKS 0x8A36
#define TL2_GL_UNIFORM_BLOCK_BINDING 0x8A3F
#define TL2_GL_UNIFORM_BLOCK_DATA_SIZE 0x8A40
#define TL2_GL_UNIFORM_BLOCK_REFERENCED_BY_VERTEX_SHADER 0x8A44
#define TL2_GL_UNIFORM_BLOCK_REFERENCED_BY_FRAGMENT_SHADER 0x8A46
GL_APICALL void GL_APIENTRY glBindBufferBase(GLenum target,GLuint index,GLuint buffer);
GL_APICALL void GL_APIENTRY glGetActiveUniformBlockiv(GLuint program,GLuint index,GLenum pname,GLint *params);

struct tl2_ubo_block {GLuint binding;GLint size;unsigned stages;};
static struct {GLuint program;unsigned count;struct tl2_ubo_block blocks[12];} tl2_ubo_programs[512];
static GLuint tl2_ubo_buffers[16];
static unsigned tl2_ubo_info(GLuint program) {
    unsigned free_slot=512;
    for(unsigned i=0;i<512;i++) {
        if(tl2_ubo_programs[i].program==program)return i;
        if(!tl2_ubo_programs[i].program && free_slot==512)free_slot=i;
    }
    if(free_slot==512)stop("TL2_UBO_PROGRAM_CAPACITY",nvn_caller,program,21);
    GLint n=0;glGetProgramiv(program,TL2_GL_ACTIVE_UNIFORM_BLOCKS,&n);
    if(n<0 || n>12)stop("TL2_UBO_BLOCK_CAPACITY",nvn_caller,(uint64_t)n,21);
    tl2_ubo_programs[free_slot].program=program;tl2_ubo_programs[free_slot].count=(unsigned)n;
    printf("TL2_UBO_PROGRAM program=%u blocks=%d",program,n);
    for(GLint b=0;b<n;b++) {
        GLint binding=0,size=0,vs=0,fs=0;
        glGetActiveUniformBlockiv(program,(GLuint)b,TL2_GL_UNIFORM_BLOCK_BINDING,&binding);
        glGetActiveUniformBlockiv(program,(GLuint)b,TL2_GL_UNIFORM_BLOCK_DATA_SIZE,&size);
        glGetActiveUniformBlockiv(program,(GLuint)b,TL2_GL_UNIFORM_BLOCK_REFERENCED_BY_VERTEX_SHADER,&vs);
        glGetActiveUniformBlockiv(program,(GLuint)b,TL2_GL_UNIFORM_BLOCK_REFERENCED_BY_FRAGMENT_SHADER,&fs);
        if(binding<0 || binding>=16 || size<=0 || size>65536)stop("TL2_UBO_BLOCK_LAYOUT",nvn_caller,(uint64_t)binding,24);
        tl2_ubo_programs[free_slot].blocks[b]=(struct tl2_ubo_block){(GLuint)binding,size,(vs?1u:0u)|(fs?2u:0u)};
        printf(" [%d]=%d/%dB/%s%s",b,binding,size,vs?"V":"",fs?"F":"");
    }
    putchar('\n');
    return free_slot;
}
/* Anel de UBO (07/12/2026, lentidão no menu): ~450 draws/quadro x 5 blocos = ~2.250 glBufferData por quadro no
 * Mali. Agora: bloco igual ao último enviado naquele binding não é reenviado; os que mudaram vão juntos para um
 * anel de 4 MiB (glMapBufferRange UNSYNCHRONIZED|INVALIDATE_RANGE, um map por draw) e glBindBufferRange. Ao dar a
 * volta, o anel é órfão (glBufferData NULL: o driver dá memória nova se a GPU ainda lê a antiga) e o cache zera.
 * TL2_UBO_RING=0 volta ao glBufferData por bloco. */
#define TL2_GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT 0x8A34
#define TL2_UBO_RING_BYTES (4u<<20)
GL_APICALL void *GL_APIENTRY glMapBufferRange(GLenum target,GLintptr offset,GLsizeiptr length,GLbitfield access);
GL_APICALL GLboolean GL_APIENTRY glUnmapBuffer(GLenum target);
GL_APICALL void GL_APIENTRY glBindBufferRange(GLenum target,GLuint index,GLuint buffer,GLintptr offset,GLsizeiptr size);
static struct {
    int mode;GLuint buffer;uint32_t align,pos,gen,last_size[16],last_gen[16];
    uint64_t draws,blocks,sent,bytes,wraps;
} tl2_ubo_ring={-1};
static uint8_t tl2_ubo_last[16][65536];
static unsigned tl2_ubo_ring_upload(const struct nvn_program *p,unsigned slot) {
    if(tl2_ubo_ring.mode<0) {
        const char *o=getenv("TL2_UBO_RING");tl2_ubo_ring.mode=!o||strcmp(o,"0");
        printf("TL2_UBO_RING enabled=%d bytes=%u\n",tl2_ubo_ring.mode,TL2_UBO_RING_BYTES);
    }
    if(!tl2_ubo_ring.mode)return 0;
    if(!tl2_ubo_ring.buffer) {
        GLint a=0;glGetIntegerv(TL2_GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT,&a);tl2_ubo_ring.align=a>0&&a<=4096?(uint32_t)a:256;
        glGenBuffers(1,&tl2_ubo_ring.buffer);glBindBuffer(GL_UNIFORM_BUFFER,tl2_ubo_ring.buffer);
        glBufferData(GL_UNIFORM_BUFFER,TL2_UBO_RING_BYTES,NULL,GL_DYNAMIC_DRAW);tl2_ubo_ring.gen=1;
        printf("TL2_UBO_RING buffer=%u align=%u\n",tl2_ubo_ring.buffer,tl2_ubo_ring.align);
    } else glBindBuffer(GL_UNIFORM_BUFFER,tl2_ubo_ring.buffer);
    static uint8_t staging[12][65536];
    unsigned count=tl2_ubo_programs[slot].count,need[12],nneed=0;uint32_t off[12],total=0,all=0;
    const uint32_t mask=tl2_ubo_ring.align-1;
    for(unsigned i=0;i<count;i++)all+=((uint32_t)tl2_ubo_programs[slot].blocks[i].size+mask)&~mask;
    if(tl2_ubo_ring.pos+all>TL2_UBO_RING_BYTES) {
        glBufferData(GL_UNIFORM_BUFFER,TL2_UBO_RING_BYTES,NULL,GL_DYNAMIC_DRAW);
        tl2_ubo_ring.pos=0;tl2_ubo_ring.gen++;tl2_ubo_ring.wraps++;
    }
    for(unsigned i=0;i<count;i++) {
        const struct tl2_ubo_block *b=&tl2_ubo_programs[slot].blocks[i];
        unsigned stage=(b->stages&1)?0:1;uint8_t *s=staging[i];
        struct nvn_range r=nvn_render.uniform[stage][b->binding];
        size_t n=r.address?(r.size<(uint64_t)b->size?(size_t)r.size:(size_t)b->size):0;
        if(n<(size_t)b->size)memset(s+n,0,(size_t)b->size-n);
        if(n)memcpy(s,nvn_gpu_pointer(r.address,n,PROT_READ),n);
        tl2_ubo_ring.blocks++;
        if(tl2_ubo_ring.last_gen[b->binding]==tl2_ubo_ring.gen && tl2_ubo_ring.last_size[b->binding]==(uint32_t)b->size &&
           !memcmp(tl2_ubo_last[b->binding],s,(size_t)b->size))continue;
        need[nneed++]=i;off[i]=total;total+=((uint32_t)b->size+mask)&~mask;
    }
    tl2_ubo_ring.draws++;
    if(nneed) {
        uint8_t *dst=glMapBufferRange(GL_UNIFORM_BUFFER,tl2_ubo_ring.pos,total,0x0002|0x0020|0x0004); /* WRITE|UNSYNCHRONIZED|INVALIDATE_RANGE */
        if(!dst)stop("TL2_UBO_RING_MAP",nvn_caller,glGetError(),21);
        for(unsigned k=0;k<nneed;k++){unsigned i=need[k];memcpy(dst+off[i],staging[i],(size_t)tl2_ubo_programs[slot].blocks[i].size);}
        glUnmapBuffer(GL_UNIFORM_BUFFER);
        for(unsigned k=0;k<nneed;k++) {
            unsigned i=need[k];const struct tl2_ubo_block *b=&tl2_ubo_programs[slot].blocks[i];
            glBindBufferRange(GL_UNIFORM_BUFFER,b->binding,tl2_ubo_ring.buffer,tl2_ubo_ring.pos+off[i],b->size);
            memcpy(tl2_ubo_last[b->binding],staging[i],(size_t)b->size);
            tl2_ubo_ring.last_size[b->binding]=(uint32_t)b->size;tl2_ubo_ring.last_gen[b->binding]=tl2_ubo_ring.gen;
        }
        tl2_ubo_ring.pos+=total;tl2_ubo_ring.sent+=nneed;tl2_ubo_ring.bytes+=total;
    }
    if(!(tl2_ubo_ring.draws%30000))
        printf("TL2_UBO_RING_PROFILE draws=%"PRIu64" blocks=%"PRIu64" sent=%"PRIu64" bytes=%"PRIu64" wraps=%"PRIu64"\n",
               tl2_ubo_ring.draws,tl2_ubo_ring.blocks,tl2_ubo_ring.sent,tl2_ubo_ring.bytes,tl2_ubo_ring.wraps);
    (void)p;return 1;
}
static void tl2_ubo_upload(const struct nvn_program *p,GLuint program) {
    static uint8_t scratch[65536];
    unsigned slot=tl2_ubo_info(program);
    if(tl2_ubo_ring_upload(p,slot))return;
    if(!tl2_ubo_buffers[0])glGenBuffers(16,tl2_ubo_buffers);
    for(unsigned i=0;i<tl2_ubo_programs[slot].count;i++) {
        const struct tl2_ubo_block *b=&tl2_ubo_programs[slot].blocks[i];
        unsigned stage=(b->stages&1)?0:1;
        struct nvn_range r=nvn_render.uniform[stage][b->binding];
        if(b->stages==3 && nvn_render.uniform[1][b->binding].address!=r.address) {
            static unsigned told;
            if(told++<8)printf("TL2_UBO_STAGE_DIFF pair=%u/%u binding=%u vs=0x%"PRIx64"/%"PRIu64" fs=0x%"PRIx64"/%"PRIu64" used=vs\n",
                p->sources[0],p->sources[1],b->binding,r.address,r.size,nvn_render.uniform[1][b->binding].address,nvn_render.uniform[1][b->binding].size);
        }
        size_t n=r.address?(r.size<(uint64_t)b->size?(size_t)r.size:(size_t)b->size):0;
        if(n<(size_t)b->size)memset(scratch+n,0,(size_t)b->size-n);
        if(n)memcpy(scratch,nvn_gpu_pointer(r.address,n,PROT_READ),n);
        else {
            static unsigned told;
            if(told++<8)printf("TL2_UBO_UNBOUND pair=%u/%u stage=%u binding=%u size=%d zero-filled\n",p->sources[0],p->sources[1],stage,b->binding,b->size);
        }
        glBindBuffer(GL_UNIFORM_BUFFER,tl2_ubo_buffers[b->binding]);
        glBufferData(GL_UNIFORM_BUFFER,b->size,scratch,GL_STREAM_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER,b->binding,tl2_ubo_buffers[b->binding]);
    }
}
#endif
