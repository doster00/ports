from pathlib import Path
p=Path(r'D:\Projetos\ports\rdr-port\src\vk_fake.inc')
s=p.read_text(); Path(str(p)+'.before-codex').write_text(s)
s=s.replace('    g_queue = *q; g_device = dev; g_qfam = fam;', '    HD_LOG("RD_QUEUE family %u index %u -> %p", fam, idx, *q);\n    if (*q) { g_queue = *q; g_device = dev; g_qfam = fam; }')
p.write_text(s)
