from pathlib import Path
import re
import sys

hooks = {
    "func_80250E70": ("NsmbwPoseProbeCalcWorld", "void", ""),
    "func_8025DB30": ("NsmbwPoseProbeG3dProc", "uint32_t", "ctx->gpr[4]"),
}


def main():
    shards = Path(sys.argv[1])
    pending = dict(hooks)
    changes = {}
    for shard in sorted((shards / "base_common").glob("*.cpp")):
        code = shard.read_text()
        original = code
        for guest, (probe, parameter, argument) in hooks.items():
            pattern = rf'^extern "C" void {guest}\(CpuContext\* MKW_RESTRICT ctx\)\n\{{\n'
            match = re.search(pattern, code, flags=re.MULTILINE)
            if not match:
                continue
            if guest not in pending or probe in code:
                raise SystemExit(f"entrada duplicada ou já instrumentada: {guest}")
            declaration = f'extern "C" void {probe}({parameter}) noexcept;\n'
            call = f"    {probe}({argument});\n"
            code = code[:match.start()] + declaration + match[0] + call + code[match.end():]
            pending.pop(guest)
        if original != code:
            changes[shard] = code
    if pending:
        raise SystemExit(f"entradas traduzidas ausentes: {', '.join(pending)}")
    for shard, code in changes.items():
        shard.write_text(code)
        print(shard)


if __name__ == "__main__":
    main()
