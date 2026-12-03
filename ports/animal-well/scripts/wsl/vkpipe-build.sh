#!/bin/bash
# Compila o vkpipe (aarch64 glibc) e prepara os casos: módulos despejados + shaders mínimos em GLSL.
set -e
SR=/tmp/ts-sysroot/root; O=~/sw/vkpipe; mkdir -p $O/case
clang --target=aarch64-linux-gnu --sysroot=$SR --gcc-install-dir=/usr/lib/gcc-cross/aarch64-linux-gnu/14 -fuse-ld=lld -O1 \
  -I ~/sw/droidplay-core/dm/third_party/vulkan-headers/include -o $O/vkpipe /mnt/d/Projetos/ports/animal-well/src/dmlinux/tools/vkpipe.c -ldl
cp ~/sw/spvdump/001_0b0ac46ce1bb16d0.z.spv $O/case/vs_z.spv; cp ~/sw/spvdump/000_0b0ac46ce1bb16d0.spv $O/case/vs.spv
cp ~/sw/spvdump/004_d301acea51fc3eb6.spv $O/case/fs_ok.spv; cp ~/sw/spvdump/006_956f5e5ef09394f9.spv $O/case/fs_bad.spv
cat > $O/case/min.vert <<'G'
#version 450
layout(location=0) out vec2 uv;
void main(){ uv=vec2(gl_VertexIndex&1, gl_VertexIndex>>1); gl_Position=vec4(uv*2.0-1.0,0,1); }
G
cat > $O/case/size.frag <<'G'
#version 450
layout(set=1,binding=1) uniform sampler2D t;
layout(location=0) in vec2 uv; layout(location=0) out vec4 o;
void main(){ ivec2 s=textureSize(t,0); o=texture(t,uv)*float(s.x)/1280.0; }
G
cat > $O/case/nosize.frag <<'G'
#version 450
layout(set=1,binding=1) uniform sampler2D t;
layout(location=0) in vec2 uv; layout(location=0) out vec4 o;
void main(){ o=texture(t,uv); }
G
for g in min.vert size.frag nosize.frag; do glslangValidator -V --target-env vulkan1.1 -o $O/case/$g.spv $O/case/$g >/dev/null; done
tar -C ~/sw -czf /mnt/d/Projetos/ports/animal-well/build/vkpipe.tgz vkpipe; ls $O/case
