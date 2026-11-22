from pathlib import Path
p = Path(r'D:\Projetos\ports\rdr-port\src\vk_bridge.cpp')
s = p.read_text()
assert 'RD_DIAG' not in s
Path(str(p)+'.before-diag').write_bytes(p.read_bytes())
code = r'''
// RD_DIAG: observe actual driver results without changing rendering behavior.
static unsigned long long rd_draws, rd_indexed, rd_passes;
static ABI_ATTR void b_vkCmdDraw(void *cb, uint32_t v, uint32_t n, uint32_t first, uint32_t inst) {
    static auto real = (void (*)(void *, uint32_t, uint32_t, uint32_t, uint32_t))vk_real("vkCmdDraw");
    __atomic_fetch_add(&rd_draws, 1, __ATOMIC_RELAXED); real(cb,v,n,first,inst);
}
static ABI_ATTR void b_vkCmdDrawIndexed(void *cb, uint32_t v, uint32_t n, uint32_t first, int32_t off, uint32_t inst) {
    static auto real = (void (*)(void *, uint32_t, uint32_t, uint32_t, int32_t, uint32_t))vk_real("vkCmdDrawIndexed");
    __atomic_fetch_add(&rd_indexed, 1, __ATOMIC_RELAXED); real(cb,v,n,first,off,inst);
}
static ABI_ATTR void b_vkCmdBeginRenderPass(void *cb, const void *info, uint32_t contents) {
    static auto real = (void (*)(void *, const void *, uint32_t))vk_real("vkCmdBeginRenderPass");
    __atomic_fetch_add(&rd_passes, 1, __ATOMIC_RELAXED); real(cb,info,contents);
}
static ABI_ATTR VkResult b_vkCreateGraphicsPipelines(void *d, uint64_t cache, uint32_t n, const void *ci, const void *a, uint64_t *out) {
    static auto real = (VkResult (*)(void *, uint64_t, uint32_t, const void *, const void *, uint64_t *))vk_real("vkCreateGraphicsPipelines");
    VkResult r=real(d,cache,n,ci,a,out);
    static unsigned calls; unsigned c=__atomic_add_fetch(&calls,1,__ATOMIC_RELAXED);
    if(r || c<=5) HD_LOG("RD_DIAG graphics pipeline call %u count %u result %d",c,n,r);
    return r;
}
static ABI_ATTR VkResult b_vkCreateShaderModule(void *d, const void *ci, const void *a, uint64_t *out) {
    static auto real = (VkResult (*)(void *, const void *, const void *, uint64_t *))vk_real("vkCreateShaderModule");
    VkResult r=real(d,ci,a,out); if(r) HD_LOG("RD_DIAG shader result %d",r); return r;
}
'''
s=s.replace('#define OVR(n)',code+'\n#define OVR(n)')
s=s.replace('static DynLibFunction overrides[] = {','static DynLibFunction overrides[] = {\n    OVR(vkCmdDraw), OVR(vkCmdDrawIndexed), OVR(vkCmdBeginRenderPass), OVR(vkCreateGraphicsPipelines), OVR(vkCreateShaderModule),')
# Counts are declared before present wrapper so it can report them.
s=s.replace('static unsigned long long rd_draws, rd_indexed, rd_passes;','')
s=s.replace('static ABI_ATTR VkResult b_vkQueuePresentKHR','static unsigned long long rd_draws, rd_indexed, rd_passes;\nstatic ABI_ATTR VkResult b_vkQueuePresentKHR')
s=s.replace('    hd_frame_done();','    static unsigned frames;\n    if (++frames % 120 == 0) HD_LOG("RD_DIAG frames %u draws %llu indexed %llu passes %llu", frames, __atomic_load_n(&rd_draws,__ATOMIC_RELAXED), __atomic_load_n(&rd_indexed,__ATOMIC_RELAXED), __atomic_load_n(&rd_passes,__ATOMIC_RELAXED));\n    hd_frame_done();')
p.write_text(s)
