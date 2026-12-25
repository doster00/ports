# Drive a running test (KYN_CTL). usage: go.sh <capture dir name> "<commands>" [seconds to wait]; joins the new screenshots in go.png
cd "$(dirname "$0")/../captures/$1"; for i in $(seq 40); do [ -f ctl ] || break; sleep 0.5; done
rm -f go.png; touch .t; echo "$2" > ctl.tmp && mv ctl.tmp ctl
last=$(echo "$2" | tr ' ' '\n' | grep '^s:' | tail -1 | cut -c3-)
for i in $(seq $((${3:-60}*2))); do [ "$last.ppm" -nt .t ] && break; sleep 0.5; done; sleep 0.3
python ../../scripts/join.py go.png $(echo "$2" | tr ' ' '\n' | sed -n 's/^s:\(.*\)/\1.ppm/p'); grep -a -i -E "exception|error" log.txt | grep -v RTKit | tail -5
