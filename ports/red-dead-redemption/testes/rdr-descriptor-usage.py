from pathlib import Path
p=Path(r'D:\Projetos\ports\rdr-port\src\vk_bridge.cpp')
s=p.read_text()
code=r'''
static ABI_ATTR void b_vkUpdateDescriptorSets(void *d,uint32_t n,const void *writes,uint32_t nc,const void *copies) {
    static auto real=(void (*)(void *,uint32_t,const void *,uint32_t,const void *))vk_real("vkUpdateDescriptorSets");
    if(getenv("RD_DESCRIPTOR_USAGE")) {
        static uint32_t high[16]={};
        for(uint32_t i=0;i<n;i++) {
            const char *w=(const char *)writes+i*64;
            uint32_t type=rd32(w,36), end=rd32(w,28)+rd32(w,32);
            if(type<16 && end>high[type]) { high[type]=end; if(end<=130 || end%256==0) HD_LOG("RD_USAGE type %u binding %u end %u",type,rd32(w,24),end); }
        }
    }
    real(d,n,writes,nc,copies);
}
'''
s=s.replace('#define OVR(n)',code+'\n#define OVR(n)').replace('static DynLibFunction overrides[] = {','static DynLibFunction overrides[] = {\n    OVR(vkUpdateDescriptorSets),')
p.write_text(s)
