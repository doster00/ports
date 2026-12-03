#!/bin/bash
D=~/re1-hd-work/RE1-Remake-Recomp/framework/third_party/dxbc-spirv
cat $D/meson.build; cat $D/meson_options.txt
for f in $(find $D -name meson.build -not -path '*/submodules/*' -not -path '*/tests/*' | grep -v "^$D/meson.build$"); do echo "== $f"; cat $f; done
