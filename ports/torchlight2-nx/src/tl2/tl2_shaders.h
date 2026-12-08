/* torchlight2-nx, fase C: shaders do catálogo gerado por scripts/nvn_glslc_to_gles.py (GPL3, junto do fonte T2).
 *
 * 1. Identidade: sha256 do controle (0x850 no SDK 8.2) e do código Maxwell, iguais aos do .NVN em disco.
 *    Programa sem par no catálogo (POST* e skin*_c, cifrados no disco) fica "pendente" como na fase B, e o log
 *    traz os dois hashes para pôr no catálogo depois.
 * 2. Constantes: o fonte do jogo usa blocos std140 (o layout do GLSLC é o mesmo do GL). Cada bloco ativo do
 *    programa GL tem binding = índice NVN; antes do draw, a faixa que o jogo ligou com BindUniformBuffer(s)
 *    nesse índice é copiada para um UBO. Sem uniform por uniform (o caminho do T2 não tem ivec4/struct). */
#ifndef TL2_SHADERS_H
#define TL2_SHADERS_H
#define TL2_SHADER_NONE 0xffffffffu
/* Devolve o índice no catálogo ou TL2_SHADER_NONE; *hashed=1 quando os hashes foram calculados. */
static unsigned tl2_shader_match(uint64_t code,uint64_t control,uint8_t code_hash[32],uint8_t control_hash[32],
                                 unsigned *code_size,unsigned *control_size,unsigned *hashed) {
    *hashed=0;*code_size=*control_size=0;
    const uint8_t *head=nvn_pointer(control,0x40,PROT_READ);
    if(read32(head)!=0x98761234)return TL2_SHADER_NONE;
    unsigned csize=read32(head+0x20);*control_size=csize;
    if(csize!=0x850)return TL2_SHADER_NONE;           /* compute (skin*_c) tem controle maior: fica pendente */
    head=nvn_pointer(control,csize,PROT_READ);
    unsigned ksize=read32(head+0x704);*code_size=ksize;
    if(ksize<0x80 || ksize>(1u<<20))return TL2_SHADER_NONE;
    zero_sha256(head,csize,control_hash);
    zero_sha256(nvn_gpu_pointer(code,ksize,PROT_READ),ksize,code_hash);*hashed=1;
    for(unsigned i=1;i<sizeof(nvn_megaman_shader_bindings)/sizeof(nvn_megaman_shader_bindings[0]);i++) {
        const struct mm_shader_binding *m=&nvn_megaman_shader_bindings[i];
        if(m->code_size==ksize && m->control_size==csize && !memcmp(m->code_hash,code_hash,32) && !memcmp(m->control_hash,control_hash,32))
            return i;
    }
    return TL2_SHADER_NONE;
}

#endif
