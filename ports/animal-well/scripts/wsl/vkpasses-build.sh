#!/bin/bash
# Compila o micro-benchmark vkpasses (aarch64 glibc) com os shaders embutidos.
set -e
O=~/sw/vkpasses; mkdir -p $O; T=/mnt/d/Projetos/ports/animal-well/src/dmlinux/tools
cat > $O/p.vert <<'G'
#version 450
void main(){ vec2 p=vec2((gl_VertexIndex<<1)&2, gl_VertexIndex&2); gl_Position=vec4(p*2.0-1.0,0,1); }
G
cat > $O/p.frag <<'G'
#version 450
layout(set=0,binding=0) uniform sampler2D t;
layout(push_constant) uniform P { int n; } pc;
layout(location=0) out vec4 o;
void main(){ vec2 uv=gl_FragCoord.xy/vec2(textureSize(t,0)); vec4 s=vec4(0.0);
  for(int i=0;i<pc.n;i++){ s+=texture(t, uv+vec2(float(i)-4.5,float(i&3)-1.5)/vec2(textureSize(t,0))); }
  o=s/float(max(pc.n,1))*0.999+vec4(0.001); }
G
for s in vert frag; do glslangValidator -V --target-env vulkan1.1 -x -o $O/p.$s.hex $O/p.$s >/dev/null; { echo "{"; cat $O/p.$s.hex; echo "}"; } > $O/vkpasses_${s:0:1}s.inc; done
SR=/tmp/ts-sysroot/root
clang --target=aarch64-linux-gnu --sysroot=$SR --gcc-install-dir=/usr/lib/gcc-cross/aarch64-linux-gnu/14 -fuse-ld=lld -O2 -I$O \
  -I ~/sw/droidplay-core/dm/third_party/vulkan-headers/include -o $O/vkpasses $T/vkpasses.c -ldl
cp $O/vkpasses /mnt/d/Projetos/ports/animal-well/build/vkpasses; ls -la $O/vkpasses
