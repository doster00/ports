root=/roms/ports/boteallotus
tail -n 4 "$root/patchlog.txt"
for pid in $(pgrep -x pmu); do
    ps -p "$pid" -o pid,etime,pcpu,rss,stat,wchan:24
    sudo -n cat "/proc/$pid/io"
done
find "$root/gamedata/.setup" -name '*.obb*' -o -name '*.apk*' | xargs -r ls -lh
sudo -n dmesg | grep -Ei 'out of memory|killed process|oom_reaper|mmc.*error|exfat.*error' | tail -8
