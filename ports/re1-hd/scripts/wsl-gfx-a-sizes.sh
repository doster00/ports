#!/bin/bash
G=~/re1-hd-work/gfx/glsl310
wc -l < $G/sm3_gles_shaders.inc; head -c 400 $G/sm3_gles_shaders.inc; echo
du -sh $G; cat $G/*.vert $G/*.frag | wc -c; ls $G/*.vert $G/*.frag | wc -l
sha256sum ~/re1-hd-work/gfx/sm3gles.cpp | cut -c1-16
