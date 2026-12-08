/* Gunbrella: ajustes de custo em dois shaders do jogo (fonte GLSL ES do game.win), aplicados no glShaderSource.
 * Medido no R36S (Mali-G31, 640x360): bloom 24 iterações = ~36 ms de GPU por quadro; troca de paleta 32 leituras
 * por pixel = boa parte de ~20 ms. Cada troca só acontece se a âncora existir exatamente uma vez.
 *
 *  - Paleta (shader com "paletteTexture" e laço de 32): resultado IDÊNTICO. Pixel com alfa 0 sai
 *    vec4(u_black.rgb, 0) qualquer que seja o casamento (mix(a, b, 0) = a), então o laço é pulado; o laço vai de 31
 *    a 0 com break, que dá o mesmo índice que "último casamento" do original. GB_PALETTE_FAST=0 desliga.
 *  - Bloom (shader com "BloomRange" e "const int Quality = 24;"): APROXIMADO. GB_BLOOM_Q=n (1..24) troca o número
 *    de amostras (mesmo alcance, passo maior). 0 ou ausente = original. */
#ifndef GB_SHADERS_H
#define GB_SHADERS_H
static int gb_replace_once(char **buf, size_t *len, const char *old, const char *rep) {
    char *p = strstr(*buf, old);
    if (!p || strstr(p + 1, old)) return 0;
    size_t ol = strlen(old), rl = strlen(rep), off = (size_t)(p - *buf);
    char *n = (char *)malloc(*len - ol + rl + 1);
    if (!n) return 0;
    memcpy(n, *buf, off);
    memcpy(n + off, rep, rl);
    memcpy(n + off + rl, *buf + off + ol, *len - off - ol + 1);
    free(*buf);
    *buf = n;
    *len = *len - ol + rl;
    return 1;
}

static void gb_shader_fix(char **raw, size_t *len) {
    static int pal = -1, bq = -1;
    if (pal < 0) { const char *e = getenv("GB_PALETTE_FAST"); pal = !(e && e[0] == '0'); }
    if (bq < 0) { const char *e = getenv("GB_BLOOM_Q"); bq = e ? atoi(e) : 0; if (bq < 0 || bq > 24) bq = 0; }
    if (pal && strstr(*raw, "paletteTexture") && strstr(*raw, "match = true;")) {
        char *save = strdup(*raw);
        size_t save_len = *len;
        int ok = gb_replace_once(raw, len, "for (int i = 0; i < 32; i++) {",
                                 "if (refColor.a > 0.0) for (int i = 31; i >= 0; i--) {");
        ok = ok && gb_replace_once(raw, len, "match = true;", "match = true; break;");
        if (!ok && save) { free(*raw); *raw = save; *len = save_len; save = NULL; }
        free(save);
        printf("GB_SHADER palette_fast=%d\n", ok);
    }
    /* Névoa (ruído de valor, 8 noise = 32 cos por pixel): IDÊNTICO. As oitavas /64 e /128 eram calculadas duas vezes
     * (n e n2) e passam a ser uma; pixel com alfa 0 sai inalterado no original (if (color.a > 0.0)), então retorna antes
     * do ruído. GB_FOG_FAST=0 desliga. */
    static int fog = -1;
    if (fog < 0) { const char *e = getenv("GB_FOG_FAST"); fog = !(e && e[0] == '0'); }
    if (fog && strstr(*raw, "float noise(") && strstr(*raw, "camera_x")) {
        char *save = strdup(*raw);
        size_t save_len = *len;
        int ok = gb_replace_once(raw, len, "float n = (noise(vec2(newposition.x/16.0+time",
            "vec4 gb_c = v_vColour * texture2D( gm_BaseTexture, v_vTexcoord ); if (gb_c.a <= 0.0) { gl_FragColor = gb_c; return; }\n"
            "\tfloat gb_n64 = noise(newposition/64.0), gb_n128 = noise(newposition/128.0);\n"
            "\tfloat n = (noise(vec2(newposition.x/16.0+time");
        ok = ok && gb_replace_once(raw, len, "noise(newposition/64.0)*0.3 +noise(newposition/128.0)*0.3 );", "gb_n64*0.3 +gb_n128*0.3 );");
        ok = ok && gb_replace_once(raw, len, "noise(newposition/64.0)*0.5 +noise(newposition/128.0)*0.5 );", "gb_n64*0.5 +gb_n128*0.5 );");
        /* GB_FOG_HASH=1 (APROXIMADO): hash sem cos (24 cos por pixel = ~27 ms no Mali-G31). Mesmo tipo de ruído de
         * valor, padrão diferente. */
        /* GB_FOG_LITE=1/2 (APROXIMADO): oitava trocada pelo valor médio (0,5 x peso). 1 = sem as /16 (4 ruídos, ainda
         * anima pelas /32); 2 = sem /16 e /32 (2 ruídos, névoa parada). */
        const char *fl = getenv("GB_FOG_LITE");
        int lite = fl ? atoi(fl) : 0;
        if (ok && lite >= 1) {
            int a = gb_replace_once(raw, len, "noise(vec2(newposition.x/16.0+time, newposition.y/16.0-time*0.9))*0.2", "0.1");
            a += gb_replace_once(raw, len, "noise(vec2(newposition.x/16.0-time*0.65, newposition.y/16.0))*0.2", "0.1");
            if (lite >= 2) {
                a += gb_replace_once(raw, len, "noise(newposition/32.0 + vec2(time*0.21))*0.2", "0.1");
                a += gb_replace_once(raw, len, "noise(newposition/32.0 + vec2(time*0.4))*0.2", "0.1");
            }
            printf("GB_SHADER fog_lite=%d replaced=%d\n", lite, a);
        }
        const char *fh = getenv("GB_FOG_HASH");
        if (ok && fh && fh[0] == '1') {
            int h = gb_replace_once(raw, len, "return fract( cos( dot( point, vec2(5.237,6.378)))*8463.648);",
                "highp vec2 gb_q = fract(point * vec2(0.1031, 0.1030)); gb_q += dot(gb_q, gb_q.yx + 33.33); return fract((gb_q.x + gb_q.y) * gb_q.x);");
            printf("GB_SHADER fog_hash=%d\n", h);
        }
        if (!ok && save) { free(*raw); *raw = save; *len = save_len; save = NULL; }
        free(save);
        printf("GB_SHADER fog_fast=%d\n", ok);
    }
    /* GB_BLOOM_OFF=1: bloom sem contribuição (preto; o laço vira código morto), como XX_DISABLE_BLOOM do 20XX no RK3326. */
    const char *bo = getenv("GB_BLOOM_OFF");
    if (bo && bo[0] == '1' && strstr(*raw, "BloomRange")) {
        int ok = gb_replace_once(raw, len, "gl_FragColor = v_vColour * color;", "gl_FragColor = vec4(0.0);");
        printf("GB_SHADER bloom_off=%d\n", ok);
    }
    if (bq > 0 && strstr(*raw, "BloomRange")) {
        char rep[64];
        snprintf(rep, sizeof(rep), "const int Quality = %d;", bq);
        int ok = gb_replace_once(raw, len, "const int Quality = 24;", rep);
        printf("GB_SHADER bloom_q=%d ok=%d\n", bq, ok);
    }
}
#endif
