head -5 ~/gk/pmu-build.log; tail -3 ~/gk/pmu-build.log
ls -la ~/gk/portmaster-unity/runtime/host/out/ 2>&1 | head
ls ~/gk/portmaster-unity/tools/hlslcc/ 2>&1 | head; ls ~/gk/portmaster-unity/tools/hlslcc/out 2>&1 | head
ls ~/gk/portmaster-unity/tools/asmpatch/out/any/asmpatch.dll
cd ~/gk/portmaster-unity && git rev-parse ssbo-frag && git merge-base --is-ancestor last-armhf HEAD && echo "last-armhf é ancestral"; git log --oneline last-armhf..HEAD | wc -l
