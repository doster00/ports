# usage: shot.sh <seconds> <name> <every> <pad script> [glob]   (Git Bash) - build, run in WSL, contact sheet
cd "$(dirname "$0")/.."; mkdir -p captures/$2
ENVS="KYN_SHOT=/mnt/d/Projetos/ports/kynseed/captures/$2 KYN_SHOT_EVERY=$3 KYN_PAD=$4 $EXTRA" bash scripts/all.sh $1 $2 2>&1 | grep -v "kyn. tex\|^  at Micro" | tail -${TAILN:-15}
python scripts/sheet.py captures/$2 captures/$2/sheet.png "${5:-f*.ppm}"
