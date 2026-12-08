/* Crypt Custodian (copiado do Aggelos): comandos IPC que o 20XX/Terminator 2D não usavam. Incluído no ipc.h depois do save.h; chamado logo antes
 * do stop("UNIMPLEMENTED_IPC_COMMAND"). Cada caso registra uma linha AGG_IPC no log. */
#ifndef CC_IPC_H
#define CC_IPC_H

static int agg_ipc_dispatch(uint8_t *buffer, struct session *s, struct ipc_request *req, enum endpoint endpoint,
                            unsigned *state, uint64_t pc) {
    (void)state;
    /* nn::fs::EnsureSaveData: fsp-srv 61 OpenSaveDataInfoReaderBySaveDataSpaceId(u8 space) -> ISaveDataInfoReader.
     * O leitor responde "nenhum save" e o SDK pede 22 CreateSaveDataFileSystem, que aceitamos: o save de verdade é a
     * pasta do host aberta pelo 51 (save.h, T2_SAVE_DIR). */
    if (endpoint == EP_FSP && req->command == 61) {
        struct line l = {0}; text(&l, "AGG_IPC fsp OpenSaveDataInfoReader space="); hex(&l, req->data_size ? req->data[0] : 0xff); emit(&l);
        ipc_child(buffer, s, req, EP_AGG_SAVE_READER, pc); return 1;
    }
    if (endpoint == EP_AGG_SAVE_READER && req->command == 0) {
        if (req->num_outputs >= 1 && req->outputs[0].size)
            memset((void *)(uintptr_t)req->outputs[0].address, 0, req->outputs[0].size);
        uint64_t count = 0;
        ipc_reply(buffer, req->token, 0, &count, 8, 0, req->domain); return 1;
    }
    if (endpoint == EP_FSP && (req->command == 22 || req->command == 23)) {
        struct line l = {0}; text(&l, "AGG_IPC fsp CreateSaveDataFileSystem command="); hex(&l, req->command);
        text(&l, " data="); hex(&l, req->data_size); emit(&l);
        ipc_reply(buffer, req->token, 0, NULL, 0, 0, req->domain); return 1;
    }
    /* nn::oe::GetDefaultDisplayResolution / ...ChangeEvent (ICommonStateGetter 60/61). Modo portátil: 1280x720. */
    if (endpoint == EP_COMMON && req->command == 60) {
        /* AGG_DISPLAY_W/H: resolução informada ao jogo (padrão 1280x720); o FBO do shim usa XX_RENDER_W/H. */
        int32_t wh[2] = {1280, 720};
        const char *dw = getenv("AGG_DISPLAY_W"), *dh = getenv("AGG_DISPLAY_H");
        if (dw && dh && atoi(dw) >= 320 && atoi(dh) >= 180) { wh[0] = atoi(dw); wh[1] = atoi(dh); }
        printf("AGG_DISPLAY_RESOLUTION %dx%d\n", wh[0], wh[1]);
        ipc_reply(buffer, req->token, 0, wh, sizeof(wh), 0, req->domain); return 1;
    }
    if (endpoint == EP_COMMON && req->command == 61) {
        static uint32_t resolution_event;
        ipc_event(buffer, req, &resolution_event, 0, pc); return 1;
    }
    /* ISelfController: os set* de notificação/foco que sobrarem não têm efeito aqui (sem saída). */
    if (endpoint == EP_SELF && !req->num_outputs && !req->copies) {
        struct line l = {0}; text(&l, "AGG_IPC self-stub command="); hex(&l, req->command); text(&l, " data="); hex(&l, req->data_size); emit(&l);
        ipc_reply(buffer, req->token, 0, NULL, 0, 0, req->domain); return 1;
    }
    /* set 9 GetKeyCodeMap2 (mapa do teclado USB): sem teclado, buffer zerado. */
    if (endpoint == EP_SETTINGS && req->command == 9 && req->num_outputs == 1) {
        memset((void *)(uintptr_t)req->outputs[0].address, 0, req->outputs[0].size);
        printf("CC_IPC set GetKeyCodeMap2 size=0x%llx\n", (unsigned long long)req->outputs[0].size);
        ipc_reply(buffer, req->token, 0, NULL, 0, 0, req->domain); return 1;
    }
    /* irs (câmera IR do Joy-Con): 304 GetIrsensorSharedMemoryHandle -> memória compartilhada zerada (0x8000, leitura);
     * 311 GetNpadIrCameraHandle -> handle u32; o resto (ativar/parar/modos) só responde sucesso. Sem câmera = sem dados. */
    if (endpoint == EP_CC_IRS) {
        static unsigned shared_plus_one;
        static unsigned char seen[1024];
        if (req->command < 1024 && !seen[req->command]) { seen[req->command] = 1; printf("CC_IPC irs command=%u data=0x%x out=%u\n", req->command, (unsigned)req->data_size, (unsigned)req->num_outputs); }
        if (req->command == 304) {
            if (!shared_plus_one) shared_plus_one = shared_create(0x8000, 1, pc) + 1;
            uint32_t handle = session_new(EP_SHARED, pc); session_get(handle, pc)->initialized = shared_plus_one - 1;
            ipc_reply(buffer, req->token, 0, NULL, 0, 0, req->domain);
            put32(buffer + 4, read32(buffer + 4) | 0x80000000U); put32(buffer + 8, 2); put32(buffer + 12, handle); return 1;
        }
        if (req->command == 311) {
            uint32_t npad = req->data_size >= 4 ? read32(req->data) : 0, h = npad & 0xff;
            ipc_reply(buffer, req->token, 0, &h, 4, 0, req->domain); return 1;
        }
        for (uint32_t i = 0; i < req->num_outputs; i++)
            if (req->outputs[i].size) memset((void *)(uintptr_t)req->outputs[i].address, 0, req->outputs[i].size);
        ipc_reply(buffer, req->token, 0, NULL, 0, 0, req->domain); return 1;
    }
    /* hid: comandos de configuração sem saída (ex.: 128 SetNpadHandheldActivationMode) não mudam nada aqui. */
    if (endpoint == EP_HID && !req->num_outputs && !req->copies) {
        static unsigned char seen[1024];
        if (req->command < 1024 && !seen[req->command]) { seen[req->command] = 1; printf("CC_IPC hid-stub command=%u data=0x%x\n", req->command, (unsigned)req->data_size); }
        ipc_reply(buffer, req->token, 0, NULL, 0, 0, req->domain); return 1;
    }
    {   /* diagnóstico: o que vai parar em UNIMPLEMENTED_IPC_COMMAND */
        struct line l = {0}; text(&l, "AGG_IPC_MISS endpoint="); hex(&l, endpoint); text(&l, " command="); hex(&l, req->command);
        text(&l, " type="); hex(&l, req->type); text(&l, " data="); hex(&l, req->data_size);
        text(&l, " in="); hex(&l, req->num_inputs); text(&l, " out="); hex(&l, req->num_outputs); text(&l, " domain="); hex(&l, req->domain);
        emit(&l);
    }
    return 0;
}

#endif
