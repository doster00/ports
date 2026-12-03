"""Experimento opt-in: passe final do Animal Well em 1/2 ou 1/4 da resolução."""
from pathlib import Path
import shutil

root = Path(__file__).resolve().parents[1]
p = root / 'src/dmlinux/apply-patches.py'
front = root / 'src/dmlinux/front_linux.c'
for f in (p, front):
    backup = f.with_name(f.name + '.before-final-scale')
    if not backup.exists():
        shutil.copy2(f, backup)

patches = [
    ('static void draw_dyn_state(VkCommandBuffer c, VkViewport *ov, VkRect2D *osc, int rd) {',
     'static int dml_aw_final;\nstatic int dml_aw_div(void) { const char *e = getenv("DM_AW_FINAL_DIV"); int d = e ? atoi(e) : 1; return d == 2 || d == 4 ? d : 1; }\nstatic void draw_dyn_state(VkCommandBuffer c, VkViewport *ov, VkRect2D *osc, int rd) {'),
    ('    if (!bf_same(c, BF_VP, &g_bf.vp, &v, sizeof v)) vkCmdSetViewport(c, 0, 1, &v);',
     '    if (!rd && dml_aw_final && P.w == 1280 && P.h == 720) { int d = dml_aw_div(); v.x /= d; v.y /= d; v.width /= d; v.height /= d; }\n    if (!bf_same(c, BF_VP, &g_bf.vp, &v, sizeof v)) vkCmdSetViewport(c, 0, 1, &v);'),
    ('    resolved:;\n',
     '    resolved:;\n    dml_aw_final = k.sh[1] && !strcmp(k.sh[1]->key, "85ad86ea910354b5");\n'),
]
t = p.read_text(encoding='utf-8')
marker = '\n]\n\n\ndef main():'
assert marker in t and 'dml_aw_final' not in t
extra = '\n    # 7) Experimento opt-in no shader final identificado por hash; sem FragCoord.\n'
for old, new in patches:
    extra += '    ' + repr(('dm/android/gfx_vk_draw.inc', old, new)) + ',\n'
p.write_text(t.replace(marker, extra + marker), encoding='utf-8', newline='\n')
t = front.read_text(encoding='utf-8')
old = '        present(&fr); shown = fr.n; vkb_frame_unlock(); n++;'
new = '''        // Par do viewport reduzido no shader final: apresentar só a região escrita.
        const char *aw_e = getenv("DM_AW_FINAL_DIV"); int aw_d = aw_e ? atoi(aw_e) : 1;
        if ((aw_d == 2 || aw_d == 4) && fr.w == 1280 && fr.h == 720) {
            fr.crop[0] /= aw_d; fr.crop[1] /= aw_d;
            fr.crop[2] = (fr.crop[2] > 0 ? fr.crop[2] : 1280) / aw_d;
            fr.crop[3] = (fr.crop[3] > 0 ? fr.crop[3] : 720) / aw_d;
        }
''' + old
assert t.count(old) == 1
front.write_text(t.replace(old, new), encoding='utf-8', newline='\n')
