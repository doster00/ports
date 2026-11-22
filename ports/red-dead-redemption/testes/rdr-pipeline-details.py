from pathlib import Path
p=Path(r'D:\Projetos\ports\rdr-port\src\vk_bridge.cpp')
s=p.read_text()
needle='VkResult r=real(d,cache,n,ci,a,out);'
insert=r'''
    if(getenv("RD_PIPELINE_DETAILS")) {
        static unsigned details;
        if(details++<6 && n) {
            const uint8_t *stages; memcpy(&stages,(const char *)ci+24,8);
            uint32_t ns=rd32(ci,20);
            for(uint32_t j=0;j<ns;j++) {
                uint64_t module; const char *entry;
                memcpy(&module,stages+j*48+24,8); memcpy(&entry,stages+j*48+32,8);
                HD_LOG("RD_PIPE stage %u module %llx entry %s",rd32(stages+j*48,20),(unsigned long long)module,entry);
            }
        }
    }
    '''
assert needle in s
s=s.replace(needle,insert+needle)
p.write_text(s)
