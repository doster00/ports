from pathlib import Path
p=Path(r'D:\Projetos\ports\rdr-port\src\vk_bridge.cpp')
s=p.read_text()
old='    VkResult r=real(d,ci,a,out); if(r) HD_LOG("RD_DIAG shader result %d",r); return r;'
new=r'''
    std::vector<uint32_t> trimmed;
    uint8_t adjusted[40];
    if (getenv("RD_TRIM_UNUSED")) {
        size_t bytes; const uint32_t *words;
        memcpy(&bytes,(const char *)ci+24,sizeof(bytes));
        memcpy(&words,(const char *)ci+32,sizeof(words));
        bool safe=bytes>=20 && bytes%4==0 && words[0]==0x07230203;
        size_t count=bytes/4;
        for(size_t i=5; safe && i<count;) {
            uint32_t n=words[i]>>16, op=words[i]&65535;
            if(!n || i+n>count) { safe=false; break; }
            if(op==29 || (op==17 && n==2 && words[i+1]>=5301 && words[i+1]<=5312 && words[i+1]!=5302)) safe=false;
            i+=n;
        }
        if(safe) {
            trimmed.assign(words,words+5);
            for(size_t i=5;i<count;) {
                uint32_t n=words[i]>>16, op=words[i]&65535;
                bool drop=op==17 && n==2 && words[i+1]==5302;
                if(op==10 && n>1) {
                    const char *ext=(const char *)(words+i+1);
                    const char expected[]="SPV_EXT_descriptor_indexing";
                    if((n-1)*4>=sizeof(expected) && !memcmp(ext,expected,sizeof(expected))) drop=true;
                }
                if(!drop) trimmed.insert(trimmed.end(),words+i,words+i+n);
                i+=n;
            }
            if(trimmed.size()!=count) {
                memcpy(adjusted,ci,40); bytes=trimmed.size()*4; const void *data=trimmed.data();
                memcpy(adjusted+24,&bytes,sizeof(bytes)); memcpy(adjusted+32,&data,sizeof(data)); ci=adjusted;
                static unsigned reports; if(reports++<8) HD_LOG("RD_DIAG removed unused descriptor indexing declaration");
            }
        }
    }
    VkResult r=real(d,ci,a,out); if(r) HD_LOG("RD_DIAG shader result %d",r); return r;'''
assert old in s
p.write_text(s.replace(old,new))
