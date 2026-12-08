cd ~/gk/ports/olija/olija; ls -a; ls setup
grep -n -E "^W=|^pm\(\)|pm\(\) |mark\(\)|hlslcc|PMHLSLCC|setup/pmu|asmpatch=|ASMPATCH|DEVICE_ARCH|controlfolder" setup/patchscript | head -40
cat setup/setup.env
