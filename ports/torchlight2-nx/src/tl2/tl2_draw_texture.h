/* torchlight2-nx (GPL3): nvnCommandBufferDrawTexture no replay.
 * Registro: args[0]=handle de textura (texId | samplerId<<32), payload = DrawTextureRegion destino e origem
 * (x0,y0,x1,y1 em float). Desenho: glBlitFramebuffer da textura (FBO de leitura) para o alvo atual, com escala
 * linear. Origem block-linear (packaged) é decodificada do pool na hora, pois o jogo pode preencher o pool
 * depois do nvnTextureInitialize; o conteúdo só é reenviado se os primeiros bytes mudarem.
 * TL2_DRAW_TEXTURE_OFF=1 volta a só registrar. */
#include "tl2_swizzle.h"
#ifndef TL2_DRAW_TEXTURE_H
#define TL2_DRAW_TEXTURE_H
#ifndef GL_READ_FRAMEBUFFER   /* o fonte inclui só GLES2; o contexto é GLES 3.2 (Mali-G31) */
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
GL_APICALL void GL_APIENTRY glBlitFramebuffer(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum);
#endif
static uint64_t tl2_draw_texture_count,tl2_draw_texture_drawn;
static GLuint tl2_draw_texture_fbo;
struct tl2_dt_cache {uint64_t object;uint32_t sum;};
static struct tl2_dt_cache tl2_dt_cache[16];
static uint32_t tl2_dt_sum(const uint8_t *p,size_t n) {
    uint32_t h=2166136261u;size_t step=n>65536?n/65536:1;
    for(size_t i=0;i<n;i+=step)h=(h^p[i])*16777619u;
    return h;
}
static unsigned tl2_dt_upload(struct nvn_texture *t) {
    if(!t->b.packaged_layout)return 1;
    const uint8_t *src=nvn_pointer(t->pool->address+t->b.offset,t->size,PROT_READ);
    uint32_t sum=tl2_dt_sum(src,t->size);unsigned slot=0;
    for(unsigned i=0;i<16;i++){if(tl2_dt_cache[i].object==t->object){if(tl2_dt_cache[i].sum==sum)return 1;slot=i;break;}
        if(!tl2_dt_cache[i].object){slot=i;break;}}
    size_t bytes=(size_t)t->b.width*t->b.height*4;uint8_t *rgba=malloc(bytes);
    if(!rgba)return 0;
    if(!megaman_blocklinear_rgba8_decode(rgba,bytes,src,t->size,t->b.width,t->b.height,t->b.packaged_layout)){free(rgba);return 0;}
    tl2_swizzle_rgba8(rgba,(size_t)t->b.width*t->b.height,t->b.swizzle);
    unsigned nonzero=0;for(size_t i=0;i<bytes;i+=bytes/97+1)nonzero+=rgba[i]!=0;
    glBindTexture(GL_TEXTURE_2D,t->name);GLint alignment;glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,t->b.width,t->b.height,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);free(rgba);
    tl2_dt_cache[slot]=(struct tl2_dt_cache){t->object,sum};t->packaged_uploaded=1;
    printf("TL2_DRAW_TEXTURE_UPLOAD id=%" PRIu64 " %ux%u layout=0x%x sum=0x%08x sampled-nonzero=%u/97\n",t->id,t->b.width,t->b.height,
           t->b.packaged_layout,sum,nonzero);
    return 1;
}
static void tl2_draw_texture(struct nvn_record *r) {
    float d[4],s[4];memcpy(d,r->payload,16);memcpy(s,r->payload+16,16);
    uint64_t handle=r->args[0];
    tl2_draw_texture_count++;
    static const char *off;static int off_cfg;if(!off_cfg){off=getenv("TL2_DRAW_TEXTURE_OFF");off_cfg=1;}
    const char *why=NULL;struct nvn_texture *t=NULL,*target=nvn_render.target;
    if(off && !strcmp(off,"1"))why="disabled";
    else if(nvn_render.pass_skipped || !nvn_render.framebuffer || !target)why="no-target";
    else {
        struct nvn_descriptor *td=nvn_render_descriptor(nvn_replay.texture_pool,1,(uint32_t)handle),
                              *sd=nvn_render_descriptor(nvn_replay.sampler_pool,2,handle>>32);
        struct nvn_sampler *sm=NULL;nvn_render_resources(td,sd,&t,&sm);
        if(!t || !t->name || t->b.target!=1)why="texture";
        else if(t->b.packaged_layout && (t->b.format!=0x25 || t->b.levels!=1))why="packaged-format";
        else if(!t->b.packaged_layout && !t->packaged_lazy)zero_texture_refresh(t);
        if(!why && t->packaged_lazy && !t->b.packaged_layout)why="lazy";
        if(!why && !tl2_dt_upload(t))why="decode";
    }
    if(!why) {
        if(!tl2_draw_texture_fbo)glGenFramebuffers(1,&tl2_draw_texture_fbo);
        float sx=1,sy=1;
        if(target->host_scaled && target->b.width && target->b.height){sx=(float)target->host_width/target->b.width;sy=(float)target->host_height/target->b.height;}
        GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST);if(scissor)glDisable(GL_SCISSOR_TEST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,tl2_draw_texture_fbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t->name,0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,nvn_render.framebuffer);
        glBlitFramebuffer((GLint)s[0],(GLint)s[1],(GLint)s[2],(GLint)s[3],
                          (GLint)(d[0]*sx),(GLint)(d[1]*sy),(GLint)(d[2]*sx),(GLint)(d[3]*sy),GL_COLOR_BUFFER_BIT,GL_LINEAR);
        GLenum error=glGetError();
        glBindFramebuffer(GL_FRAMEBUFFER,nvn_render.framebuffer);
        if(scissor)glEnable(GL_SCISSOR_TEST);
        if(error)why="gl-error";else{tl2_draw_texture_drawn++;target->draws++;}
        if(error)printf("TL2_DRAW_TEXTURE_GL error=0x%x\n",error);
    }
    if(tl2_draw_texture_count<=4 || !(tl2_draw_texture_count&(tl2_draw_texture_count-1)))
        printf("TL2_DRAW_TEXTURE count=%" PRIu64 " handle=0x%" PRIx64 " dst=%g,%g,%g,%g src=%g,%g,%g,%g src-id=%" PRIu64 " target-id=%" PRIu64
               " scaled=%u drawn=%" PRIu64 " skip=%s\n",tl2_draw_texture_count,handle,d[0],d[1],d[2],d[3],s[0],s[1],s[2],s[3],
               t?t->id:0,target?target->id:0,target?target->host_scaled:0,tl2_draw_texture_drawn,why?why:"none");
}
#endif
