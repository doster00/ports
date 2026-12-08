#!/usr/bin/env python3
# Censo do heap do jogo (DM_GUEST_FILE=1): lê os arquivos do heap por /proc/PID/fd (root), só as partes com dados
# (SEEK_DATA/SEEK_HOLE), e escreve por MB do endereço do guest: páginas com dados, páginas zeradas, bytes comprimidos (zlib 1).
# Uso: sudo python3 r36s-census.py <pid> <saida.tsv>   (o log do host diz "guest AS 0x... " e o tamanho dos arquivos)
import os, sys, zlib, re
pid, out = int(sys.argv[1]), sys.argv[2]
log = open(os.path.expanduser('~ark/tl-test/run.log'), errors='replace').read()
m = re.search(r'guest AS (0x[0-9a-f]+)', log); base = int(m.group(1), 16)
m = re.search(r'guest memory: \d+ files of ([0-9.]+) GB', log); chunk = int(float(m.group(1)) * (1 << 30))
files = []
for fd in os.listdir(f'/proc/{pid}/fd'):
    try: t = os.readlink(f'/proc/{pid}/fd/{fd}')
    except OSError: continue
    m = re.search(r'/guest-\d+-(\d+)\.mem', t)
    if m: files.append((int(m.group(1)), f'/proc/{pid}/fd/{fd}'))
MB, PG, Z = 1 << 20, 4096, bytes(4096)
import hashlib
hs = {}  # hash da página -> [contagem, primeiro MB]
heads = open(out + '.heads', 'wb')
tot = [0, 0, 0]
with open(out, 'w') as o:
    o.write('addr_mb\tdata_pg\tzero_pg\tzlib_kb\n')
    for k, p in sorted(files):
        f = os.open(p, os.O_RDONLY); end = os.fstat(f).st_size; pos = 0
        while pos < end:
            try: d = os.lseek(f, pos, os.SEEK_DATA)
            except OSError: break
            h = os.lseek(f, d, os.SEEK_HOLE)
            a = d - d % MB
            while a < h:
                b = os.pread(f, MB, a); nz = zr = 0; buf = bytearray()
                for i in range(0, len(b), PG):
                    pg = b[i:i + PG]
                    if pg == Z: zr += 1
                    else:
                        nz += 1; buf += pg; h8 = hashlib.blake2b(pg, digest_size=8).digest(); e = hs.get(h8)
                        if e: e[0] += 1
                        else: hs[h8] = [1, (base + k * chunk + a) >> 20]
                if len(b) >= 64: heads.write(((base + k * chunk + a) >> 20).to_bytes(8, 'little') + b[:64])
                c = len(zlib.compress(bytes(buf), 1)) if buf else 0
                tot[0] += nz; tot[1] += zr; tot[2] += c
                o.write(f'{(base + k * chunk + a) >> 20:#x}\t{nz}\t{zr}\t{c >> 10}\n')
                a += MB
            pos = h
        os.close(f)
dup = sum(c - 1 for c, _ in hs.values())
open(out + '.dup', 'w').write(''.join(f'{m:#x}\t{c}\n' for c, m in hs.values() if c > 1))
print(f'páginas repetidas {dup * 4 >> 10} MB em {sum(1 for c, _ in hs.values() if c > 1)} conteúdos distintos')
print(f'dados {tot[0]*4>>10} MB, zeradas {tot[1]*4>>10} MB, zlib1 {tot[2]>>20} MB')
