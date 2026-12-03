#!/bin/bash
cd ~/gk/infinitevania/decomp
grep -n -E "void (Start|Awake|OnEnable)\(" PlayerController.cs
grep -n -E "LoadScene|sceneLoaded" --include=*.cs -r . | grep -v "^./Unity\|^./TMPro\|^./Cinemachine" | cut -c1-160 | head -15
