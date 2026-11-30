# Patch de memória do Skelethrone (GameMaker VM, bytecode 17; conferido no GOG 1.5.5.0).
# O carregador de PC (o_nik_pc_load) chama texturegroup_load em TODOS os grupos na partida (~1,5 GB na RAM).
# Patch: (1) pula a chamada no laço do Create (salto no lugar do "pushi 0", cadeias de referência intactas);
#        (2) na espera do Step, "status > 1" vira "status > -1" para a tela de carga não travar.
# Os grupos passam a carregar sob demanda (texturegroup_set_mode implícito já vem do próprio jogo).
#
# (3) opcional --res WxH: surface_resize(application_surface, 1920, 1080) em o_game_Create_0 passa a usar WxH
#     (o mundo é desenhado em resolução menor e esticado; a GPU do RK3566 não aguenta 1080p). --res 1920x1080 desfaz.
#
# Uso: python skelpatch.py <data.win | game.droid | skelethrone.port> [--check] [--res WxH]
# Num .port (zip) o game.droid precisa estar sem compressão; o CRC é corrigido no lugar.
import struct
import sys
import zipfile
import zlib

PATCHES = [
    # entrada de CODE, deslocamento relativo, palavra antiga, palavra nova
    ('gml_Script____struct___40_gml_Object_o_nik_pc_load_Create_0', 560, 0x840F0000, 0xB6000007),
    ('gml_Object_o_nik_pc_load_Step_0', 328, 0x840F0001, 0x840FFFFF),
]


RES_ENTRY = 'gml_Object_o_game_Create_0'
# pushi altura / pushi largura antes de display_set_gui_size (5232/5240) e de surface_resize (5260/5268).
# Os dois mudam juntos: o Draw GUI Begin desenha a application_surface 1:1 numa superfície do tamanho da GUI.
# O jogo já usa GUI 1280x720 no modo portátil do Switch (nik_switch_sync_mode).
RES_SITES = ((5232, 'h'), (5240, 'w'), (5260, 'h'), (5268, 'w'))


# (4) opcional --light off|on: global.light_shader = 1 vira 0. A luz usa uma superfície do tamanho da SALA
#     (room_width x room_height), repintada a cada quadro e alvo de cada objeto de luz: no Mali isso é o gargalo.
LIGHT_SITES = (('gml_GlobalScript_scr_instal_varebles', 1848),
               ('gml_GlobalScript_scr_instal_varebles_prolog_ending', 228))


def pushi(v):
    return 0x840F0000 | (v & 0xFFFF)


def res_patches(buf_words_at):
    if '--res' not in sys.argv:
        return []
    w, h = (int(x) for x in sys.argv[sys.argv.index('--res') + 1].lower().split('x'))
    out = []
    for rel, kind in RES_SITES:
        cur = buf_words_at(rel)
        if cur >> 16 != 0x840F or (cur & 0xFFFF) < 200:
            raise SystemExit('pushi de resolução não confere em +%d (%08x)' % (rel, cur))
        out.append((rel, cur, pushi(h if kind == 'h' else w)))
    return out


def find_offsets(buf):
    pos = 8
    ch = {}
    while pos < len(buf):
        n = bytes(buf[pos:pos + 4]).decode()
        sz = struct.unpack_from('<I', buf, pos + 4)[0]
        ch[n] = (pos + 8, sz)
        pos += 8 + sz

    def gstr(p):
        ln = struct.unpack_from('<I', buf, p - 4)[0]
        return bytes(buf[p:p + ln]).decode('utf-8', 'replace')

    o, _ = ch['CODE']
    cnt = struct.unpack_from('<I', buf, o)[0]
    starts = {}
    for p in struct.unpack_from('<%dI' % cnt, buf, o + 4):
        np_, _ln, _a, _b, rel, _off = struct.unpack_from('<IIHHiI', buf, p)
        starts[gstr(np_)] = p + 12 + rel
    res = res_patches(lambda rel: struct.unpack_from('<I', buf, starts[RES_ENTRY] + rel)[0])
    out = ([(starts[name] + rel, old, new) for name, rel, old, new in PATCHES] +
           [(starts[RES_ENTRY] + rel, old, new) for rel, old, new in res])
    if '--light' in sys.argv:
        on = sys.argv[sys.argv.index('--light') + 1] == 'on'
        seen = set()
        for name, rel in LIGHT_SITES:
            off = starts[name] + rel
            if off in seen:
                continue
            seen.add(off)
            out.append((off, pushi(0), pushi(1)) if on else (off, pushi(1), pushi(0)))
    return out


def apply(buf, check):
    state = []
    for off, old, new in find_offsets(buf):
        cur = struct.unpack_from('<I', buf, off)[0]
        if cur == new:
            state.append('ok')
        elif cur == old:
            state.append('pendente')
            if not check:
                struct.pack_into('<I', buf, off, new)
        else:
            raise SystemExit('versão diferente: em %d achei %08x (esperava %08x)' % (off, cur, old))
    return state


path = sys.argv[1]
check = '--check' in sys.argv
if zipfile.is_zipfile(path):
    with zipfile.ZipFile(path) as z:
        info = z.getinfo('assets/game.droid')
    if info.compress_type != zipfile.ZIP_STORED:
        raise SystemExit('game.droid comprimido no zip; refaça o .port')
    with open(path, 'r+b') as f:
        f.seek(info.header_offset)
        lh = f.read(30)
        fnl, exl = struct.unpack_from('<HH', lh, 26)
        data_off = info.header_offset + 30 + fnl + exl
        f.seek(data_off)
        buf = bytearray(f.read(info.file_size))
        state = apply(buf, check)
        print('patches:', state)
        if check or 'pendente' not in state:
            sys.exit(0)
        crc = zlib.crc32(buf) & 0xFFFFFFFF
        f.seek(data_off)
        f.write(buf)
        # CRC no cabeçalho local
        f.seek(info.header_offset + 14)
        f.write(struct.pack('<I', crc))
        # CRC no diretório central: procura a entrada pelo nome
        f.seek(0, 2)
        size = f.tell()
        tail = min(size, 8 * 2**20)
        f.seek(size - tail)
        t = f.read(tail)
        name = info.filename.encode()
        i = t.find(b'PK\x01\x02')
        done = False
        while i != -1:
            nl = struct.unpack_from('<H', t, i + 28)[0]
            if t[i + 46:i + 46 + nl] == name:
                f.seek(size - tail + i + 16)
                f.write(struct.pack('<I', crc))
                done = True
                break
            i = t.find(b'PK\x01\x02', i + 4)
        if not done:
            raise SystemExit('entrada central não achada; .port pode estar inconsistente')
    with zipfile.ZipFile(path) as z:
        with z.open('assets/game.droid') as g:
            while g.read(1 << 24):
                pass
    print('aplicado; CRC conferido')
else:
    with open(path, 'r+b') as f:
        buf = bytearray(f.read())
        state = apply(buf, check)
        print('patches:', state)
        if not check and 'pendente' in state:
            f.seek(0)
            f.write(buf)
            print('aplicado')
