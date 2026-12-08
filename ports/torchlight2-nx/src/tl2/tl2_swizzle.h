/* torchlight2-nx: swizzle NVN aplicado ao RGBA8 já desfeito do block-linear.
 * O decodificador block-linear do T2 (megaman_blocklinear_rgba8_decode) entrega os bytes como estão; os outros
 * caminhos de upload aplicam o swizzle do TextureBuilder (nvn_texture_decode_rgba). O Ogre do Torchlight cria
 * a arte BGRA como RGBA8 + swizzle 4,3,2,5 (B,G,R,A), medido na sonda c3; sem isto vermelho sai azul.
 * Valores NVN: 0 ZERO, 1 ONE, 2 R, 3 G, 4 B, 5 A. */
#ifndef TL2_SWIZZLE_H
#define TL2_SWIZZLE_H
static void tl2_swizzle_rgba8(uint8_t *rgba,size_t pixels,const uint32_t swizzle[4]) {
    if(swizzle[0]==2 && swizzle[1]==3 && swizzle[2]==4 && swizzle[3]==5)return;
    for(unsigned c=0;c<4;c++)if(swizzle[c]>5)return;   /* inválido: deixa como está (os outros caminhos param) */
    for(size_t i=0;i<pixels;i++,rgba+=4) {
        uint8_t in[4]={rgba[0],rgba[1],rgba[2],rgba[3]};
        for(unsigned c=0;c<4;c++)rgba[c]=swizzle[c]>=2?in[swizzle[c]-2]:(swizzle[c]==1?255:0);
    }
}
#endif
