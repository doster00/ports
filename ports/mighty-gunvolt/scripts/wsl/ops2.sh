#!/bin/bash
grep -a '^MGV_REC' ~/mgv/runs/${1:-q16}/log.txt | grep -v -E 'Scissor|Viewport|Stencil|Clear' | sed -n "${2:-55},${3:-110}p" | cut -c1-150
