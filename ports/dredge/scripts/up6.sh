L=/roms/ports/dredge/lib/libil2cpp.so
sudo perf probe -q -d 'probe_libil2cpp:*' 2>/dev/null
while read a; do sudo perf probe -q -x $L -a "$a" 2>/dev/null; done < /tmp/mnlist
echo "probes: $(sudo perf probe -l 2>/dev/null | wc -l)"
pid=$(pgrep -x ua_host64)
sudo perf stat -e 'probe_libil2cpp:*' -p $pid -- sleep 4 2>&1 | awk '/probe_libil2cpp/ && $1 != "0" {print $1, $2}'
sudo perf probe -q -d 'probe_libil2cpp:*'
