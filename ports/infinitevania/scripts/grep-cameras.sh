#!/bin/bash
cd ~/gk/infinitevania/decomp
grep -rn -E '"Game Camera|Camera\.main|GetComponent<Camera>|Camera\.allCameras|FindObjectsOfType<Camera>|renderPostProcessing|UniversalAdditionalCameraData|cullingMask' --include=*.cs . | grep -v '^./Unity\|^./TMPro\|^./Cinemachine' | cut -c1-200 | head -50
