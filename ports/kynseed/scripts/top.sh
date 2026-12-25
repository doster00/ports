P=$(pgrep -x mono-sgen | tail -1); [ -z "$P" ] && { echo dead; exit; }
top -H -b -n1 -d 2 -p $P | sed -n 7,18p; grep -E "VmHWM|VmRSS|RssAnon" /proc/$P/status; ls -la ~/work/kynseed/run/Saves
