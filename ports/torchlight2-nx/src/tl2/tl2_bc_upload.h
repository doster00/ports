/* torchlight2-nx: upload das texturas BC (DXT1/3/5) no Mali-G31, que não tem S3TC/BPTC (só ETC2/ASTC).
 * O T2 decodifica BC para RGBA8 cheio: o menu do Torchlight abre 15 atlas BC3 2048x2048 = 16 MiB cada em RGBA8 e o
 * R36S (1 GB) bate no piso de memória já no primeiro quadro (sonda e1, 07/12/2026).
 * Aqui: decodifica (decoder block-linear do Zero/ZX), aplica o swizzle do builder, reduz o tamanho TL2_TEX_LOD vezes
 * (padrão 1 = metade; usa os mips do próprio jogo quando existem, senão média 2x2) e sobe em 16 bits:
 * opaco -> RGB565, alfa só 0/255 -> RGBA5551, alfa contínuo -> RGBA4444 (TL2_TEX_16=0 mantém RGBA8).
 * Resultado: ~1/8 do RGBA8 cheio, menor que o próprio BC. A tela é 640x480 e o jogo foi feito para 1280x720,
 * então meia resolução de textura não perde detalhe visível. Só texturas com o menor lado >= TL2_TEX_MIN (128)
 * são reduzidas. Coordenadas normalizadas não mudam; MAX_LEVEL acompanha os níveis enviados. */
#ifndef TL2_BC_UPLOAD_H
#define TL2_BC_UPLOAD_H
static struct {
    int configured;unsigned lod,min_size,packed;
    uint64_t textures,reduced,rgba8_bytes,gl_bytes,kinds[4];
} tl2_bc;
static void tl2_bc_configure(void) {
    if(tl2_bc.configured)return;
    const char *o=getenv("TL2_TEX_LOD");tl2_bc.lod=o?(unsigned)atoi(o):1;if(tl2_bc.lod>3)tl2_bc.lod=3;
    o=getenv("TL2_TEX_MIN");tl2_bc.min_size=o?(unsigned)atoi(o):128;if(tl2_bc.min_size<8)tl2_bc.min_size=8;
    o=getenv("TL2_TEX_16");tl2_bc.packed=o?atoi(o)!=0:1;
    tl2_bc.configured=1;
    printf("TL2_BC_UPLOAD lod=%u min=%u packed16=%u\n",tl2_bc.lod,tl2_bc.min_size,tl2_bc.packed);
}
/* Média 2x2 (lados ímpares/1 repetem a borda). dst pode ser o próprio src (escreve atrás da leitura). */
static void tl2_bc_half(uint8_t *dst,const uint8_t *src,unsigned w,unsigned h) {
    unsigned dw=w>1?w/2:1,dh=h>1?h/2:1;
    for(unsigned y=0;y<dh;y++) {
        unsigned y0=y*2<h?y*2:h-1,y1=y*2+1<h?y*2+1:y0;
        for(unsigned x=0;x<dw;x++) {
            unsigned x0=x*2<w?x*2:w-1,x1=x*2+1<w?x*2+1:x0;
            const uint8_t *a=src+((size_t)y0*w+x0)*4,*b=src+((size_t)y0*w+x1)*4,*c=src+((size_t)y1*w+x0)*4,*d=src+((size_t)y1*w+x1)*4;
            uint8_t *o=dst+((size_t)y*dw+x)*4;
            for(unsigned k=0;k<4;k++)o[k]=(uint8_t)((a[k]+b[k]+c[k]+d[k]+2)>>2);
        }
    }
}
/* 0 opaco, 1 alfa binário, 2 alfa contínuo */
static unsigned tl2_bc_alpha_kind(const uint8_t *rgba,size_t pixels) {
    unsigned kind=0;
    for(size_t i=0;i<pixels;i++){uint8_t a=rgba[i*4+3];if(a!=255){if(a)return 2;kind=1;}}
    return kind;
}
/* Converte no lugar (16 bits ocupam a primeira metade do buffer). */
static void tl2_bc_pack(uint8_t *rgba,size_t pixels,unsigned kind) {
    uint16_t *o=(uint16_t *)rgba;
    for(size_t i=0;i<pixels;i++) {
        const uint8_t *p=rgba+i*4;unsigned r=p[0],g=p[1],b=p[2],a=p[3];uint16_t v;
        if(kind==0)v=(uint16_t)(((r*31+127)/255)<<11|((g*63+127)/255)<<5|((b*31+127)/255));
        else if(kind==1)v=(uint16_t)(((r*31+127)/255)<<11|((g*31+127)/255)<<6|((b*31+127)/255)<<1|(a>=128));
        else v=(uint16_t)(((r*15+127)/255)<<12|((g*15+127)/255)<<8|((b*15+127)/255)<<4|((a*15+127)/255));
        o[i]=v;
    }
}
/* Devolve 1 se tratou a textura (GL já ligado em t->name pelo chamador). */
static unsigned tl2_bc_upload(struct nvn_texture *t,const struct nvn_texture_builder *b) {
    unsigned bc=zero_bc_bytes(b->format);
    if(!bc || zero_bc_float(b->format) || zero_bc_srgb(b->format) || b->target!=1 || !b->levels ||
       t->host_half || t->host_scaled || t->packaged_lazy || t->host_upload_type || t->t2_page.deferred)return 0;
    tl2_bc_configure();
    unsigned lod=0;
    while(lod<tl2_bc.lod && (b->width>>lod)>=tl2_bc.min_size && (b->height>>lod)>=tl2_bc.min_size)lod++;
    unsigned skip=lod<b->levels?lod:b->levels-1,downs=lod-skip,count=b->levels-skip,kind=3;
    GLint alignment;glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);glPixelStorei(GL_UNPACK_ALIGNMENT,tl2_bc.packed?2:4);
    unsigned out_w=0,out_h=0;uint64_t gl_bytes=0;
    for(unsigned j=0;j<count;j++) {
        unsigned level=skip+j,w=b->width>>level,h=b->height>>level;
        if(!w)w=1;
        if(!h)h=1;
        size_t bytes=(size_t)w*h*4;uint8_t *rgba=malloc(bytes);
        if(!rgba)stop("TL2_BC_MEMORY",nvn_caller,bytes,21);
        zero_texture_bc_pixels(t,level,NULL,rgba,bytes);
        tl2_swizzle_rgba8(rgba,(size_t)w*h,b->swizzle);
        for(unsigned d=0;d<downs;d++){tl2_bc_half(rgba,rgba,w,h);if(w>1)w>>=1;if(h>1)h>>=1;}
        if(!j){out_w=w;out_h=h;kind=tl2_bc.packed?tl2_bc_alpha_kind(rgba,(size_t)w*h):3;}
        GLenum format=kind==0?GL_RGB:GL_RGBA,type=kind==0?GL_UNSIGNED_SHORT_5_6_5:kind==1?GL_UNSIGNED_SHORT_5_5_5_1:
            kind==2?GL_UNSIGNED_SHORT_4_4_4_4:GL_UNSIGNED_BYTE;
        if(kind<3)tl2_bc_pack(rgba,(size_t)w*h,kind);
        glTexImage2D(GL_TEXTURE_2D,(GLint)j,format,w,h,0,format,type,rgba);
        gl_bytes+=(uint64_t)w*h*(kind<3?2:4);
        free(rgba);
    }
    glTexParameteri(GL_TEXTURE_2D,0x813d /* GL_TEXTURE_MAX_LEVEL, GLES3 */,(GLint)count-1);
    glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);
    GLenum error=glGetError();if(error)stop("TL2_BC_UPLOAD_GL",nvn_caller,error,21);
    t->tl2_bc_reduced=1;
    uint64_t full=0;for(unsigned i=0;i<b->levels;i++){uint64_t w=b->width>>i,h=b->height>>i;full+=(w?w:1)*(h?h:1)*4;}
    tl2_bc.textures++;tl2_bc.reduced+=lod>0;tl2_bc.rgba8_bytes+=full;tl2_bc.gl_bytes+=gl_bytes;tl2_bc.kinds[kind]++;
    if(tl2_bc.textures<=4 || !(tl2_bc.textures%50))
        printf("TL2_BC_TEXTURE n=%"PRIu64" id=%"PRIu64" format=0x%x %ux%u levels=%u -> %ux%u levels=%u kind=%u total-gl-MiB=%"PRIu64" rgba8-would-be-MiB=%"PRIu64" kinds=%"PRIu64"/%"PRIu64"/%"PRIu64"/%"PRIu64"\n",
               tl2_bc.textures,t->id,b->format,b->width,b->height,b->levels,out_w,out_h,count,kind,tl2_bc.gl_bytes>>20,tl2_bc.rgba8_bytes>>20,
               tl2_bc.kinds[0],tl2_bc.kinds[1],tl2_bc.kinds[2],tl2_bc.kinds[3]);
    return 1;
}
#endif
