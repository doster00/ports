#!/bin/bash
G=~/re1-hd-work/gfx/try
spirv-dis --raw-id $G/vs_0054347a.spv > $G/vs.dis
grep -n "Decorate\|OpType\|OpConstant \|OpVariable.*Uniform \|OpName %3[0-9] " $G/vs.dis | sed -n 1,90p
