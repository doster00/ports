// dmlinux: SPIR-V 1.3 → 1.0 em vkCreateShaderModule, para drivers Vulkan 1.0 (Mali-G31 r13 do R36S, que só aceita SPIR-V 1.0).
// Mesma regra de tools/spv10.py (validada com spirv-val --target-env vulkan1.0 nos 47 módulos do Animal Well e com os 45 pipelines
// criados no G31 em 01/12/2026):
//   - palavra de versão → 1.0;
//   - classe StorageBuffer (12) → declara SPV_KHR_storage_buffer_storage_class; capability DrawParameters (4427) → SPV_KHR_shader_draw_parameters;
//   - capabilities GroupNonUniform* (61..68) declaradas sem uso são removidas; OpModuleProcessed (330) é removido;
//   - um módulo com instrução OpGroupNonUniform* (333..366) vai ao driver como veio (e o driver decide), com uma linha [RED].
// Ligado por gfx_vk.c (apply-patches.py, patch 6) depois de criar um dispositivo Vulkan 1.0.
#include "dm.h"
#include "gfx_vk.h"
#include <stdlib.h>
#include <string.h>

static PFN_vkCreateShaderModule g_next;

static size_t put_ext(uint32_t *o, const char *name) {   // OpExtension "name"
    size_t len = strlen(name) + 1, nw = (len + 3) / 4;
    o[0] = (uint32_t)((1 + nw) << 16) | 10u; memset(o + 1, 0, nw * 4); memcpy(o + 1, name, len - 1);
    return 1 + nw;
}

// Converte w[0..n) em out (capacidade n + 32 palavras). → palavras escritas, 0 se não der para rebaixar
static size_t spv_to_10(const uint32_t *w, size_t n, uint32_t *out) {
    if (n < 5 || w[0] != 0x07230203u) return 0;
    int need_sb = 0, need_dp = 0, has_sb = 0, has_dp = 0;
    for (size_t i = 5; i < n;) {
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (!len || i + len > n) return 0;
        if (op >= 333 && op <= 366) return 0;
        if (op == 17 && len > 1 && w[i + 1] == 4427) need_dp = 1;
        if (op == 32 && len > 2 && w[i + 2] == 12) need_sb = 1;
        if (op == 59 && len > 3 && w[i + 3] == 12) need_sb = 1;
        if (op == 10) { const char *s = (const char *)(w + i + 1);
            if (!strcmp(s, "SPV_KHR_storage_buffer_storage_class")) has_sb = 1;
            if (!strcmp(s, "SPV_KHR_shader_draw_parameters")) has_dp = 1; }
        i += len;
    }
    memcpy(out, w, 5 * 4); out[1] = 0x00010000u;
    size_t o = 5; int added = 0;
    for (size_t i = 5; i < n;) {
        uint32_t op = w[i] & 0xffff, len = w[i] >> 16;
        if (op == 330 || (op == 17 && w[i + 1] >= 61 && w[i + 1] <= 68)) { i += len; continue; }
        if (!added && (op == 10 || op == 11 || op == 14)) {   // extensões antes da primeira OpExtension / OpExtInstImport / OpMemoryModel
            if (need_dp && !has_dp) o += put_ext(out + o, "SPV_KHR_shader_draw_parameters");
            if (need_sb && !has_sb) o += put_ext(out + o, "SPV_KHR_storage_buffer_storage_class");
            added = 1;
        }
        memcpy(out + o, w + i, len * 4); o += len; i += len;
    }
    return o;
}

static VKAPI_ATTR VkResult VKAPI_CALL create_module10(VkDevice d, const VkShaderModuleCreateInfo *ci, const VkAllocationCallbacks *a, VkShaderModule *m) {
    const uint32_t *w = ci->pCode; size_t n = ci->codeSize / 4;
    if (n < 5 || w[0] != 0x07230203u || w[1] <= 0x00010000u) return g_next(d, ci, a, m);
    uint32_t *out = malloc((n + 32) * 4); if (!out) return g_next(d, ci, a, m);
    size_t no = spv_to_10(w, n, out);
    VkResult r;
    if (!no) { static int once; if (!once++) LOG("[RED] [vk] dmlinux: módulo SPIR-V %#x com instruções de subgrupo: vai ao driver 1.0 como veio", w[1]); r = g_next(d, ci, a, m); }
    else { VkShaderModuleCreateInfo c2 = *ci; c2.pCode = out; c2.codeSize = no * 4; r = g_next(d, &c2, a, m); }
    free(out);
    return r;
}

void dml_spv10_hook(void) {
    if (!vkCreateShaderModule || vkCreateShaderModule == create_module10) return;
    g_next = vkCreateShaderModule; vkCreateShaderModule = create_module10;
    LOG("[vk] dmlinux: vkCreateShaderModule rebaixa SPIR-V para 1.0");
}
