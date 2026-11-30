#!/usr/bin/env python3
"""Reuse the repeated unsigned conversion in CalcMixParam's generated body."""
from pathlib import Path
import re
import sys

FUNC = "func_802821E0"
CALL = "MKW_STATIC_TRANSLATED_CALL(0x802DCC4Cu, func_802DCC4C, ctx);"
# Both conversion blocks must do the same multiply, spill, call and reload.
# Between them only the local compare against 65535 changes CR0. The value in
# ctx->cr is left by the first call and is exactly what the second call restores.
PAIR = re.compile(
    r"(?P<conversion>    f0\.d = MemoryInline::FlatReadFloat32\(\(r2 \+ -17736\)\);\n"
    r"    f1\.d = PpcFmulsInline\(f0\.d, f\d+\.d\);\n"
    r"    ctx->gpr\[1\] = r1;\n    ctx->gpr\[3\] = r3;\n    ctx->gpr\[4\] = r4;\n"
    r"    ctx->fpr\[0\] = f0;\n    ctx->fpr\[1\] = f1;\n    ctx->fpr\[2\] = f2;\n"
    r"    ctx->fpr\[3\] = f3;\n    ctx->fpr\[4\] = f4;\n    ctx->cr = cr;\n"
    + "    " + re.escape(CALL) + "\n"
    r"    r1 = ctx->gpr\[1\];\n    r3 = ctx->gpr\[3\];\n    r4 = ctx->gpr\[4\];\n"
    r"    f0 = ctx->fpr\[0\];\n    f2 = ctx->fpr\[2\];\n    f3 = ctx->fpr\[3\];\n"
    r"    f4 = ctx->fpr\[4\];\n    cr = ctx->cr;\n)"
    r"(?P<between>    SetCRResident\(cr, xer, 0, static_cast<uint32_t>\(r3\), static_cast<uint32_t>\(65535\)\);\n"
    r"\}\n\nloc_[0-9A-F]+:\n\{\n    if \(\(\(cr & 0x80000000u\) == 0\)\) \{\n"
    r"        goto loc_[0-9A-F]+;\n    \}\n\}\n\nloc_[0-9A-F]+:\n\{\n)"
    r"(?P=conversion)"
    r"(?P<exit>    goto loc_[0-9A-F]+;\n\})"
)


def reuse(pair):
    original = pair["conversion"]
    return (
        original + pair["between"]
        + "    if (reuseMixConversion && !verifyMixConversion) {\n        cr = ctx->cr;\n    } else {\n"
        + "        const auto before = verifyMixConversion ? snapshotMixConversion(ctx) : MixConversionResult{};\n"
        + "".join("    " + line for line in original.splitlines(keepends=True))
        + "        if (verifyMixConversion) {\n"
        + "            static thread_local unsigned checks = 0;\n"
        + "            if (snapshotMixConversion(ctx) != before)\n"
        + '                std::fprintf(stderr, "[audio] mix-conversion: MISMATCH\\n");' + "\n"
        + "            else if (++checks == 512)\n"
        + '                std::fprintf(stderr, "[audio] mix-conversion: 512 comparisons matched\\n");' + "\n"
        + "        }\n    }\n" + pair["exit"]
    )


def main():
    shards = Path(sys.argv[1])
    marker = f'extern "C" void {FUNC}(CpuContext* MKW_RESTRICT ctx)\n{{\n'
    matches = []
    for shard in sorted((shards / "base_common").glob("*.cpp")):
        code = shard.read_text()
        position = code.find(marker)
        if position >= 0:
            matches.append((shard, code, position))
    if len(matches) != 1:
        raise SystemExit(f"esperava uma definição de {FUNC}, achei {len(matches)}")
    shard, code, position = matches[0]
    begin = position + len(marker)
    end = code.index("\n#line ", begin)
    selected = code[begin:end]
    if "reuseMixConversion" in selected:
        raise SystemExit(f"{FUNC} já está ajustada")
    optimized, count = PAIR.subn(reuse, selected)
    if count != 16:
        raise SystemExit(f"esperava 16 pares conferidos, achei {count}; shard preservado")
    settings = (
        '    static const bool allowReuse = std::getenv("NSMBW_AUDIO_NO_CONVERSION_REUSE") == nullptr;\n'
        '    const bool reuseMixConversion = allowReuse && IsBaseTranslatedCpuTargetActive<0x802DCC4Cu>();\n'
        '    static const bool verifyRequested = std::getenv("NSMBW_AUDIO_VERIFY_CONVERSION") != nullptr;\n'
        '    const bool verifyMixConversion = verifyRequested && reuseMixConversion;\n'
        '    using MixConversionResult = std::array<uint64_t, 9>;\n'
        '    const auto snapshotMixConversion = [](const CpuContext* cpu) -> MixConversionResult {\n'
        '        return {cpu->gpr[1], cpu->gpr[3], cpu->gpr[4], cpu->cr,\n'
        '                PpcBitCastToU64Inline(cpu->fpr[0].d), PpcBitCastToU64Inline(cpu->fpr[1].d),\n'
        '                PpcBitCastToU64Inline(cpu->fpr[2].d), PpcBitCastToU64Inline(cpu->fpr[3].d),\n'
        '                PpcBitCastToU64Inline(cpu->fpr[4].d)};\n'
        '    };\n'
    )
    code = code[:position] + "#include <array>\n#include <cstdio>\n#include <cstdlib>\n" + code[position:begin] + settings + optimized + code[end:]
    shard.write_text(code)
    print(f"{shard}: {count} conversões duplicadas ajustadas")


if __name__ == "__main__":
    main()
