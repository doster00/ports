from pathlib import Path
p=Path.home()/'nsmbw/base-vgx/third_party/vgx/src/vgx_backend_gl.cpp'
b=p.with_name(p.name+'.before-diag16')
if not b.exists(): b.write_bytes(p.read_bytes())
s=p.read_text()
old='G(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, form == 2 ? GL_ONE : GL_ALPHA));'
new='G(glTexParameteri(GL_TEXTURE_2D, 0x8E45 /* GL_TEXTURE_SWIZZLE_A, GLES 3 */, form == 2 ? GL_ONE : GL_ALPHA));'
assert s.count(old)==1
p.write_text(s.replace(old,new))
