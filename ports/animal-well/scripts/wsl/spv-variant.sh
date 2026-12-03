#!/bin/bash
# Variantes de diagnóstico do 956f (a partir do traduzido original). $1 = nosize: OpImageQuerySizeLod trocado por ivec2(1280,720).
set -e
cd ~/sw/aw-spv; K=956f5e5ef09394f9
[ -f $K.spv.orig ] || cp $K.spv $K.spv.orig
spirv-dis $K.spv.orig -o /tmp/$K.dis
python3 - "$1" /tmp/$K.dis /tmp/$K.var.dis <<'PY'
import re,sys
mode,src,dst=sys.argv[1:]; t=open(src).read()
if mode=='nosize':
    m=re.search(r'^(\s*)(%\S+) = OpImageQuerySizeLod (%\S+) \S+ \S+$', t, re.M)
    ty=m.group(3)
    # constante ivec2(1280,720) no lugar do resultado
    t=t.replace(m.group(0), f'{m.group(1)}{m.group(2)} = OpCopyObject {ty} %dbg_sz')
    t=re.sub(r'^(\s*%int_0 = OpConstant %int 0)$', r'\1\n%dbg_w = OpConstant %int 1280\n%dbg_h = OpConstant %int 720\n%dbg_sz = OpConstantComposite '+ty+' %dbg_w %dbg_h', t, count=1, flags=re.M)
open(dst,'w').write(t)
PY
spirv-as --target-env vulkan1.1 /tmp/$K.var.dis -o $K.spv && spirv-val --target-env vulkan1.1 $K.spv && echo "variante $1 ok"
tar -C ~/sw -czf /mnt/d/Projetos/ports/animal-well/build/aw-spv.tgz aw-spv
