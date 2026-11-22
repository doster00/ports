from pathlib import Path
p=Path(r'D:\Projetos\ports\rdr-port\src\vk_bridge.cpp')
s=p.read_text()
old='VkResult r=real(d,ci,a,out); if(r) HD_LOG("RD_DIAG shader result %d",r); return r;'
new='''// Opt-in local diagnostic dump of user-provided shaders.
    if (const char *dir=getenv("RD_SHADER_DUMP")) {
        static unsigned sequence; unsigned id=__atomic_add_fetch(&sequence,1,__ATOMIC_RELAXED);
        if(id<=32) {
            size_t bytes; const void *code;
            memcpy(&bytes,(const char *)ci+24,sizeof(bytes));
            memcpy(&code,(const char *)ci+32,sizeof(code));
            char path[512]; snprintf(path,sizeof(path),"%s/shader-%u.spv",dir,id);
            if(FILE *f=fopen(path,"wb")) { fwrite(code,1,bytes,f); fclose(f); }
        }
    }
    VkResult r=real(d,ci,a,out); if(r) HD_LOG("RD_DIAG shader result %d",r); return r;'''
assert old in s
p.write_text(s.replace(old,new))
