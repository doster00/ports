/* torchlight2-nx (GPL3): nvnTextureReadTexels(texture, view, region, dst) — o "lock" de leitura do Ogre.
 * Lê do armazenamento linear do adaptador (o mesmo que WriteTexels preenche). Textura block-linear
 * (packaged, patch 6) ainda não tem decodificador de volta: devolve zeros e registra. Só nível 0 sem view. */
#ifndef TL2_TEXELS_H
#define TL2_TEXELS_H
/* Textura marcada block-linear pelo patch 6 que o jogo trata como dinâmica (lock/unlock via Read/WriteTexels):
 * passa a linear. Tamanho linear <= block-linear, nível único: o armazenamento já reservado basta. */
static void tl2_texture_cpu_linear(struct nvn_texture *t) {
    static unsigned told;
    if(!t->b.packaged_layout || t->b.levels!=1)return;
    if(told++<8)printf("TL2_TEXTURE_TO_LINEAR id=%" PRIu64 " %ux%u fmt=0x%x was=0x%x lazy=%u\n",t->id,t->b.width,t->b.height,
                       t->b.format,t->b.packaged_layout,t->packaged_lazy);
    t->b.packaged_layout=0;t->packaged_lazy=0;
}
static void tl2_read_texels(struct nvn_frame *f) {
    uint64_t *a=f->args;struct nvn_texture *t=nvn_texture_find(a[0]);
    tl2_texture_cpu_linear(t);
    uint32_t box[6];memcpy(box,nvn_pointer(a[2],sizeof(box),PROT_READ),sizeof(box));
    unsigned bpp=nvn_texture_format_bytes(t->b.format);
    static unsigned told;
    if(!bpp || box[2] || box[5]!=1 || box[0]+box[3]>t->b.width || box[1]+box[4]>t->b.height)
        stop("TL2_READ_TEXELS_CONTRACT",nvn_caller,t->id,20);
    uint64_t row=(uint64_t)box[3]*bpp;
    uint8_t *dst=nvn_pointer(a[3],row*box[4],PROT_READ|PROT_WRITE);
    unsigned zero=t->b.packaged_layout || t->packaged_lazy || a[1];
    if(told++<8)printf("TL2_READ_TEXELS id=%" PRIu64 " fmt=0x%x box=%u,%u %ux%u packaged=%u view=0x%" PRIx64 " zeros=%u\n",
                       t->id,t->b.format,box[0],box[1],box[3],box[4],t->b.packaged_layout,a[1],zero);
    if(zero){memset(dst,0,row*box[4]);return;}
    uint64_t stride=(t->b.flags&0x50)?t->b.stride:(uint64_t)t->b.width*bpp;
    const uint8_t *src=nvn_pointer(t->pool->address+t->b.offset,stride*t->b.height,PROT_READ);
    for(unsigned y=0;y<box[4];y++)memcpy(dst+y*row,src+(box[1]+y)*stride+(uint64_t)box[0]*bpp,row);
}
#endif
