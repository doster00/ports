cd /mnt/d/Projetos/claude/tools/device/miniperf; Z=$(command -v zig || ls ~/zig*/zig ~/tools/zig*/zig ~/.local/zig*/zig 2>/dev/null | head -1); [ -z "$Z" ] && Z=$(grep -rhoE '[^" ]*/zig' /mnt/d/Projetos/ports/lonefungus/src/tools/build.py | head -1); echo "zig=$Z"
$Z cc -target aarch64-linux-gnu.2.17 -O2 -o miniperf miniperf.c && ls -la miniperf
