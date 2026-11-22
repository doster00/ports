from pathlib import Path
p=Path(r'D:\Projetos\ports\rdr-port\src\vk_bridge.cpp')
s=p.read_text()
code=r'''
static ABI_ATTR VkResult b_vkCreateDescriptorSetLayout(void *d,const void *ci,const void *a,uint64_t *out) {
    static auto real=(VkResult (*)(void *,const void *,const void *,uint64_t *))vk_real("vkCreateDescriptorSetLayout");
    uint32_t n=rd32(ci,20); const uint8_t *bindings; memcpy(&bindings,(const char *)ci+24,8);
    static unsigned calls; if(calls++<20) {
        HD_LOG("RD_LAYOUT flags %u bindings %u",rd32(ci,16),n);
        for(uint32_t i=0;i<n && i<20;i++) HD_LOG("RD_LAYOUT binding %u type %u count %u stages %x",rd32(bindings+i*24,0),rd32(bindings+i*24,4),rd32(bindings+i*24,8),rd32(bindings+i*24,12));
    }
    return real(d,ci,a,out);
}
'''
s=s.replace('#define OVR(n)',code+'\n#define OVR(n)').replace('static DynLibFunction overrides[] = {','static DynLibFunction overrides[] = {\n    OVR(vkCreateDescriptorSetLayout),')
p.write_text(s)
