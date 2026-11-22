#!/bin/bash
cat /home/ark/rdr-shaders/shader-8.spv.txt
grep -E 'maxPerStageDescriptor|shaderSampledImageArrayDynamicIndexing|shaderUniformBufferArrayDynamicIndexing' /home/ark/rdr-validation/gpu.txt
sudo ffmpeg -v error -f kmsgrab -i - -vf hwdownload,format=rgba -frames:v 1 -c:v bmp -y /tmp/rdr-trim.bmp 2>/tmp/rdr-trim-shot.log || cat /tmp/rdr-trim-shot.log
