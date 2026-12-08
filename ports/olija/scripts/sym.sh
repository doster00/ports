D=~/gk/target-pmu-armhf/release/pmu-dev
L=~/gk/olija-work/olija/lib
$D sym --help 2>&1 | head -3
for a in "$@"; do echo "== $a"; lib=${a%%+*}; off=${a#*+}; $D sym $L/$lib $off 2>&1 | head -2; nm -D --defined-only $L/$lib 2>/dev/null | sort | awk -v o=$((off)) '{v=strtonum("0x"$1); if(v<=o){n=$3; b=v}} END{printf "  nearest dyn sym: %s +0x%x\n", n, o-b}'; done
