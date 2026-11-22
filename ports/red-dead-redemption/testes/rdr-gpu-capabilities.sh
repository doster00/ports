#!/bin/bash
vulkaninfo > /home/ark/rdr-validation/gpu.txt 2>/home/ark/rdr-validation/gpu-errors.txt
grep -E 'apiVersion|driverName|descriptorIndexing|runtimeDescriptorArray|descriptorBinding|shader.*NonUniformIndexing|depthClipEnable' /home/ark/rdr-validation/gpu.txt
