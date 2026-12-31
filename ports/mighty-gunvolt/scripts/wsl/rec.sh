#!/bin/bash
L=~/mgv/runs/$1/log.txt
grep -a -E '^MGV_REC' $L | grep -v -E 'BindColorState|BindBlendState|BindDepthStencil|BindChannelMask|Stencil|Polygon|VertexStream|VertexAttrib|Scissor' | head -${2:-70} | cut -c1-170
