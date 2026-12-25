# start an interactive run in the background and take it to the first map. usage: play.sh <capture> [seconds]; EXTRA=env
cd "$(dirname "$0")/.."; mkdir -p captures/$1; C=/mnt/d/Projetos/ports/kynseed/captures/$1
(ENVS="KYN_SHOT=$C KYN_SHOT_EVERY=100000000 KYN_CTL=$C/ctl SHOT=9999 KYN_STAT=1 $EXTRA" bash scripts/all.sh ${2:-900} $1 > captures/$1/out.txt 2>&1 &)
until grep -q "tex title.png" captures/$1/log.txt 2>/dev/null; do sleep 1; done; cat captures/$1/out.txt; sleep 6
echo "A w:60 A w:60 Left w:60 X w:60 X w:100 Start w:30" > captures/$1/ctl
