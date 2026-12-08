# show.sh <arquivo> <regex> <linhas>
cd ~/gk/olija/decomp/all
n=$(grep -n "$2" "$1" | head -1 | cut -d: -f1)
sed -n "${n},$((n+$3))p" "$1" | grep -v '^\s*$'
