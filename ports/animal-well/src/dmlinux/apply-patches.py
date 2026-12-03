#!/usr/bin/env python3
"""Ajustes do dmlinux no checkout do DroidPlay Core (f9c4792). Idempotente; cada ajuste fica atrás de uma macro do build Linux.

Uso: python3 apply-patches.py <checkout droidplay>
"""
import sys
from pathlib import Path

PATCHES = [
    # 1) Saída de thread do guest sem desenrolar a pilha.
    # A glibc faz pthread_exit com _Unwind_ForcedUnwind, que percorre a pilha por DWARF e cai nos quadros que o host
    # deixou para trás (o bionic não desenrola). RG43H 01/12/2026: SIGSEGV em libgcc_s _Unwind_ForcedUnwind ← pthread_exit
    # ← thread_exit. No Linux: setjmp no thread_main, longjmp no thread_exit e return normal da função da thread.
    ("dm/host/hle_thread.c",
     "static void *thread_main(void *p) {\n    thr_t *t = p;\n",
     "#ifdef DM_GLIBC_EXIT\n#include <setjmp.h>\n"
     "static __thread jmp_buf t_exit_jb; static __thread int t_exit_armed;   // dmlinux: thread_exit volta aqui sem desenrolar (glibc)\n"
     "#endif\n"
     "static void *thread_main(void *p) {\n    thr_t *t = p;\n"),
    ("dm/host/hle_thread.c",
     "    t->host_sp = (uintptr_t)__builtin_frame_address(0) & ~(uintptr_t)15;   // below it only this frame, which is never returned to\n",
     "    t->host_sp = (uintptr_t)__builtin_frame_address(0) & ~(uintptr_t)15;   // below it only this frame, which is never returned to\n"
     "#ifdef DM_GLIBC_EXIT\n    if (setjmp(t_exit_jb)) return NULL;   // dmlinux: ExitThread do guest; a glibc encerra a thread sem forced unwind\n"
     "    t_exit_armed = 1;\n#endif\n"),
    ("dm/host/hle_thread.c",
     "#if defined(__aarch64__)\n    // pthread_exit on the host thread's own stack",
     "#ifdef DM_GLIBC_EXIT\n    if (t_exit_armed) longjmp(t_exit_jb, 1);\n#endif\n"
     "#if defined(__aarch64__)\n    // pthread_exit on the host thread's own stack"),
    # 2) Instância Vulkan com VK_KHR_display no lugar de VK_KHR_android_surface (front_linux.c faz a superfície direto no painel).
    ("dm/android/gfx_vk.c",
     '    if (has_ext(ie, ni, "VK_KHR_surface") && has_ext(ie, ni, "VK_KHR_android_surface")) {',
     '#ifdef DM_LINUX_DISPLAY   // dmlinux: painel por VK_KHR_display (front_linux.c)\n'
     '    if (has_ext(ie, ni, "VK_KHR_surface") && has_ext(ie, ni, "VK_KHR_display")) { iext[nie++] = "VK_KHR_surface"; iext[nie++] = "VK_KHR_display"; g_vk.has_surface = 1; }\n'
     '    if (0) {\n'
     '#else\n'
     '    if (has_ext(ie, ni, "VK_KHR_surface") && has_ext(ie, ni, "VK_KHR_android_surface")) {\n'
     '#endif\n'),
    # 3) Diagnóstico: DM_SPV_DUMP=<pasta> grava cada módulo SPIR-V como o driver o recebe (depois das reescritas do host), para reproduzir fora do jogo.
    ("dm/android/gfx_vk_lmod.inc",
     "    uint64_t t0 = clock_gettime_nsec_np(CLOCK_MONOTONIC);\n    if (vkCreateShaderModule(g_vk.dev, &ci, NULL, &m) != VK_SUCCESS) { LOG(\"[RED] [vk] shader module %s refused by the driver\", what);",
     "    uint64_t t0 = clock_gettime_nsec_np(CLOCK_MONOTONIC);\n"
     "#ifdef DM_SPV_DUMP_ON\n"
     "    { const char *dd = getenv(\"DM_SPV_DUMP\"); static _Atomic int seq; if (dd && *dd) { const char *b = strrchr(what, '/'); char p[700];\n"
     "      snprintf(p, sizeof p, \"%s/%03d_%s\", dd, atomic_fetch_add(&seq, 1), b ? b + 1 : what); FILE *f = fopen(p, \"wb\"); if (f) { fwrite(code, 4, nw, f); fclose(f); } } }\n"
     "#endif\n"
     "    if (vkCreateShaderModule(g_vk.dev, &ci, NULL, &m) != VK_SUCCESS) { LOG(\"[RED] [vk] shader module %s refused by the driver\", what);"),
    # 4) Desempenho na Mali: as dependências de cada render pass eram ALL_COMMANDS -> ALL_GRAPHICS (uma barreira completa por passe), o que impede
    # a GPU de sobrepor a geometria do passe seguinte aos pixels do anterior. Micro-benchmark no RG43H (src/dmlinux/tools/vkpasses.c): 60 passes
    # 320x180 com 10 amostras, 631 -> 478 us/passe. Estreitas: saída/fragment -> fragment; transferências/compute -> qualquer leitura do passe;
    # saída -> fragment. Transferências e cópias continuam com o cb_barrier completo. Vale para jogos cujos shaders não leem no vertex o que um
    # passe anterior desenhou nem escrevem em storage (Animal Well: conferido nos 46 res.json). DM_VK_NARROW_PASS=0 volta ao original.
    ("dm/android/gfx_vk_draw.inc",
     "    VkRenderPassCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = na, .pAttachments = at, .subpassCount = 1, .pSubpasses = &sp, .dependencyCount = 2, .pDependencies = dep};\n",
     "    VkRenderPassCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = na, .pAttachments = at, .subpassCount = 1, .pSubpasses = &sp, .dependencyCount = 2, .pDependencies = dep};\n"
     "#ifdef DM_LINUX_NARROW\n"
     "    static int narrow = -1; if (narrow < 0) { const char *e = getenv(\"DM_VK_NARROW_PASS\"); narrow = e && *e ? atoi(e) : 0; LOG(\"[vk] dmlinux: render pass dependencies, DM_VK_NARROW_PASS=%d (0 as the replay makes them, 1 narrowed, 2 entry only, 3 exit only)\", narrow); }\n"
     "    const VkPipelineStageFlags frag = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;\n"
     "    const VkAccessFlags att_w = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;\n"
     "    const VkAccessFlags rd_all = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;\n"
     "    VkSubpassDependency depn[3] = {\n"
     "        {VK_SUBPASS_EXTERNAL, 0, frag, frag, att_w, rd_all, 0},\n"
     "        {VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT,\n"
     "         VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, 0},\n"
     "        {0, VK_SUBPASS_EXTERNAL, frag, frag, att_w, rd_all, 0}};\n"
     "    // 1: entrada e saída estreitas; 2: só a entrada (saída original); 3: só a saída (entrada original) — para achar o furo de sincronização\n"
     "    static VkSubpassDependency mix[3];\n"
     "    if (narrow == 1) { ci.dependencyCount = 3; ci.pDependencies = depn; }\n"
     "    else if (narrow == 2) { mix[0] = depn[0]; mix[1] = depn[1]; mix[2] = dep[1]; ci.dependencyCount = 3; ci.pDependencies = mix; }\n"
     "    else if (narrow == 3) { mix[0] = dep[0]; mix[1] = depn[2]; ci.dependencyCount = 2; ci.pDependencies = mix; }\n"
     "#endif\n"),
    # 5) R36S (Mali-G31 r13, RAM 895 MB, sem swap grande): o jogo pede heap de 2,62 GB; com overcommit heurístico (0) o mprotect RW
    # da reserva PROT_NONE é cobrado de uma vez e falha com ENOMEM (R36S 01/12/2026). Reservas com MAP_NORESERVE não são cobradas.
    ("dm/host/hle_svc.c",
     "uint8_t *raw = mmap(NULL, g_reserve + al, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);",
     "uint8_t *raw = mmap(NULL, g_reserve + al, PROT_NONE, MAP_PRIVATE | MAP_ANON | DM_NORESERVE, -1, 0);"),
    ("dm/host/hle_svc.c",
     "    if (mmap(g_as, g_reserve, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != g_as) die(",
     "    if (mmap(g_as, g_reserve, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_FIXED | DM_NORESERVE, -1, 0) != g_as) die("),
    ("dm/host/hle_svc.c",
     "    if (mmap((void *)lo, hi - lo, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0) != MAP_FAILED) return 1;",
     "    if (mmap((void *)lo, hi - lo, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_FIXED | DM_NORESERVE, -1, 0) != MAP_FAILED) return 1;"),
    # 6) Vulkan 1.0 (Mali-G31 r13 do R36S): instância 1.0 se o driver recusar a 1.1; dispositivo sem estruturas 1.1 na cadeia, com
    # DrawParameters/StorageBuffer/maintenance por extensão; SPIR-V 1.3 rebaixado para 1.0 em vkCreateShaderModule (src/dmlinux/spv10.c).
    ("dm/android/gfx_vk.c",
     "    VkResult r = forced ? VK_ERROR_INITIALIZATION_FAILED : vkCreateInstance(&ic, NULL, &g_vk.inst);\n",
     "    VkResult r = forced ? VK_ERROR_INITIALIZATION_FAILED : vkCreateInstance(&ic, NULL, &g_vk.inst);\n"
     "#ifdef DM_LINUX_VK10\n"
     "    if (r == VK_ERROR_INCOMPATIBLE_DRIVER && !forced) { ai.apiVersion = VK_API_VERSION_1_0; r = vkCreateInstance(&ic, NULL, &g_vk.inst); LOG(\"[vk] dmlinux: driver recusou a instância 1.1; instância 1.0: %s\", vk_result_str(r)); }\n"
     "#endif\n"),
    ("dm/android/gfx_vk.c",
     "    VkDeviceCreateInfo dc = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = en,",
     "#ifdef DM_LINUX_VK10\n"
     "    int dml_v10 = VK_API_VERSION_MAJOR(g_vk.props.apiVersion) == 1 && VK_API_VERSION_MINOR(g_vk.props.apiVersion) == 0;\n"
     "    if (dml_v10) {   // dmlinux: dispositivo Vulkan 1.0 — nada de estruturas 1.1 na cadeia; o equivalente por extensão\n"
     "        en = NULL; uint32_t n2 = 0; vkEnumerateDeviceExtensionProperties(g_vk.pd, NULL, &n2, NULL);\n"
     "        VkExtensionProperties *e2 = calloc(n2 ? n2 : 1, sizeof *e2); vkEnumerateDeviceExtensionProperties(g_vk.pd, NULL, &n2, e2);\n"
     "        static const char *x10[] = {\"VK_KHR_shader_draw_parameters\", \"VK_KHR_storage_buffer_storage_class\", \"VK_KHR_maintenance1\", \"VK_KHR_maintenance2\"};\n"
     "        for (int k = 0; k < 4; k++) { if (!has_ext(e2, n2, x10[k])) LOG(\"[RED] [vk] dmlinux: Vulkan 1.0 sem %s\", x10[k]); else if (nde < 20) dext[nde++] = x10[k]; }\n"
     "        free(e2); LOG(\"[vk] dmlinux: dispositivo Vulkan 1.0 (%s): extensões no lugar do núcleo 1.1, SPIR-V rebaixado para 1.0\", g_vk.props.deviceName);\n"
     "    }\n"
     "#endif\n"
     "    VkDeviceCreateInfo dc = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = en,"),
    ("dm/android/gfx_vk.c",
     "    vkGetDeviceQueue(g_vk.dev, g_vk.qf, 0, &g_vk.q);\n    fl_device_made();\n",
     "    vkGetDeviceQueue(g_vk.dev, g_vk.qf, 0, &g_vk.q);\n    fl_device_made();\n"
     "#ifdef DM_LINUX_VK10\n    { void dml_spv10_hook(void); if (dml_v10) dml_spv10_hook(); }\n#endif\n"),
    # 7) Experimento opt-in no shader final identificado por hash; sem FragCoord.
    ('dm/android/gfx_vk_draw.inc', 'static void draw_dyn_state(VkCommandBuffer c, VkViewport *ov, VkRect2D *osc, int rd) {', 'static int dml_aw_final;\nstatic int dml_aw_div(void) { const char *e = getenv("DM_AW_FINAL_DIV"); int d = e ? atoi(e) : 1; return d == 2 || d == 4 ? d : 1; }\nstatic void draw_dyn_state(VkCommandBuffer c, VkViewport *ov, VkRect2D *osc, int rd) {'),
    ('dm/android/gfx_vk_draw.inc', '    if (!bf_same(c, BF_VP, &g_bf.vp, &v, sizeof v)) vkCmdSetViewport(c, 0, 1, &v);', '    if (!rd && dml_aw_final && P.w == 1280 && P.h == 720) { int d = dml_aw_div(); v.x /= d; v.y /= d; v.width /= d; v.height /= d; }\n    if (!bf_same(c, BF_VP, &g_bf.vp, &v, sizeof v)) vkCmdSetViewport(c, 0, 1, &v);'),
    ('dm/android/gfx_vk_draw.inc', '    resolved:;\n', '    resolved:;\n    dml_aw_final = k.sh[1] && !strcmp(k.sh[1]->key, "85ad86ea910354b5");\n'),

]


def main():
    root = Path(sys.argv[1])
    for rel, old, new in PATCHES:
        p = root / rel
        text = p.read_text(encoding="utf-8")
        if new in text:
            print(f"já aplicado: {rel}")
            continue
        if text.count(old) != 1:
            raise SystemExit(f"âncora não encontrada (ou repetida) em {rel}: {old[:60]!r}")
        p.write_text(text.replace(old, new), encoding="utf-8")
        print(f"aplicado: {rel}")


if __name__ == "__main__":
    main()
