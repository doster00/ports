/* Corrida do SDK 18 em nn::audio: a resposta do renderer é montada antes e copiada (VoiceInfo+0x1b8 = buffers consumidos) por cima de uma voz
 * que outra thread acabou de readquirir. GetReleasedWaveBuffer (sdk+0x20df80) solta enquanto consumidos != liberados sem olhar os pendentes
 * (+0x7c), que vão a -1; no console a janela é minúscula, aqui o jogo caía (AUDREN_VOICE_FEATURE_REQUIRED waves=4294967295) e o próximo
 * AppendWaveBuffer escreveria fora do vetor. Só solta com consumidos > liberados, pendentes > 0 e voz já
 * vista pelo renderer (+0x48 = is_new, zerado ao montar o pedido). */
#ifndef LF_AUDIO_H
#define LF_AUDIO_H
#define LF_AUD_SITE (LC2_SDK_BASE + 0x20dfa8ULL)
__asm__(".text\n.align 4\nlf_aud_released:\n ldr x8,[x19]\n ldr w10,[x8,#0x1b8]\n ldr w9,[x8,#0x30]\n ldr w11,[x8,#0x7c]\n sub w12,w10,w9\n"
        " cmp w12,#0\n cset w12,gt\n cmp w11,#0\n cset w11,gt\n and w12,w12,w11\n ldrb w11,[x8,#0x48]\n eor w11,w11,#1\n adrp x16,lf_aud_volta\n ldr x16,[x16,:lo12:lf_aud_volta]\n tst w12,w11\n br x16\n");
extern char lf_aud_released[];
__attribute__((used)) uint64_t lf_aud_volta;
/* sdk+0x20eeb0 (VoiceInfoManager::UpdateOutStatus): limpava is_new e marcava os wave buffers como enviados em toda voz em uso, inclusive nas
 * adquiridas ou alimentadas DEPOIS de o pedido ser montado: o renderer nunca as via como novas e a fila dessincronizava. Confere com o pedido. */
#define LF_AUD_OUT (LC2_SDK_BASE + 0x20eeb0ULL)
static uint64_t lf_aud_out(int32_t *mgr, const uint64_t *st) {
    static uint64_t novas, ondas; void *mx = (uint8_t *)mgr + 0x50;
    ((void (*)(void *))(uintptr_t)(LC2_SDK_BASE + 0x5e6c70ULL))(mx);
    int n = mgr[0]; uint8_t *base = (uint8_t *)(uintptr_t)((uint64_t *)mgr)[1]; struct aud_renderer *r = lf_aud_r;
    for (int i = 0; i < n; i++, st += 2) {
        uint8_t *vi = base + (size_t)i * 0x210; struct aud_voice_in *c = (struct aud_voice_in *)(vi + 0x40);
        if (!c->used) continue;
        const struct aud_voice_in *e = r && (unsigned)i < r->p.voices ? &r->voices[i].input : NULL;
        if (e && c->is_new && !(e->used && e->is_new)) { if (novas++ < 8) printf("LF_AUDIO_JANELA voz nova=%d\n", i); continue; }
        memcpy(vi + 0x1b8, &st[1], 8); memcpy(vi + 0x1b0, &st[0], 8);
        c->is_new = 0; vi[0x198] = 0; vi[0x199] = 0;
        for (int k = 0; k < 4; k++) {
            if (e && !c->wave[k].sent && (e->wave[k].sent || e->wave[k].address != c->wave[k].address)) { if (ondas++ < 8) printf("LF_AUDIO_JANELA buffer voz=%d slot=%d\n", i, k); continue; }
            c->wave[k].sent = 1;
        }
    }
    ((void (*)(void *))(uintptr_t)(LC2_SDK_BASE + 0x5e6c80ULL))(mx);
    return (uint64_t)n * 16;
}
/* main+0x54fcc: a thread de áudio do jogo espera 1 ms (pthread_cond_timedwait) entre atualizações do renderer; cada volta custa ~0,4 ms no A35
 * (dois svc por sinal + 61 KB conferidos) = 40% de um núcleo. O renderer anda em blocos de 5 ms: esperar 5 ms não perde nada. LF_AUDMS=1 volta. */
static void lf_aud_ritmo(void) {
    const char *e = getenv("LF_AUDMS"); uint32_t ms = e && *e ? (uint32_t)atoi(e) : 5; if (ms < 1 || ms > 10) ms = 5;
    uint32_t *s = (uint32_t *)(uintptr_t)(LF_MAIN + 0x54fccULL), ns = ms * 1000000U;
    if (s[0] != 0x52884808U || s[1] != 0x72a001e8U) stop("LF_AUD_RITMO", LF_MAIN + 0x54fccULL, s[0], 24);
    uint8_t *pg = (uint8_t *)((uintptr_t)s & ~4095ULL);
    if (mprotect(pg, 8192, PROT_READ | PROT_WRITE)) stop("LF_HOOK_RW", (uintptr_t)s, (uint64_t)errno, 21);
    s[0] = 0x52800008U | (ns & 0xffffU) << 5; s[1] = 0x72a00008U | (ns >> 16) << 5;
    __builtin___clear_cache((char *)s, (char *)(s + 2));
    if (mprotect(pg, 8192, PROT_READ | PROT_EXEC)) stop("LF_HOOK_RX", (uintptr_t)s, (uint64_t)errno, 21);
    printf("LF_AUDIO_RITMO ms=%u\n", ms);
}
static void lf_aud_install(void) {
    lf_aud_ritmo();
    const uint32_t *s = (const uint32_t *)(uintptr_t)LF_AUD_SITE;
    if (s[1] != 0xb941b90aU || s[2] != 0xb9403109U || s[3] != 0x6b09015fU) stop("LF_AUD_OPCODE", LF_AUD_SITE, s[1], 24);
    lf_aud_volta = LF_AUD_SITE + 16; /* b.ne (solta) / mov x0,xzr */
    lf_hook_entry(LF_AUD_SITE, 0xf9400268U, (void *)lf_aud_released, "audio-liberados");
    lf_hook_entry(LF_AUD_OUT, 0xa9bd7bfdU, (void *)lf_aud_out, "audio-resposta");
}
#endif
