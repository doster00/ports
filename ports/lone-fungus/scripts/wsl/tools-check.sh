for t in zig qemu-aarch64 qemu-aarch64-static aarch64-linux-gnu-objdump llvm-objdump clang gcc Xvfb; do printf "%s: " $t; command -v $t || echo -; done
ls ~ ; ls ~/nsmbw 2>/dev/null | head -30; nproc; free -m | head -2
python3 -c "import capstone;print('capstone',capstone.__version__)"
